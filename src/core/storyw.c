/* OUSWISFLIX: the Story World's data (storyw.h) */
#include "core/storyw.h"
#include "core/tmdb.h"
#include "core/mtrans.h"
#include "core/store.h"
#include "core/net.h"
#include "core/json.h"
#include "core/i18n.h"
#include "core/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define CRED_AGE (3 * 86400)    /* the characters, as TMDB lists them */
#define AI_AGE (60L * 86400)    /* Gemini's names and introductions: they don't change */
#define WORK_AGE (7 * 86400)
/* the models of the free key, the one that knows films best first; each has its own free allowance */
static const char *const MODELS[] = { "gemini-2.5-flash", "gemini-2.5-flash-lite", "gemini-flash-latest", "gemini-2.0-flash" };
#define NMOD ((int)(sizeof MODELS / sizeof *MODELS))

static struct { char imdb[24], title[200], year[16]; int series, state, ai, tmdb, n, model, tries, busy; StoryChar c[STORY_MAXC]; unsigned gen, tok; double nextAt; } S;
static void *tok_ud(void) { return (void *)(uintptr_t)S.tok; }
static int stale(void *ud) { return (unsigned)(uintptr_t)ud != S.tok; }
unsigned storyw_gen(void) { return S.gen; }
int storyw_state(void) { return S.state; }
int storyw_ai(void) { return S.ai; }
int storyw_count(void) { return S.state == SW_READY ? S.n : 0; }
int storyw_series(void) { return S.series; }
StoryChar *storyw_char(int i) { return i >= 0 && i < S.n ? &S.c[i] : NULL; }

static void ai_from_store(void) {
  char k[64]; snprintf(k, sizeof k, "sw1a:%s", S.imdb); size_t len = 0; unsigned char *d = cache_read(k, AI_AGE, &len);
  if (d && storyfmt_restore((const char *)d, len, S.c, S.n) >= 1) { S.ai = SWA_DONE; fprintf(stderr, "[storyw] names and introductions from the device\n"); } else S.ai = SWA_WAIT;
  free(d); }
static void take_cast(const unsigned char *b, size_t len) {
  S.n = storyfmt_cast((const char *)b, len, S.series, S.c, STORY_MAXC); S.state = S.n > 0 ? SW_READY : SW_NONE; S.gen++;
  fprintf(stderr, "[storyw] %d characters (%s)\n", S.n, S.series ? "series" : "film"); if (S.n > 0) ai_from_store(); }
static void on_credits(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; if (st != 200 || !b) { S.state = SW_NONE; S.gen++; fprintf(stderr, "[storyw] credits: %d\n", st); return; }
  char k[64]; snprintf(k, sizeof k, "sw1c:%s", S.imdb); cache_write(k, b, n); take_cast(b, n); }
static void on_find(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; if (stale(ud)) return; cJSON *j = st == 200 ? net_json(b) : NULL;
  const cJSON *r = cJSON_GetArrayItem(js_arr(j, S.series ? "tv_results" : "movie_results"), 0); int other = 0;
  if (!r) { r = cJSON_GetArrayItem(js_arr(j, S.series ? "movie_results" : "tv_results"), 0); other = r != NULL; }
  S.tmdb = (int)js_num(r, "id", 0); net_json_free(j); if (other) S.series = !S.series;
  if (!S.tmdb) { S.state = SW_NONE; S.gen++; fprintf(stderr, "[storyw] not in TMDB\n"); return; }
  char p[96]; snprintf(p, sizeof p, S.series ? "/tv/%d/aggregate_credits" : "/movie/%d/credits", S.tmdb);
  if (!tmdb_request(p, on_credits, tok_ud())) { S.state = SW_NONE; S.gen++; } }

void storyw_load(const char *type, const char *imdbId, const char *title, const char *year) {
  if (!imdbId) return; if (!strcmp(S.imdb, imdbId) && S.state != SW_IDLE && S.state != SW_NOKEY) return; /* (the same title: kept as it is) */
  memset(&S.c, 0, sizeof S.c); S.n = 0; S.tok++; S.busy = 0; S.tries = 0; S.model = 0; S.nextAt = 0; S.tmdb = 0;
  snprintf(S.imdb, sizeof S.imdb, "%s", imdbId); snprintf(S.title, sizeof S.title, "%s", title ? title : ""); snprintf(S.year, sizeof S.year, "%.4s", year ? year : "");
  S.series = type && !strcmp(type, "series"); S.ai = SWA_WAIT; S.gen++;
  if (!tmdb_has_key()) { S.state = SW_NOKEY; return; }
  char k[64]; snprintf(k, sizeof k, "sw1c:%s", imdbId); size_t len = 0; unsigned char *d = cache_read(k, CRED_AGE, &len);
  if (d) { take_cast(d, len); free(d); if (S.state == SW_READY) return; }
  S.state = SW_LOADING; char p[96]; snprintf(p, sizeof p, "/find/%s?external_source=imdb_id", imdbId);
  if (!tmdb_request(p, on_find, tok_ud())) S.state = SW_NONE; }

/* ---- Gemini: the names in Arabic letters and the introductions, one request a title ---- */
static void ai_next(int rest) { S.model = (S.model + 1) % NMOD; S.tries++; S.nextAt = app_now() + rest; if (S.tries >= 2 * NMOD) { S.ai = SWA_FAILED; S.gen++; fprintf(stderr, "[storyw] no names from Gemini now\n"); } }
static void on_ai(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; S.busy = 0; const char *m = MODELS[S.model];
  if (st == 200) { int got = storyfmt_answer((const char *)b, n, S.c, S.n);
    if (got >= 1) { S.ai = SWA_DONE; S.gen++; char *kp = storyfmt_keep(S.c, S.n); if (kp) { char k[64]; snprintf(k, sizeof k, "sw1a:%s", S.imdb); cache_write(k, (const unsigned char *)kp, strlen(kp)); free(kp); }
      int bios = 0; for (int i = 0; i < S.n; i++) bios += S.c[i].bio[0] != 0; fprintf(stderr, "[storyw] %s: %d of %d names in Arabic, %d introductions\n", m, got, S.n, bios); return; }
    fprintf(stderr, "[storyw] %s: an answer with no Arabic names\n", m); ai_next(1); return; }
  fprintf(stderr, "[storyw] gemini %s: %d\n", m, st);
  if (st == 401 || st == 403) { S.ai = SWA_FAILED; S.gen++; return; } /* (a key it refuses) */
  ai_next(st == 429 ? 3 : 1); } /* (a model whose allowance is spent, that is busy or gone: the next one) */
void storyw_tick(void) {
  if (S.state != SW_READY || S.ai != SWA_WAIT || S.busy || app_now() < S.nextAt) return;
  if (strcmp(i18n_lang(), "ar")) return; /* (the names are wanted in Arabic only) */
  char key[160]; if (!mtrans_key_get(key, sizeof key)) { S.ai = SWA_FAILED; S.gen++; fprintf(stderr, "[storyw] no Gemini key\n"); return; }
  char *body = storyfmt_request(S.title, S.year, S.series, S.c, S.n); if (!body) { S.ai = SWA_FAILED; return; }
  const char *m = MODELS[S.model];
  if (!strncmp(m, "gemini-2.5", 10)) { cJSON *j = cJSON_Parse(body); cJSON *gc = cJSON_GetObjectItem(j, "generationConfig"); /* (the 2.5 models: no long thinking, the TV waits) */
    if (gc) { cJSON_AddNumberToObject(cJSON_AddObjectToObject(gc, "thinkingConfig"), "thinkingBudget", 0); char *b2 = cJSON_PrintUnformatted(j); if (b2) { free(body); body = b2; } } cJSON_Delete(j); }
  char url[300]; snprintf(url, sizeof url, "https://generativelanguage.googleapis.com/v1beta/models/%s:generateContent", m);
  char hd[220]; snprintf(hd, sizeof hd, "x-goog-api-key: %s", key);
  S.busy = 1; fprintf(stderr, "[storyw] asking %s for %d names\n", m, S.n); net_post_hdr_t(url, body, "application/json", hd, 60000, on_ai, tok_ud()); free(body); }

/* ---- an actor's other works ---- */
#define NW 4
static struct { int tid, state, n; unsigned use; StoryWork w[STORY_MAXW]; } W[NW]; static unsigned wUse;
static void on_works(int st, const unsigned char *b, size_t n, void *ud) {
  int tid = (int)(intptr_t)ud; for (int i = 0; i < NW; i++) if (W[i].tid == tid && W[i].state == 0) {
    W[i].state = 1; if (st == 200 && b) { char k[64]; snprintf(k, sizeof k, "sw1w:%d:%s", tid, i18n_lang()); cache_write(k, b, n); W[i].n = storyfmt_works((const char *)b, n, S.tmdb, S.series, W[i].w, STORY_MAXW); }
    S.gen++; return; } }
int storyw_works(int tid, const StoryWork **out) {
  *out = NULL; if (tid <= 0) return 0; for (int i = 0; i < NW; i++) if (W[i].tid == tid) { W[i].use = ++wUse; if (!W[i].state) return -1; *out = W[i].w; return W[i].n; }
  int s = 0; for (int i = 1; i < NW; i++) if (W[i].use < W[s].use) s = i; memset(&W[s], 0, sizeof W[s]); W[s].tid = tid; W[s].use = ++wUse;
  char k[64]; snprintf(k, sizeof k, "sw1w:%d:%s", tid, i18n_lang()); size_t len = 0; unsigned char *d = cache_read(k, WORK_AGE, &len);
  if (d) { W[s].n = storyfmt_works((const char *)d, len, S.tmdb, S.series, W[s].w, STORY_MAXW); W[s].state = 1; free(d); *out = W[s].w; return W[s].n; }
  char p[96]; snprintf(p, sizeof p, "/person/%d/combined_credits?language=%s", tid, !strcmp(i18n_lang(), "ar") ? "ar" : "en-US");
  if (!tmdb_request(p, on_works, (void *)(intptr_t)tid)) { W[s].state = 1; return 0; }
  return -1; }
