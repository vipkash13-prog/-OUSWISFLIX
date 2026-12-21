/* OUSWISFLIX: the Story World's plain parts (storyfmt.h) */
#include "core/storyfmt.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int storyfmt_has_arabic(const char *s) { if (!s) return 0; for (const unsigned char *p = (const unsigned char *)s; *p; p++) if (*p >= 0xd8 && *p <= 0xdb) return 1; return 0; }
static const char *jstr(const cJSON *o, const char *k) { const cJSON *v = o ? cJSON_GetObjectItemCaseSensitive(o, k) : NULL; return cJSON_IsString(v) && v->valuestring ? v->valuestring : ""; }
static double jnum(const cJSON *o, const char *k) { const cJSON *v = o ? cJSON_GetObjectItemCaseSensitive(o, k) : NULL; return cJSON_IsNumber(v) ? v->valuedouble : 0; }
static void tidy(char *s) { /* spaces trimmed and tidied, no line breaks */
  char *w = s; int sp = 1; for (char *r = s; *r; r++) { char ch = *r == '\n' || *r == '\r' || *r == '\t' ? ' ' : *r; if (ch == ' ') { if (sp) continue; sp = 1; } else sp = 0; *w++ = ch; }
  *w = 0; while (w > s && w[-1] == ' ') *--w = 0; }

/* a part that is no character: the actor as themselves, or no name at all */
static int no_part(const char *ch) {
  char t[128]; snprintf(t, sizeof t, "%s", ch); tidy(t); if (!t[0]) return 1;
  static const char *const SELF[] = { "himself", "herself", "themselves", "self", "themself", "narrator", "host", "uncredited" };
  char l[128]; size_t i = 0; for (; t[i] && i + 1 < sizeof l; i++) l[i] = (char)tolower((unsigned char)t[i]); l[i] = 0;
  for (size_t k = 0; k < sizeof SELF / sizeof *SELF; k++) { size_t n = strlen(SELF[k]); if (!strncmp(l, SELF[k], n) && (!l[n] || l[n] == ' ' || l[n] == '(' || l[n] == '-' || l[n] == ',')) return 1; }
  return 0; }
typedef struct { StoryChar c; double key; } Cand;
static int by_key(const void *a, const void *b) { double x = ((const Cand *)a)->key, y = ((const Cand *)b)->key; return x < y ? -1 : x > y; }
int storyfmt_cast(const char *json, size_t len, int series, StoryChar *out, int max) {
  if (!json || !out || max <= 0) return 0; cJSON *j = cJSON_ParseWithLength(json, len); if (!j) return 0;
  const cJSON *cast = cJSON_GetObjectItemCaseSensitive(j, "cast"); int total = cJSON_GetArraySize(cast); if (total <= 0) { cJSON_Delete(j); return 0; }
  Cand *cd = calloc((size_t)total, sizeof *cd); if (!cd) { cJSON_Delete(j); return 0; } int n = 0; const cJSON *x;
  cJSON_ArrayForEach(x, cast) {
    const char *ch = jstr(x, "character"); int eps = 0;
    if (series) { const cJSON *r, *best = NULL; int be = -1; cJSON_ArrayForEach(r, cJSON_GetObjectItemCaseSensitive(x, "roles")) { int e = (int)jnum(r, "episode_count"); if (!no_part(jstr(r, "character")) && e > be) { be = e; best = r; } }
      ch = best ? jstr(best, "character") : ""; eps = (int)jnum(x, "total_episode_count"); if (!eps && be > 0) eps = be; }
    if (no_part(ch) || !*jstr(x, "name")) continue;
    char t[128]; snprintf(t, sizeof t, "%s", ch); tidy(t); int dup = 0; for (int i = 0; i < n && !dup; i++) dup = !strcasecmp(cd[i].c.ch, t); if (dup) continue; /* (a part once) */
    Cand *c = &cd[n++]; snprintf(c->c.ch, sizeof c->c.ch, "%s", t); snprintf(c->c.actor, sizeof c->c.actor, "%s", jstr(x, "name")); tidy(c->c.actor);
    const char *pp = jstr(x, "profile_path"); if (*pp == '/') snprintf(c->c.img, sizeof c->c.img, "https://image.tmdb.org/t/p/w185%s", pp);
    c->c.tid = (int)jnum(x, "id"); c->c.eps = eps; c->c.order = (int)jnum(x, "order");
    c->key = series ? -(double)eps * 1000.0 + c->c.order * 0.001 + n * 1e-6 : c->c.order + n * 1e-6; } /* (a series: the most episodes first, then billing) */
  cJSON_Delete(j); qsort(cd, (size_t)n, sizeof *cd, by_key);
  if (series && n > max) { int keep = n; while (keep > max && cd[keep - 1].c.eps < 2) keep--; n = keep; } /* (a series: one-episode parts make way first) */
  if (n > max) n = max; for (int i = 0; i < n; i++) out[i] = cd[i].c; free(cd); return n; }

char *storyfmt_request(const char *title, const char *year, int series, const StoryChar *c, int n) {
  if (!title || !c || n <= 0) return NULL;
  cJSON *arr = cJSON_CreateArray(); if (!arr) return NULL;
  for (int i = 0; i < n; i++) { cJSON *o = cJSON_CreateObject(); cJSON_AddNumberToObject(o, "i", i); cJSON_AddStringToObject(o, "character", c[i].ch); cJSON_AddStringToObject(o, "actor", c[i].actor); if (series) cJSON_AddNumberToObject(o, "episodes", c[i].eps); cJSON_AddItemToArray(arr, o); }
  char *list = cJSON_PrintUnformatted(arr); cJSON_Delete(arr); if (!list) return NULL;
  size_t cap = strlen(list) + strlen(title) + 2400; char *pr = malloc(cap); if (!pr) { free(list); return NULL; }
  snprintf(pr, cap, "You know films and TV series well and you write for Arabic viewers. The work is the %s \"%s\"%s%s%s. "
    "Below is a JSON list of its characters as TMDB lists them, each with its index i, the character, the actor who plays it%s. "
    "For every one, reply with: i; name: the character's name written in Arabic letters as Arabic viewers know it (a title such as Lord or Queen in Arabic too); "
    "actor: the actor's name in Arabic letters; bio: one or two short sentences in Modern Standard Arabic saying who the character is as they first appear in the work "
    "(their place in the story, their family or house, their job), revealing nothing that happens later: no deaths, betrayals, hidden parents or identities, twists or endings; "
    "write an empty bio when you do not know this character of this work for certain, never guess; tier: 1 for the main protagonist (at most two characters), 2 for the other main characters, 3 for the rest. "
    "Use only Arabic letters in name, actor and bio, never Latin letters.\n\n%s",
    series ? "TV series" : "film", title, year && *year ? " (" : "", year && *year ? year : "", year && *year ? ")" : "", series ? " and the number of episodes they are in" : "", list);
  free(list);
  cJSON *rq = cJSON_CreateObject(), *cs = cJSON_AddArrayToObject(rq, "contents"), *ct = cJSON_CreateObject(), *ps = cJSON_AddArrayToObject(ct, "parts"), *p = cJSON_CreateObject();
  cJSON_AddItemToArray(cs, ct); cJSON_AddItemToArray(ps, p); cJSON_AddStringToObject(p, "text", pr); free(pr);
  cJSON *gc = cJSON_AddObjectToObject(rq, "generationConfig"); cJSON_AddNumberToObject(gc, "temperature", 0.2); cJSON_AddStringToObject(gc, "responseMimeType", "application/json");
  cJSON *sc = cJSON_AddObjectToObject(gc, "responseSchema"); cJSON_AddStringToObject(sc, "type", "OBJECT");
  cJSON *pr0 = cJSON_AddObjectToObject(sc, "properties"), *chs = cJSON_AddObjectToObject(pr0, "characters"); cJSON_AddStringToObject(chs, "type", "ARRAY");
  cJSON *it = cJSON_AddObjectToObject(chs, "items"); cJSON_AddStringToObject(it, "type", "OBJECT"); cJSON *ip = cJSON_AddObjectToObject(it, "properties");
  static const char *const F[5][2] = { { "i", "INTEGER" }, { "name", "STRING" }, { "actor", "STRING" }, { "bio", "STRING" }, { "tier", "INTEGER" } };
  cJSON *req = cJSON_AddArrayToObject(it, "required"); for (int k = 0; k < 5; k++) { cJSON_AddStringToObject(cJSON_AddObjectToObject(ip, F[k][0]), "type", F[k][1]); cJSON_AddItemToArray(req, cJSON_CreateString(F[k][0])); }
  cJSON_AddItemToArray(cJSON_AddArrayToObject(sc, "required"), cJSON_CreateString("characters"));
  char *body = cJSON_PrintUnformatted(rq); cJSON_Delete(rq); return body; }

/* Arabic, without Latin letters: kept; else nothing */
static void put_ar(char *dst, size_t cap, const char *src) {
  dst[0] = 0; if (!src || !storyfmt_has_arabic(src)) return; for (const char *p = src; *p; p++) if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) return;
  snprintf(dst, cap, "%s", src); tidy(dst); }
static int take_list(const cJSON *list, StoryChar *c, int n) {
  if (!cJSON_IsArray(list)) return -1; int got = 0; const cJSON *x;
  cJSON_ArrayForEach(x, list) { const cJSON *iv = cJSON_GetObjectItemCaseSensitive(x, "i"); if (!cJSON_IsNumber(iv)) continue; int i = (int)iv->valuedouble; if (i < 0 || i >= n) continue;
    put_ar(c[i].arName, sizeof c[i].arName, jstr(x, "name")); put_ar(c[i].arActor, sizeof c[i].arActor, jstr(x, "actor")); put_ar(c[i].bio, sizeof c[i].bio, jstr(x, "bio"));
    int t = (int)jnum(x, "tier"); c[i].tier = t >= 1 && t <= 3 ? t : 3; if (c[i].arName[0]) got++; }
  return got; }
int storyfmt_answer(const char *body, size_t len, StoryChar *c, int n) {
  if (!body || !len || !c || n <= 0) return -1; cJSON *j = cJSON_ParseWithLength(body, len); if (!j) return -1;
  const cJSON *cd = cJSON_GetArrayItem(cJSON_GetObjectItem(j, "candidates"), 0), *ps = cJSON_GetObjectItem(cJSON_GetObjectItem(cd, "content"), "parts");
  size_t tl = 0; for (int i = 0; i < cJSON_GetArraySize(ps); i++) { const char *s = cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetArrayItem(ps, i), "text")); if (s) tl += strlen(s); }
  char *txt = malloc(tl + 1); if (!txt) { cJSON_Delete(j); return -1; } txt[0] = 0;
  for (int i = 0; i < cJSON_GetArraySize(ps); i++) { const char *s = cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetArrayItem(ps, i), "text")); if (s) strcat(txt, s); } /* (an answer may come in several parts) */
  cJSON_Delete(j);
  char *a = txt; while (*a && *a != '{') a++; char *e = a + strlen(a); while (e > a && e[-1] != '}') e--; /* (a stray word or a ```json fence round it) */
  cJSON *o = e > a ? cJSON_ParseWithLength(a, (size_t)(e - a)) : NULL; free(txt);
  int r = o ? take_list(cJSON_GetObjectItemCaseSensitive(o, "characters"), c, n) : -1; cJSON_Delete(o); return r; }
char *storyfmt_keep(const StoryChar *c, int n) {
  cJSON *o = cJSON_CreateObject(), *l = cJSON_AddArrayToObject(o, "characters"); if (!l) { cJSON_Delete(o); return NULL; }
  for (int i = 0; i < n; i++) { cJSON *x = cJSON_CreateObject(); cJSON_AddNumberToObject(x, "i", i); cJSON_AddStringToObject(x, "ch", c[i].ch); cJSON_AddStringToObject(x, "name", c[i].arName); cJSON_AddStringToObject(x, "actor", c[i].arActor); cJSON_AddStringToObject(x, "bio", c[i].bio); cJSON_AddNumberToObject(x, "tier", c[i].tier); cJSON_AddItemToArray(l, x); }
  char *s = cJSON_PrintUnformatted(o); cJSON_Delete(o); return s; }
int storyfmt_restore(const char *kept, size_t len, StoryChar *c, int n) {
  if (!kept || !len) return -1; cJSON *o = cJSON_ParseWithLength(kept, len); if (!o) return -1; const cJSON *l = cJSON_GetObjectItemCaseSensitive(o, "characters"), *x;
  int same = cJSON_GetArraySize(l) == n; int i = 0; cJSON_ArrayForEach(x, l) { if (i >= n || strcmp(jstr(x, "ch"), c[i].ch)) { same = 0; break; } i++; } /* (the cast changed since: asked again) */
  int r = same ? take_list(l, c, n) : -1; cJSON_Delete(o); return r; }

void storyfmt_layout(int n, float cx, float cy, float *x, float *y, float *d) {
  if (n <= 0) return; x[0] = cx; y[0] = cy; d[0] = 200;
  int r1 = n - 1 < 6 ? n - 1 : 6, r2 = n - 1 - r1; if (r2 > 10) r2 = 10;
  float rx1 = r2 ? 430 : 470, ry1 = r2 ? 255 : 300;
  for (int k = 0; k < r1; k++) { double a = -M_PI / 2 + 2 * M_PI * k / r1; x[1 + k] = cx + (float)(rx1 * cos(a)); y[1 + k] = cy + (float)(ry1 * sin(a)); d[1 + k] = 136; }
  for (int k = 0; k < r2; k++) { double a = -M_PI / 2 + M_PI / r2 + 2 * M_PI * k / r2; x[1 + r1 + k] = cx + (float)(790 * cos(a)); y[1 + r1 + k] = cy + (float)(350 * sin(a)); d[1 + r1 + k] = 104; } }

int storyfmt_nav(const float *x, const float *y, int n, int cur, int dx, int dy) {
  if (cur < 0 || cur >= n) return cur; int best = cur; double bs = 1e18;
  for (int j = 0; j < n; j++) { if (j == cur) continue; double vx = x[j] - x[cur], vy = y[j] - y[cur], pr = vx * dx + vy * dy, pp = fabs(vx * dy - vy * dx);
    if (pr <= 20) continue; double s = pr + 2.2 * pp; if (s < bs) { bs = s; best = j; } }
  return best; }

static int by_votes(const void *a, const void *b) { double x = ((const StoryWork *)a)->votes, y = ((const StoryWork *)b)->votes; return x > y ? -1 : x < y; }
int storyfmt_works(const char *json, size_t len, int skipId, int skipTv, StoryWork *out, int max) {
  if (!json || !out || max <= 0) return 0; cJSON *j = cJSON_ParseWithLength(json, len); if (!j) return 0;
  const cJSON *cast = cJSON_GetObjectItemCaseSensitive(j, "cast"), *x; int total = cJSON_GetArraySize(cast); if (total <= 0) { cJSON_Delete(j); return 0; }
  StoryWork *w = calloc((size_t)total, sizeof *w); if (!w) { cJSON_Delete(j); return 0; } int n = 0;
  cJSON_ArrayForEach(x, cast) { int tv = !strcmp(jstr(x, "media_type"), "tv"); int id = (int)jnum(x, "id"); const char *pp = jstr(x, "poster_path");
    if (!id || *pp != '/' || (id == skipId && tv == skipTv) || no_part(jstr(x, "character"))) continue;
    int dup = 0; for (int i = 0; i < n && !dup; i++) dup = w[i].id == id && w[i].tv == tv; if (dup) continue;
    StoryWork *o = &w[n++]; o->id = id; o->tv = tv; o->votes = jnum(x, "vote_count"); snprintf(o->title, sizeof o->title, "%s", tv ? jstr(x, "name") : jstr(x, "title")); tidy(o->title);
    snprintf(o->poster, sizeof o->poster, "https://image.tmdb.org/t/p/w185%s", pp); }
  cJSON_Delete(j); qsort(w, (size_t)n, sizeof *w, by_votes); if (n > max) n = max; memcpy(out, w, (size_t)n * sizeof *w); free(w); return n; }
