/* OUSWISFLIX: the Story World's data (storyw.h) */
#define _GNU_SOURCE /* memmem */
#include "core/storyw.h"
#include "core/tmdb.h"
#include "core/mtrans.h"
#include "core/aichain.h"
#include "core/store.h"
#include "core/net.h"
#include "core/json.h"
#include "core/i18n.h"
#include "core/app.h"
#include "core/stremio.h"
#include "platform/plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <sys/stat.h>
/* OUSWISFLIX: the app in English: the map asked, read and kept in English (its own saved copy beside the Arabic one); the
   answers' reader told so here, before any is read */
static int sw_en(void) { int e = !strcmp(i18n_lang(), "en"); storyfmt_set_english(e); return e; }

#define CRED_AGE (3 * 86400)    /* the characters, as TMDB lists them */
/* (OUSWISFLIX: the bonds kept as sw3r2: the ones kept by 1.5.8, asked with "a bond for every character", asked again) */
#define AI_AGE (60L * 86400)    /* Gemini's names, introductions and bonds: they don't change */
#define WORK_AGE (7 * 86400)
#define WD_AGE (14 * 86400)
/* the models of the free key, the one that knows films best first; each has its own free allowance (gemini-2.0-flash
   is gone: Google answers 404 for it now) */
static const char *const MODELS[] = { "gemini-2.5-flash", "gemini-2.5-flash-lite", "gemini-flash-latest" };
#define NAMES_WAIT 25000        /* one try for the names, in ms: the TV waits on them; the bonds may take longer */
#define BONDS_WAIT 90000
#define NMOD ((int)(sizeof MODELS / sizeof *MODELS))

#define MAXS 40
static struct { char imdb[24], title[200], year[16]; int series, state, ai, tmdb, n, model, tries, busy, relAgain; StoryChar c[STORY_MAXC]; unsigned gen, tok; double nextAt, aiSince, wikiAt; int wikiState, oldBonds; char *wiki, olang[8], wiki1[16], wiki2[16], wiki2t[300];
  int rel, nl, ng, nw, gfs[STORY_MAXC], gfe[STORY_MAXC], tfs[STORY_MAXC]; StoryLink l[STORY_MAXL], g[STORY_MAXL], w[STORY_MAXL]; /* rel: Gemini's bonds (SWA_*); g its links, w Wikidata's, l both */
  int nseas, seasNo[MAXS], seasEps[MAXS], seasState, seasNext, seasBusy, wdState, ptS, ptE, ptDone; } S; /* seasState: 0 asked, 1 known; wdState: 0 not asked, 1 asked, 2 in */
static void *tok_ud(void) { return (void *)(uintptr_t)S.tok; }
static int stale(void *ud) { return (unsigned)(uintptr_t)ud != S.tok; }
unsigned storyw_gen(void) { return S.gen; }
int storyw_state(void) { return S.state; }
int storyw_ai(void) { return S.ai; }
int storyw_quick(void) {
  int q = storyfmt_quick_names(S.state == SW_READY && S.ai == SWA_WAIT, app_now() - S.aiSince); static unsigned said;
  if (q && said != S.tok) { said = S.tok; fprintf(stderr, "[storyw] quick names while Gemini's are asked\n"); } return q; }
int storyw_rel(void) { return S.rel; }
int storyw_count(void) { return S.state == SW_READY ? S.n : 0; }
int storyw_series(void) { return S.series; }
StoryChar *storyw_char(int i) { return i >= 0 && i < S.n ? &S.c[i] : NULL; }
int storyw_links(const StoryLink **out) { *out = S.l; return S.state == SW_READY ? S.nl : 0; }
void storyw_first(int i, int *s, int *e) {
  *s = *e = 0; if (i < 0 || i >= S.n || !S.series) return;
  if (S.tfs[i] > 0) { *s = S.tfs[i]; *e = S.gfs[i] == S.tfs[i] && S.gfe[i] > 0 ? S.gfe[i] : 1; return; } /* (TMDB's season; Gemini's episode only when it agrees on the season) */
  if (S.seasState && S.seasNext >= S.nseas && S.nseas > 0) { *s = S.gfs[i]; *e = S.gfe[i]; } } /* (in no season's credits: Gemini's word, else not known) */
int storyw_seasons(const int **num, const int **eps) { *num = S.seasNo; *eps = S.seasEps; return S.seasState ? S.nseas : -1; }
static void relink(void) { S.nl = S.ng; memcpy(S.l, S.g, sizeof(StoryLink) * (size_t)S.ng); S.nl = storyfmt_merge(S.l, S.nl, S.w, S.nw, STORY_MAXL); S.gen++; }

/* ---- the point reached: "storyPoints" keeps "tt123=2:5 tt456=d" (the last 60) ---- */
static void point_load(void) {
  S.ptS = S.series ? 1 : 0; S.ptE = S.series ? 1 : 0; S.ptDone = 0;
  const char *all = store_get("storyPoints", ""); size_t il = strlen(S.imdb); const char *p = all;
  while ((p = strstr(p, S.imdb))) { if ((p == all || p[-1] == ' ') && p[il] == '=') { p += il + 1; if (*p == 'd') S.ptDone = 1; else sscanf(p, "%d:%d", &S.ptS, &S.ptE); return; } p += il; }
  cJSON *lb = lib_get(S.imdb); const cJSON *st = js_obj(lb, "state"); /* (not chosen yet: where the library says they stopped) */
  if (S.series) { const char *vid = js_str(st, "video_id", ""); const char *l = strrchr(vid, ':'); if (l && l > vid) { const char *c = l - 1; while (c > vid && *c != ':') c--; int s = 0, e = 0; if (*c == ':' && sscanf(c + 1, "%d:%d", &s, &e) == 2 && s > 0 && e > 0) { S.ptS = s; S.ptE = e; } } }
  else S.ptDone = js_num(st, "timesWatched", 0) > 0 || js_num(st, "flaggedWatched", 0) > 0; }
void storyw_point(int *s, int *e, int *done) { *s = S.ptS; *e = S.ptE; *done = S.ptDone; }
void storyw_set_point(int s, int e, int done) {
  S.ptS = s; S.ptE = e; S.ptDone = done; S.gen++; if (!S.imdb[0]) return;
  char mine[48]; if (done) snprintf(mine, sizeof mine, "%s=d", S.imdb); else snprintf(mine, sizeof mine, "%s=%d:%d", S.imdb, s, e);
  const char *all = store_get("storyPoints", ""); char out[4096]; snprintf(out, sizeof out, "%s", mine); int kept = 1; size_t il = strlen(S.imdb);
  const char *p = all; while (*p && kept < 60) { while (*p == ' ') p++; const char *q = p; while (*q && *q != ' ') q++; if (q > p && !((size_t)(q - p) > il && !strncmp(p, S.imdb, il) && p[il] == '=')) { size_t l = strlen(out); if (l + (size_t)(q - p) + 2 < sizeof out) { snprintf(out + l, sizeof out - l, " %.*s", (int)(q - p), p); kept++; } } p = q; }
  store_set("storyPoints", out); fprintf(stderr, "[storyw] point: %s\n", mine); }

/* ---- the characters ---- */
/* OUSWISFLIX: a map is kept on the TV only when it is whole: most of the names in Arabic, bonds for half the faces (a
   series or film with a few faces: two). One kept before that is not whole (an answer from a weaker service, or cut
   short) is shown while it is asked again, and kept only once a whole one comes */
/* OUSWISFLIX: the names and bonds that came, kept for good in a folder of their own beside the data (not in the
   cache, whose oldest files go when it is full): once a work's Story World shows, it shows the same next time, with no
   question to the server. A copy only the cache had (before this) is read from there and moved here */
static void keep_path(const char *key, char *p, size_t cap) { char n[80]; size_t k = 0; for (const char *q = key; *q && k + 1 < sizeof n; q++) n[k++] = (isalnum((unsigned char)*q) || *q == '.' || *q == '-') ? *q : '_'; n[k] = 0; snprintf(p, cap, "%s/storyw/%s.json", plat_data_dir(), n); }
static void keep_write(const char *key, const char *text) { char p[1200], t[1210]; keep_path(key, p, sizeof p); { char d[1100]; snprintf(d, sizeof d, "%s/storyw", plat_data_dir()); mkdir(d, 0755); }
  snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "wb"); if (!f) return; size_t n = strlen(text), w = fwrite(text, 1, n, f); if (fclose(f) || w != n) { remove(t); return; } rename(t, p); }
static unsigned char *keep_read(const char *key, size_t *len) { char p[1200]; keep_path(key, p, sizeof p); FILE *f = fopen(p, "rb");
  if (!f) { unsigned char *d = cache_read(key, AI_AGE, len); if (d && *len) { char *s = malloc(*len + 1); if (s) { memcpy(s, d, *len); s[*len] = 0; keep_write(key, s); free(s); } } return d; }
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); if (n <= 0) { fclose(f); return NULL; }
  unsigned char *d = malloc((size_t)n); size_t g = d ? fread(d, 1, (size_t)n, f) : 0; fclose(f); if (!d || g != (size_t)n) { free(d); return NULL; } *len = g; return d; }
static int names_whole(int got) { return S.n > 0 && got * 10 >= S.n * 8; }
/* OUSWISFLIX: a map with no friendship and no enmity (its bonds family, or family and a key one) is not whole either:
   it is shown, and asked again till one comes (S.g holds the bonds counted) */
static int bonds_other(int got) { for (int i = 0; i < got && i < STORY_MAXL; i++) if (S.g[i].kind == SL_FRIEND || S.g[i].kind == SL_ENEMY) return 1; return 0; }
static int bonds_whole(int got) { if (got < (S.n >= 6 ? S.n / 2 : 2)) return 0; if (!bonds_other(got)) { fprintf(stderr, "[storyw] no friendship or enmity in the bonds (%d): not whole\n", got); return 0; } return 1; }
static void ai_from_store(void) {
  char k[64]; snprintf(k, sizeof k, "sw1a%s:%s", sw_en() ? ".en" : "", S.imdb); size_t len = 0; unsigned char *d = keep_read(k, &len);
  int nr = d ? storyfmt_restore((const char *)d, len, S.c, S.n) : -1;
  if (nr >= 1 && names_whole(nr)) { S.ai = SWA_DONE; fprintf(stderr, "[storyw] names and introductions from the device\n"); }
  else { S.ai = SWA_WAIT; S.aiSince = app_now(); if (nr >= 1) fprintf(stderr, "[storyw] the names kept on the device are not whole (%d of %d): asked again\n", nr, S.n); }
  free(d); snprintf(k, sizeof k, "sw3r2%s:%s", sw_en() ? ".en" : "", S.imdb); len = 0; d = keep_read(k, &len);
  int r = d ? storyfmt_rel_restore((const char *)d, len, S.n, S.g, STORY_MAXL, S.gfs, S.gfe) : -1; free(d);
  if (r > 0) { int lab = 0, dc = 0, kn[5] = { 0 }; for (int i = 0; i < r; i++) { lab += S.g[i].label[0] != 0; dc += S.g[i].doc != 0; kn[S.g[i].kind >= 1 && S.g[i].kind <= 4 ? S.g[i].kind : 0]++; }
    fprintf(stderr, "[storyw] the bonds kept on the device: %d (friend %d, enemy %d, family %d, key %d; %d with words, %d documented)\n", r, kn[1], kn[2], kn[3], kn[4], lab, dc); /* OUSWISFLIX: what the kept copy holds */
    for (int i = 0; i < r && i < 24; i++) fprintf(stderr, "[storyw] kept bond: %.40s - %.40s %d%s%s\n", S.c[S.g[i].a].ch, S.c[S.g[i].b].ch, S.g[i].kind, S.g[i].label[0] ? " (words)" : " (no words)", S.g[i].doc ? " (documented)" : "");
    if (!lab) { fprintf(stderr, "[storyw] the kept bonds have no words: asked again, not shown\n"); r = -1; S.ng = 0; } } /* OUSWISFLIX: a kept copy with no bond's words is not used */
  if (r >= 0 && bonds_whole(r)) { S.ng = r; S.rel = SWA_DONE; relink(); fprintf(stderr, "[storyw] %d bonds from the device\n", r); return; } /* OUSWISFLIX: a whole map: shown as it is, not asked again; one not whole: shown from the device and asked again, the answers joined, till it is whole */
  if (r >= 0) { S.ng = r; S.rel = SWA_WAIT; if (r > 0) { S.oldBonds = 1; relink(); } fprintf(stderr, "[storyw] the bonds kept on the device are not whole (%d for %d faces): asked again\n", r, S.n); return; }
  S.rel = SWA_WAIT; S.ng = 0; /* (the bonds earlier versions kept, both kinds: shown while new ones are asked, and kept beside them) */
  static const char *const OLD[] = { "sw2r", "sw1r" };
  for (int o = 0; o < 2; o++) { snprintf(k, sizeof k, "%s:%s", OLD[o], S.imdb); len = 0; d = cache_read(k, AI_AGE, &len); if (!d) continue;
    StoryLink ol[STORY_MAXL]; int ofs[STORY_MAXC], ofe[STORY_MAXC]; r = storyfmt_rel_restore((const char *)d, len, S.n, ol, STORY_MAXL, ofs, ofe); free(d);
    for (int i = 0; i < r && S.ng < STORY_MAXL; i++) { int dup = !ol[i].label[0]; /* (OUSWISFLIX: an old copy's bond without words: left out) */ for (int q = 0; q < S.ng && !dup; q++) dup = (S.g[q].a == ol[i].a && S.g[q].b == ol[i].b) || (S.g[q].a == ol[i].b && S.g[q].b == ol[i].a); if (!dup) S.g[S.ng++] = ol[i]; }
    for (int i = 0; r >= 0 && i < S.n; i++) if (!S.gfs[i]) { S.gfs[i] = ofs[i]; S.gfe[i] = ofe[i]; } }
  if (S.ng > 0) { S.oldBonds = 0; relink(); fprintf(stderr, "[storyw] %d earlier bonds (with words) shown while new ones are asked; not kept beside them\n", S.ng); } } /* OUSWISFLIX: older versions' copies were joined to every new answer and kept with it: their bonds with no words (all family) came back each time */
static void take_cast(const unsigned char *b, size_t len) {
  S.n = storyfmt_cast((const char *)b, len, S.series, S.c, STORY_MAXC); S.state = S.n > 0 ? SW_READY : SW_NONE; S.gen++;
  fprintf(stderr, "[storyw] %d characters (%s)\n", S.n, S.series ? "series" : "film"); if (S.n > 0) ai_from_store(); }
static void keep_id(void) { char k[64], v[40]; snprintf(k, sizeof k, "sw1t:%s", S.imdb); snprintf(v, sizeof v, "%d %d %s", S.tmdb, S.series, S.olang[0] ? S.olang : "-"); cache_write(k, (const unsigned char *)v, strlen(v)); }
static void on_credits(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; if (st != 200 || !b) { S.state = SW_NONE; S.gen++; fprintf(stderr, "[storyw] credits: %d\n", st); return; }
  char k[64]; snprintf(k, sizeof k, "sw1c:%s", S.imdb); cache_write(k, b, n); keep_id(); take_cast(b, n); }
static void on_find(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; if (stale(ud)) return; cJSON *j = st == 200 ? net_json(b) : NULL;
  const cJSON *r = cJSON_GetArrayItem(js_arr(j, S.series ? "tv_results" : "movie_results"), 0); int other = 0;
  if (!r) { r = cJSON_GetArrayItem(js_arr(j, S.series ? "movie_results" : "tv_results"), 0); other = r != NULL; }
  S.tmdb = (int)js_num(r, "id", 0); { const char *ol = js_str(r, "original_language", ""); if (strspn(ol, "abcdefghijklmnopqrstuvwxyz") == strlen(ol) && strlen(ol) < sizeof S.olang) snprintf(S.olang, sizeof S.olang, "%s", ol); } net_json_free(j); if (other) { S.series = !S.series; point_load(); }
  if (!S.tmdb) { S.state = SW_NONE; S.gen++; fprintf(stderr, "[storyw] not in TMDB\n"); return; }
  char p[96]; snprintf(p, sizeof p, S.series ? "/tv/%d/aggregate_credits" : "/movie/%d/credits", S.tmdb);
  if (!tmdb_request(p, on_credits, tok_ud())) { S.state = SW_NONE; S.gen++; } }

void storyw_load(const char *type, const char *imdbId, const char *title, const char *year) {
  if (!imdbId) return; if (!strcmp(S.imdb, imdbId) && S.state != SW_IDLE && S.state != SW_NOKEY) { point_load(); return; } /* (the same title: kept as it is) */
  unsigned tok = S.tok + 1, gen = S.gen + 1; free(S.wiki); memset(&S, 0, sizeof S); S.tok = tok; S.gen = gen;
  snprintf(S.imdb, sizeof S.imdb, "%s", imdbId); snprintf(S.title, sizeof S.title, "%s", title ? title : ""); snprintf(S.year, sizeof S.year, "%.4s", year ? year : "");
  S.series = type && !strcmp(type, "series"); S.ai = S.rel = SWA_WAIT; point_load();
  if (!tmdb_has_key()) { S.state = SW_NOKEY; return; }
  char k[64]; snprintf(k, sizeof k, "sw1t:%s", imdbId); size_t len = 0; unsigned char *d = cache_read(k, CRED_AGE, &len); int id = 0, ser = 0;
  if (d && len < 39) { char t[40], ol[8] = ""; memcpy(t, d, len); t[len] = 0; if (sscanf(t, "%d %d %7s", &id, &ser, ol) < 2) id = 0; if (strcmp(ol, "-") && strspn(ol, "abcdefghijklmnopqrstuvwxyz") == strlen(ol)) snprintf(S.olang, sizeof S.olang, "%s", ol); } free(d);
  if (id > 0) { snprintf(k, sizeof k, "sw1c:%s", imdbId); len = 0; d = cache_read(k, CRED_AGE, &len); if (d) { S.tmdb = id; if (S.series != ser) { S.series = ser; point_load(); } take_cast(d, len); free(d); if (S.state == SW_READY) return; } }
  S.state = SW_LOADING; char p[96]; snprintf(p, sizeof p, "/find/%s?external_source=imdb_id", imdbId);
  if (!tmdb_request(p, on_find, tok_ud())) S.state = SW_NONE; }

/* ---- a series' seasons, then each season's credits: where each character first appears ---- */
static void take_seasons(const unsigned char *b, size_t len) {
  cJSON *j = cJSON_ParseWithLength((const char *)b, len); const cJSON *x; S.nseas = 0;
  cJSON_ArrayForEach(x, js_arr(j, "seasons")) { int no = (int)js_num(x, "season_number", 0), ep = (int)js_num(x, "episode_count", 0); if (no > 0 && ep > 0 && S.nseas < MAXS) { S.seasNo[S.nseas] = no; S.seasEps[S.nseas] = ep; S.nseas++; } }
  cJSON_Delete(j); S.seasState = 1; S.gen++; fprintf(stderr, "[storyw] %d seasons\n", S.nseas); }
static void on_seasons(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; S.seasBusy = 0; if (st == 200 && b) { char k[64]; snprintf(k, sizeof k, "sw1s:%s", S.imdb); cache_write(k, b, n); take_seasons(b, n); } else { S.seasState = 1; S.gen++; } }
static void take_season(int no, const unsigned char *b, size_t len) {
  cJSON *j = cJSON_ParseWithLength((const char *)b, len); const cJSON *x;
  cJSON_ArrayForEach(x, js_arr(j, "cast")) { int tid = (int)js_num(x, "id", 0); for (int i = 0; i < S.n; i++) if (S.c[i].tid == tid && (!S.tfs[i] || no < S.tfs[i])) S.tfs[i] = no; }
  cJSON_Delete(j); }
static void on_season(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; S.seasBusy = 0; int no = S.seasNo[S.seasNext];
  if (st == 200 && b) { char k[64]; snprintf(k, sizeof k, "sw1p:%s:%d", S.imdb, no); cache_write(k, b, n); take_season(no, b, n); }
  S.seasNext++; S.gen++; if (S.seasNext >= S.nseas) fprintf(stderr, "[storyw] first seasons known\n"); }
static void seasons_pump(void) {
  if (!S.series || !S.tmdb || S.seasBusy) return; char k[64], p[96]; size_t len = 0; unsigned char *d;
  if (!S.seasState) { snprintf(k, sizeof k, "sw1s:%s", S.imdb); d = cache_read(k, CRED_AGE, &len); if (d) { take_seasons(d, len); free(d); return; }
    snprintf(p, sizeof p, "/tv/%d", S.tmdb); S.seasBusy = 1; if (!tmdb_request(p, on_seasons, tok_ud())) { S.seasBusy = 0; S.seasState = 1; } return; }
  while (S.seasNext < S.nseas) { int no = S.seasNo[S.seasNext]; snprintf(k, sizeof k, "sw1p:%s:%d", S.imdb, no); len = 0; d = cache_read(k, CRED_AGE, &len);
    if (d) { take_season(no, d, len); free(d); S.seasNext++; S.gen++; if (S.seasNext >= S.nseas) fprintf(stderr, "[storyw] first seasons known\n"); continue; }
    snprintf(p, sizeof p, "/tv/%d/season/%d/aggregate_credits", S.tmdb, no); S.seasBusy = 1; if (!tmdb_request(p, on_season, tok_ud())) { S.seasBusy = 0; S.seasNext++; } return; } }

/* ---- Wikidata's documented family links ---- */
static void on_wd(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; S.wdState = 2; if (st != 200 || !b) { fprintf(stderr, "[storyw] wikidata: %d\n", st); return; }
  char k[64]; snprintf(k, sizeof k, "sw1d:%s", S.imdb); cache_write(k, b, n);
  S.nw = storyfmt_wd_links((const char *)b, n, S.c, S.n, S.w, STORY_MAXL); fprintf(stderr, "[storyw] wikidata: %d family links\n", S.nw); relink(); }
static void wd_pump(void) {
  if (S.wdState || !S.tmdb) return; S.wdState = 1; char k[64]; snprintf(k, sizeof k, "sw1d:%s", S.imdb); size_t len = 0; unsigned char *d = cache_read(k, WD_AGE, &len);
  if (d) { S.nw = storyfmt_wd_links((const char *)d, len, S.c, S.n, S.w, STORY_MAXL); free(d); S.wdState = 2; relink(); return; }
  char q[2000]; if (!storyfmt_wd_query(S.tmdb, S.series, q, sizeof q)) { S.wdState = 2; return; }
  char u[6200] = "https://query.wikidata.org/sparql?format=json&query="; size_t o = strlen(u);
  for (const unsigned char *p = (const unsigned char *)q; *p && o + 4 < sizeof u; p++) { if (isalnum(*p) || *p == '-' || *p == '.' || *p == '_' || *p == '~') u[o++] = (char)*p; else o += (size_t)snprintf(u + o, sizeof u - o, "%%%02X", *p); } u[o] = 0;
  net_get(u, on_wd, tok_ud()); }

/* ---- Gemini: the names in Arabic letters and the introductions, then the bonds; one request each a title ---- */
static int *phase(void) { return S.ai == SWA_WAIT ? &S.ai : &S.rel; } /* (the names first) */
/* each model of the free key rests after it answers busy (a while) or that its allowance is spent (an hour; the day's
   allowance comes back at midnight Pacific time): the next try goes to one that isn't resting, so no try is spent on a
   model that can't answer; when every model rests long, Gemini is left for now (what the device kept stays shown) */
static double modRest[NMOD];
static void give_up(void) { int *ph = phase(); *ph = SWA_FAILED; S.tries = 0; S.gen++; fprintf(stderr, "[storyw] no %s from Gemini now\n", ph == &S.ai ? "names" : "bonds"); }
static int ready_model(void) { /* 1: S.model can be asked now; 0: S.nextAt set to when one can, or given up */
  double now = app_now(), soon = 0; int best = -1;
  for (int k = 0; k < NMOD; k++) { int m = (S.model + k) % NMOD; if (modRest[m] <= now) { S.model = m; return 1; } if (best < 0 || modRest[m] < soon) { best = m; soon = modRest[m]; } }
  if (soon - now > 120) { give_up(); return 0; } S.model = best; S.nextAt = soon; return 0; }
static void ai_next(int rest) { S.model = (S.model + 1) % NMOD; S.tries++; S.nextAt = app_now() + rest; if (S.tries >= 2 * NMOD) give_up(); }
static void on_ai(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; S.busy = 0; const char *m = MODELS[S.model]; int names = S.ai == SWA_WAIT;
  if (st == 200 && names) { int got = storyfmt_answer((const char *)b, n, S.c, S.n);
    if (got >= 1) { S.ai = SWA_DONE; S.tries = 0; S.gen++; int all = 0; for (int i = 0; i < S.n; i++) all += S.c[i].arName[0] != 0; /* (with the ones kept from before) */
      if (names_whole(all)) { char *kp = storyfmt_keep(S.c, S.n); if (kp) { char k[64]; snprintf(k, sizeof k, "sw1a%s:%s", sw_en() ? ".en" : "", S.imdb); keep_write(k, kp); free(kp); } }
      int bios = 0; for (int i = 0; i < S.n; i++) bios += S.c[i].bio[0] != 0; fprintf(stderr, "[storyw] %s: %d of %d names in Arabic, %d introductions%s\n", m, all, S.n, bios, names_whole(all) ? "" : " (not whole: shown, not kept on the device)"); return; }
    fprintf(stderr, "[storyw] %s: an answer with no Arabic names\n", m); ai_next(1); return; }
  if (st == 200) { StoryLink tg[STORY_MAXL]; int tfs[STORY_MAXC], tfe[STORY_MAXC]; int got = storyfmt_rel_answer((const char *)b, n, S.n, tg, STORY_MAXL, tfs, tfe);
    if (got == 0 && S.oldBonds && S.ng > 0) { S.rel = SWA_DONE; S.tries = 0; S.gen++; fprintf(stderr, "[storyw] %s: no bonds this time, the %d earlier ones kept\n", m, S.ng); return; }
    if (got >= 0 && S.oldBonds) { int add = 0; for (int i = 0; i < S.ng && got < STORY_MAXL; i++) { int dup = 0; /* (the bonds shown before that the new answer leaves out: kept, so nothing that showed is lost) */
        for (int k = 0; k < got && !dup; k++) dup = (tg[k].a == S.g[i].a && tg[k].b == S.g[i].b) || (tg[k].a == S.g[i].b && tg[k].b == S.g[i].a); if (!dup) { tg[got++] = S.g[i]; add++; } }
      for (int i = 0; i < S.n; i++) if (!tfs[i]) { tfs[i] = S.gfs[i]; tfe[i] = S.gfe[i]; } if (add) fprintf(stderr, "[storyw] %d earlier bonds kept beside the new ones\n", add); }
    if (got >= 0) { memcpy(S.g, tg, sizeof tg); memcpy(S.gfs, tfs, sizeof tfs); memcpy(S.gfe, tfe, sizeof tfe); S.oldBonds = 0; S.ng = got; S.rel = SWA_DONE; S.tries = 0; relink(); if (S.ng > 0) { char *kp = storyfmt_rel_keep(S.g, S.ng, S.gfs, S.gfe, S.n); if (kp) { char k[64]; snprintf(k, sizeof k, "sw3r2%s:%s", sw_en() ? ".en" : "", S.imdb); keep_write(k, kp); free(kp); } } /* OUSWISFLIX: every bond that came kept (not only a whole answer): shown again next time, a new answer joined to them, so none that showed is lost */
      if (!bonds_whole(S.ng)) fprintf(stderr, "[storyw] the bonds are not whole (%d for %d faces): shown%s\n", S.ng, S.n, S.ng > 0 ? ", kept on the device" : ", none to keep");
      int lab = 0; for (int i = 0; i < S.ng; i++) lab += S.g[i].label[0] != 0; fprintf(stderr, "[storyw] %s%s: %d bonds (%d with words)\n", m, S.wiki ? " (with the Wikipedia page)" : "", S.ng, lab);
      for (int i = 0; i < S.ng && i < 24; i++) fprintf(stderr, "[storyw] bond: %.40s - %.40s %d s%de%d\n", S.c[S.g[i].a].ch, S.c[S.g[i].b].ch, S.g[i].kind, S.g[i].season, S.g[i].episode);
      if (!bonds_whole(S.ng) && !S.relAgain) { S.relAgain = 1; S.oldBonds = 1; S.rel = SWA_WAIT; S.nextAt = app_now() + 1; /* OUSWISFLIX: a short answer: asked once more at once, the two joined (each pair once) */
        fprintf(stderr, "[storyw] the bonds are not whole (%d for %d faces): asked once more, the two answers joined\n", S.ng, S.n); }
      return; }
    fprintf(stderr, "[storyw] %s: bonds that can't be read\n", m); ai_next(1); return; }
  { char why[200] = ""; cJSON *e = b && n ? cJSON_ParseWithLength((const char *)b, n) : NULL; const char *msg = cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetObjectItem(e, "error"), "message"));
    if (msg) snprintf(why, sizeof why, "%s", msg); for (char *q = why; *q; q++) if (*q == '\n') *q = ' '; cJSON_Delete(e); /* (Google's own reason, which names no key) */
    fprintf(stderr, "[storyw] gemini %s: %d %s\n", m, st, why); }
  if (st == 401 || st == 403) { if (S.ai == SWA_WAIT) S.ai = SWA_FAILED; S.rel = SWA_FAILED; S.gen++; return; } /* (a key it refuses) */
  int day = st == 429 && b && n && (memmem(b, n, "quota", 5) || memmem(b, n, "PerDay", 6));
  modRest[S.model] = app_now() + (day ? 3600 : st == 429 ? 65 : st == 503 || st == 0 ? 20 : 5);
  ai_next(1); } /* (a model whose allowance is spent, that is busy or gone: it rests, the next one meanwhile) */
/* OUSWISFLIX: a work no Wikipedia page has (a new series Gemini doesn't know): its story and episodes' summaries in the
   app's language (TMDB, the Arabic store), for the bonds; NULL when there are none */
static int epsN;
/* OUSWISFLIX: the episodes' summaries in Arabic as the device already keeps them: the app's own translations of the
   episodes page (core/mtrans.c's files, read only here: nothing asked, nothing changed), for a work the Arabic store has
   no summaries for; given to Gemini with the bonds' request */
static struct { char imdb[24]; char *txt; int n; } A;
static int ar_letters(const char *s) { for (const unsigned char *p = (const unsigned char *)s; *p; p++) if (*p >= 0xd8 && *p <= 0xdb) return 1; return 0; }
static char *mt_saved(const char *src) { /* (the same file name core/mtrans.c keeps each translation under) */
  unsigned long long h = 1469598103934665603ULL; for (const char *q = src; *q; q++) { h ^= (unsigned char)*q; h *= 1099511628211ULL; }
  char p[700]; snprintf(p, sizeof p, "%s/cache/mt/%016llx_%zu.txt", store_data_dir(), h, strlen(src)); FILE *f = fopen(p, "rb"); if (!f) return NULL;
  char *b = malloc(20001); if (!b) { fclose(f); return NULL; } size_t r = fread(b, 1, 20000, f); fclose(f); b[r] = 0; if (!r || !ar_letters(b)) { free(b); return NULL; } return b; }
void storyw_saved_ar(const char *imdbId, const cJSON *videos) {
  free(A.txt); memset(&A, 0, sizeof A); if (!imdbId || !videos || strcmp(i18n_lang(), "ar")) return;
  snprintf(A.imdb, sizeof A.imdb, "%s", imdbId); size_t cap = 12000, l = 0; A.txt = malloc(cap); if (!A.txt) return; A.txt[0] = 0;
  const cJSON *v; cJSON_ArrayForEach(v, videos) { int s = (int)js_num(v, "season", 0), e = (int)js_num(v, "episode", js_num(v, "number", 0)); if (s < 1 || l + 900 > cap) continue;
    const char *ov = js_str(v, "overview", js_str(v, "description", "")); if (!*ov) continue;
    char *tr = ar_letters(ov) ? NULL : mt_saved(ov); const char *use = tr ? tr : ar_letters(ov) ? ov : NULL;
    if (use) { l += (size_t)snprintf(A.txt + l, cap - l, "S%dE%d: %.800s\n", s, e, use); if (l >= cap) l = cap - 1; A.n++; } free(tr); }
  fprintf(stderr, "[storyw] the device's Arabic summaries of the episodes: %d\n", A.n); }
static char *eps_text(void) {
  epsN = 0; const TmdbLoc *L = tmdb_loc(S.series ? "series" : "movie", S.imdb, 0); if (!L) return NULL;
  size_t cap = 14000, l = 0; char *t = malloc(cap); if (!t) return NULL; t[0] = 0;
  if (L->overview && *L->overview) l += (size_t)snprintf(t + l, cap - l, "Story: %s\n", L->overview);
  for (int i = 0; i < L->neps && l + 900 < cap; i++) { const TmdbEp *e = &L->eps[i]; if (!e->overview || !*e->overview) continue;
    l += (size_t)snprintf(t + l, cap - l, "S%dE%d%s%s: %.800s\n", e->s, e->e, e->name && *e->name ? " " : "", e->name ? e->name : "", e->overview); epsN++; }
  int dev = 0; if (!epsN && A.n && !strcmp(A.imdb, S.imdb) && A.txt) { l += (size_t)snprintf(t + l, cap - l, "%s", A.txt); if (l >= cap) l = cap - 1; epsN = A.n; dev = 1; } /* (none in the store: the device's Arabic) */
  if (!epsN && !(L->overview && *L->overview)) { free(t); return NULL; }
  fprintf(stderr, "[storyw] no Wikipedia page: the story and %d episodes' summaries given for the bonds%s\n", epsN, dev ? " (the device's Arabic)" : ""); return t; }

/* ---- the work's Wikipedia page, read for Gemini's bonds (works newer than it knows): Wikidata's item by the IMDb id,
   the item's article, the article's text. Free, no key; kept on the device. wikiState: 0 not asked, 1-3 asking, 9 done ---- */
#define WIKI_AGE (14 * 86400)
#define WIKI_WAIT 20.0          /* the bonds wait this long for the pages at most, in seconds */
#define WIKI_MAX 12000          /* the most of each article given to Gemini, in bytes (its wikitext: the cast's tables in it) */
static void wiki_done(const char *why) { S.wikiState = 9; fprintf(stderr, "[storyw] wikipedia: %s\n", why); }
static void wiki_get(const char *url, NetCb cb) { if (!net_get(url, cb, tok_ud())) wiki_done("not asked"); }
static void enc(const char *src, char *out, size_t cap) { size_t o = 0; for (const unsigned char *p = (const unsigned char *)src; *p && o + 4 < cap; p++) { if (isalnum(*p) || *p == '-' || *p == '.' || *p == '_' || *p == '~') out[o++] = (char)*p; else o += (size_t)snprintf(out + o, cap - o, "%%%02X", *p); } out[o] = 0; }
static void wiki_fetch(const char *site, const char *title, NetCb cb) { char q[700], u[900]; enc(title, q, sizeof q);
  snprintf(u, sizeof u, "https://%s.wikipedia.org/w/api.php?action=query&prop=revisions&rvprop=content&rvslots=main&formatversion=2&redirects=1&format=json&titles=%s", site, q); wiki_get(u, cb); }
static void wiki_add(const char *site, char *t) { /* (each article under its language's name, the next after the one before) */
  size_t have = S.wiki ? strlen(S.wiki) : 0, add = strlen(t) + strlen(site) + 32; char *w = realloc(S.wiki, have + add); if (!w) return;
  snprintf(w + have, add, "%s[%s Wikipedia]\n%s", have ? "\n\n" : "", site, t); S.wiki = w; }
static void wiki_end(void) {
  if (!S.wiki) { wiki_done("no text"); return; } char k[64]; snprintf(k, sizeof k, "sw3k:%s", S.imdb); cache_write(k, (const unsigned char *)S.wiki, strlen(S.wiki));
  char why[64]; snprintf(why, sizeof why, "%d letters of the articles", (int)strlen(S.wiki)); wiki_done(why); }
static void on_wiki_text2(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; char *t = st == 200 && b ? storyfmt_wiki_text((const char *)b, n, WIKI_MAX) : NULL; if (t) { wiki_add(S.wiki2, t); free(t); } wiki_end(); }
static void on_wiki_text(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; char *t = st == 200 && b ? storyfmt_wiki_text((const char *)b, n, WIKI_MAX) : NULL; if (t) { wiki_add(S.wiki1, t); free(t); }
  if (S.wiki2t[0]) { S.wikiState = 4; wiki_fetch(S.wiki2, S.wiki2t, on_wiki_text2); return; } wiki_end(); }
static void on_wiki_links(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; char site[16], title[300];
  if (st != 200 || !b || !storyfmt_wiki_pick((const char *)b, n, i18n_lang(), site, sizeof site, title, sizeof title)) { wiki_done("no article"); return; }
  /* the work's own language's article too (a Turkish series' Turkish page, an Arabic series' Arabic page): often the fuller about its people */
  if (S.olang[0] && strcmp(S.olang, site) && storyfmt_wiki_site((const char *)b, n, S.olang, S.wiki2t, sizeof S.wiki2t)) snprintf(S.wiki2, sizeof S.wiki2, "%s", S.olang); else S.wiki2t[0] = 0;
  fprintf(stderr, "[storyw] wikipedia: %s: %s%s%s%s\n", site, title, S.wiki2t[0] ? ", and " : "", S.wiki2t[0] ? S.wiki2 : "", S.wiki2t[0] ? ": the work's own language's" : "");
  S.wikiState = 3; snprintf(S.wiki1, sizeof S.wiki1, "%s", site); wiki_fetch(site, title, on_wiki_text); }
static void on_wiki_item(int st, const unsigned char *b, size_t n, void *ud) {
  if (stale(ud)) return; char qid[24], u[300];
  if (st != 200 || !b || !storyfmt_wiki_qid((const char *)b, n, qid, sizeof qid)) { wiki_done("no item"); return; }
  S.wikiState = 2; snprintf(u, sizeof u, "https://www.wikidata.org/w/api.php?action=wbgetentities&props=sitelinks&format=json&ids=%s", qid); wiki_get(u, on_wiki_links); }
static void wiki_pump(void) {
  if (S.wikiState || S.rel != SWA_WAIT) return; S.wikiAt = app_now(); char k[64]; snprintf(k, sizeof k, "sw3k:%s", S.imdb); size_t len = 0; unsigned char *d = cache_read(k, WIKI_AGE, &len);
  if (d && len) { S.wiki = malloc(len + 1); if (S.wiki) { memcpy(S.wiki, d, len); S.wiki[len] = 0; } free(d); wiki_done("from the device"); return; } free(d);
  S.wikiState = 1; char u[300]; snprintf(u, sizeof u, "https://www.wikidata.org/w/api.php?action=query&list=search&srlimit=1&format=json&srsearch=haswbstatement%%3AP345%%3D%s", S.imdb); wiki_get(u, on_wiki_item); }

void storyw_tick(void) {
  if (S.state != SW_READY) return; seasons_pump(); wd_pump();
  wiki_pump();
  if (S.busy || app_now() < S.nextAt || (S.ai != SWA_WAIT && S.rel != SWA_WAIT)) return;
  if (S.ai != SWA_WAIT && S.wikiState < 9 && app_now() - S.wikiAt < WIKI_WAIT) return; /* (the bonds: once the Wikipedia page is in, or not to be had) */
  if (S.ai != SWA_WAIT && !S.wiki && tmdb_state(S.series ? "series" : "movie", S.imdb, 0) == TMDB_PENDING && app_now() - S.wikiAt < WIKI_WAIT) return; /* OUSWISFLIX: no page: the episodes' summaries, once in */
  if (strcmp(i18n_lang(), "ar") && !sw_en() && S.ai == SWA_WAIT) S.ai = SWA_FAILED; /* (the names are wanted in Arabic or English (OUSWISFLIX); the bonds in any language) */
  if (S.ai != SWA_WAIT && S.rel != SWA_WAIT) return;
  char key[160]; int hasG = mtrans_key_get(key, sizeof key); /* OUSWISFLIX: Gemini resting or no key: the others (core/aichain.c) */
  if (!hasG && !ai_alt_any()) { if (S.ai == SWA_WAIT) S.ai = SWA_FAILED; S.rel = SWA_FAILED; S.gen++; fprintf(stderr, "[storyw] no Gemini key\n"); return; }
  storyfmt_set_english(sw_en()); int names = S.ai == SWA_WAIT; char *eps = !names && !S.wiki ? eps_text() : NULL; storyfmt_set_episodes(eps);
  char *body = names ? storyfmt_request(S.title, S.year, S.series, S.c, S.n) : storyfmt_rel_request(S.title, S.year, S.series, S.c, S.n, S.wiki); storyfmt_set_episodes(NULL); free(eps);
  if (!body) { *phase() = SWA_FAILED; return; }
  int now_m = -1; if (hasG) { double now = app_now(); for (int k = 0; k < NMOD; k++) { int mm = (S.model + k) % NMOD; if (modRest[mm] <= now) { now_m = mm; break; } } }
  int alt = now_m < 0 && ai_alt_ready();
  if (now_m >= 0) S.model = now_m; else if (!alt) { if (!hasG || !ready_model()) { if (!hasG) { S.nextAt = app_now() + 20; } free(body); return; } }
  const char *m = MODELS[S.model];
  if (!strncmp(m, "gemini-2.5", 10)) { cJSON *j = cJSON_Parse(body); cJSON *gc = cJSON_GetObjectItem(j, "generationConfig"); /* (the 2.5 models: no thinking for the names, the TV waits; a little for the bonds) */
    if (gc) { cJSON_AddNumberToObject(cJSON_AddObjectToObject(gc, "thinkingConfig"), "thinkingBudget", names ? 0 : 1024); char *b2 = cJSON_PrintUnformatted(j); if (b2) { free(body); body = b2; } } cJSON_Delete(j); }
  char url[300], hd[220]; mtrans_gemini_req(key, m, url, sizeof url, hd, sizeof hd); /* (OUSWISFLIX: the user's key straight, else the app's server) */ memset(key, 0, sizeof key);
  S.busy = 1; fprintf(stderr, "[storyw] asking %s for %s%s\n", alt ? "the AI after Gemini" : m, names ? "the names" : "the bonds", !names && S.wiki ? " (with the Wikipedia page)" : !names && epsN ? " (with the episodes' summaries)" : ""); ai_post("storyw", alt ? NULL : url, alt ? NULL : hd, body, names ? NAMES_WAIT : BONDS_WAIT, on_ai, tok_ud()); free(body); }

/* ---- an actor's other works ---- */
#define NW 4
static struct { int tid, state, n; unsigned use; StoryWork w[STORY_MAXW]; } W[NW]; static unsigned wUse;
static void on_works(int st, const unsigned char *b, size_t n, void *ud) {
  int tid = (int)(intptr_t)ud; for (int i = 0; i < NW; i++) if (W[i].tid == tid && W[i].state == 0) {
    W[i].state = 1; if (st == 200 && b) { char k[64]; snprintf(k, sizeof k, "sw1w:%d:%s", tid, i18n_lang()); cache_write(k, b, n); W[i].n = storyfmt_works((const char *)b, n, S.tmdb, S.series, W[i].w, STORY_MAXW);  fprintf(stderr, "[storyw] %d works of the actor\n", W[i].n); }
    S.gen++; return; } }
int storyw_works(int tid, const StoryWork **out) {
  *out = NULL; if (tid <= 0) return 0; for (int i = 0; i < NW; i++) if (W[i].tid == tid) { W[i].use = ++wUse; if (!W[i].state) return -1; *out = W[i].w; return W[i].n; }
  int s = 0; for (int i = 1; i < NW; i++) if (W[i].use < W[s].use) s = i; memset(&W[s], 0, sizeof W[s]); W[s].tid = tid; W[s].use = ++wUse;
  char k[64]; snprintf(k, sizeof k, "sw1w:%d:%s", tid, i18n_lang()); size_t len = 0; unsigned char *d = cache_read(k, WORK_AGE, &len);
  if (d) { W[s].n = storyfmt_works((const char *)d, len, S.tmdb, S.series, W[s].w, STORY_MAXW); W[s].state = 1; fprintf(stderr, "[storyw] %d works of the actor\n", W[s].n); free(d); *out = W[s].w; return W[s].n; }
  char p[96]; snprintf(p, sizeof p, "/person/%d/combined_credits?language=%s", tid, !strcmp(i18n_lang(), "ar") ? "ar" : "en-US");
  if (!tmdb_request(p, on_works, (void *)(intptr_t)tid)) { W[s].state = 1; return 0; }
  return -1; }

typedef struct { void (*cb)(const char *, void *); void *ud; } WAsk;
static void on_wext(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; WAsk *a = ud; cJSON *j = st == 200 ? net_json(b) : NULL; a->cb(js_str(j, "imdb_id", ""), a->ud); net_json_free(j); free(a); }
void storyw_work_imdb(int id, int tv, void (*cb)(const char *, void *), void *ud) {
  WAsk *a = malloc(sizeof *a); if (!a || id <= 0) { free(a); cb("", ud); return; } a->cb = cb; a->ud = ud;
  char p[96]; snprintf(p, sizeof p, tv ? "/tv/%d/external_ids" : "/movie/%d/external_ids", id);
  if (!tmdb_request(p, on_wext, a)) { free(a); cb("", ud); } }
