/* OUSWISFLIX: Private Cinema's fill from TMDB's best rated titles of a mood's kind (see cinefill.h) */
#include "core/cinefill.h"
#include "core/tmdb.h"
#include "core/taste.h"
#include "core/tastemood.h"
#include "core/app.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define PER 14 /* (of each kind's first page: some have no IMDb id or no picture) */
typedef struct { char imdb[24], name[200], poster[200], bg[200], ov[1024]; int tid, tv, year; float vote; } Ent;
typedef struct { int mood, lists, pend, n; Ent e[2 * PER]; } Job;
typedef struct { Job *j; int i; } One;
static int state[TMD_N];    /* 0 never asked, 1 asked, 2 kept */
static Job *kept[TMD_N];

/* each mood's kind as TMDB's discover asks it (films; series where TMDB has the genre): the lines Majid drew kept
   (no cartoon in the grown-up moods, Romantic with drama, no romantic comedy, no crime or investigation in Epic) */
static const char *mood_query(int mood, int tv) {
  switch (mood) {
    case TMD_MIND: return tv ? "with_genres=9648&without_genres=16,10762,35" : "with_genres=9648&without_genres=16,10751,35,27";
    case TMD_ACTION: return tv ? "with_genres=10759&without_genres=16,10762,35" : "with_genres=28&without_genres=16,10751,35";
    case TMD_THRILL: return tv ? "with_genres=80&without_genres=16,10762,35" : "with_genres=53&without_genres=16,10751,35,27,10749";
    case TMD_FUNNY: return tv ? "with_genres=35&without_genres=99" : "with_genres=35&without_genres=27,99";
    case TMD_ROMANCE: return tv ? NULL : "with_genres=10749,18&without_genres=16,10751,80,27,53,10752,35";
    case TMD_EPIC: return tv ? "with_genres=10765%7C10768&without_genres=80,9648,16,35" : "with_genres=12%7C14%7C36%7C10752&without_genres=80,9648,27,53,16,35&with_runtime.gte=125";
    case TMD_SCARY: return tv ? NULL : "with_genres=27&without_genres=35,16,10751";
    case TMD_TRUE: return tv ? "with_genres=99&without_genres=16,10762" : "with_genres=36%7C99&without_genres=16";
    case TMD_FEELGOOD: return tv ? "with_genres=35%7C10751&without_genres=80,99,10768" : "with_genres=35%7C10402%7C10751&without_genres=27,53,80,10752,99";
    case TMD_SURPRISE: return "without_genres=16,10762";
  }
  return NULL; }

static void done_one(Job *j) {
  if (j->lists > 0 || j->pend > 0) return;
  int got = 0; for (int i = 0; i < j->n; i++) got += !strncmp(j->e[i].imdb, "tt", 2);
  kept[j->mood] = j; state[j->mood] = 2; fprintf(stderr, "[cinema] fill %d: %d titles from TMDB\n", j->mood, got); }
static void on_ids(int st, const unsigned char *b, size_t len, void *ud) {
  One *k = ud; Job *j = k->j; Ent *e = &j->e[k->i]; free(k);
  cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const char *im = cJSON_GetStringValue(cJSON_GetObjectItem(d, "imdb_id"));
  if (im && !strncmp(im, "tt", 2) && strlen(im) < sizeof e->imdb) snprintf(e->imdb, sizeof e->imdb, "%s", im);
  cJSON_Delete(d); j->pend--; done_one(j); }
static void on_list(int st, const unsigned char *b, size_t len, void *ud) {
  Job *j = (Job *)((uintptr_t)ud & ~(uintptr_t)1); int tv = (int)((uintptr_t)ud & 1), took = 0;
  cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *r;
  cJSON_ArrayForEach(r, cJSON_GetObjectItem(d, "results")) { if (took >= PER || j->n >= 2 * PER) break;
    int id = (int)cJSON_GetNumberValue(cJSON_GetObjectItem(r, "id")); const char *pp = cJSON_GetStringValue(cJSON_GetObjectItem(r, "poster_path")), *bp = cJSON_GetStringValue(cJSON_GetObjectItem(r, "backdrop_path"));
    if (id <= 0 || !pp || !bp) continue;
    unsigned short g[6]; int ng = 0; const cJSON *gi; cJSON_ArrayForEach(gi, cJSON_GetObjectItem(r, "genre_ids")) if (ng < 6) g[ng++] = (unsigned short)cJSON_GetNumberValue(gi);
    if (!tm_mood_loose(j->mood, tv ? 's' : 'm', g, ng)) continue; /* (the same kind as the mood's own fill: core/tastemood.h) */
    Ent *e = &j->e[j->n]; memset(e, 0, sizeof *e); e->tid = id; e->tv = tv; e->vote = (float)cJSON_GetNumberValue(cJSON_GetObjectItem(r, "vote_average"));
    const char *nm = cJSON_GetStringValue(cJSON_GetObjectItem(r, tv ? "name" : "title")), *ov = cJSON_GetStringValue(cJSON_GetObjectItem(r, "overview")), *dt = cJSON_GetStringValue(cJSON_GetObjectItem(r, tv ? "first_air_date" : "release_date"));
    snprintf(e->name, sizeof e->name, "%s", nm ? nm : ""); snprintf(e->poster, sizeof e->poster, "https://image.tmdb.org/t/p/w342%s", pp);
    snprintf(e->bg, sizeof e->bg, "https://image.tmdb.org/t/p/w1280%s", bp); if (ov) snprintf(e->ov, sizeof e->ov, "%s", ov);
    if (dt && strlen(dt) >= 4) e->year = atoi(dt);
    if (!e->name[0]) continue;
    One *k = calloc(1, sizeof *k); if (!k) continue; k->j = j; k->i = j->n; char p[96]; snprintf(p, sizeof p, "/%s/%d/external_ids", tv ? "tv" : "movie", id);
    j->n++; took++; j->pend++; if (!tmdb_request(p, on_ids, k)) { free(k); j->pend--; } }
  cJSON_Delete(d); j->lists--; done_one(j); }

void cinefill_ask(int mood) {
  if (mood <= TMD_FORYOU || mood >= TMD_MORE || state[mood] || !tmdb_has_key()) return;
  Job *j = calloc(1, sizeof *j); if (!j) return; j->mood = mood; state[mood] = 1; const char *lang = app_rtl() ? "ar" : "en-US";
  for (int tv = 0; tv < 2; tv++) { const char *q = mood_query(mood, tv); if (!q) continue; char path[400];
    snprintf(path, sizeof path, "/discover/%s?language=%s&%s&sort_by=vote_average.desc&vote_count.gte=%d&include_adult=false&page=1", tv ? "tv" : "movie", lang, q, tv ? 200 : 800);
    j->lists++; if (!tmdb_request(path, on_list, (void *)((uintptr_t)j | (uintptr_t)tv))) j->lists--; }
  if (!j->lists) { kept[mood] = j; state[mood] = 2; fprintf(stderr, "[cinema] fill %d: TMDB not asked\n", mood); }
  else fprintf(stderr, "[cinema] fill %d: TMDB asked\n", mood); }
int cinefill_ready(int mood) { return mood > TMD_FORYOU && mood < TMD_MORE && state[mood] == 2; }

static int watched(const char *id) { cJSON *l = lib_get(id); const cJSON *s = l ? cJSON_GetObjectItem(l, "state") : NULL;
  return cJSON_GetNumberValue(cJSON_GetObjectItem(s, "timesWatched")) > 0 || cJSON_GetNumberValue(cJSON_GetObjectItem(s, "overallTimeWatched")) > 5 * 60000.0; }
int cinefill_add(int mood, ItemList *out, int max) {
  if (!cinefill_ready(mood) || !kept[mood] || out->n >= max) return 0; Job *j = kept[mood]; int add = 0;
  if (!out->items) { out->items = calloc((size_t)max + 1, sizeof(Item)); if (!out->items) return 0; out->n = 0; }
  for (int i = 0; i < j->n && out->n < max; i++) { Ent *e = &j->e[i]; if (strncmp(e->imdb, "tt", 2) || taste_hidden(e->imdb) || lib_has(e->imdb) || watched(e->imdb)) continue;
    int dup = 0; for (int k = 0; k < out->n && !dup; k++) dup = !strcmp(out->items[k].id, e->imdb); if (dup) continue;
    cJSON *m = cJSON_CreateObject(); const char *ty = e->tv ? "series" : "movie"; cJSON_AddStringToObject(m, "id", e->imdb); cJSON_AddStringToObject(m, "type", ty); cJSON_AddStringToObject(m, "name", e->name);
    cJSON_AddStringToObject(m, "poster", e->poster); cJSON_AddStringToObject(m, "background", e->bg); if (e->ov[0]) cJSON_AddStringToObject(m, "description", e->ov);
    if (e->year) cJSON_AddNumberToObject(m, "year", e->year); if (e->vote > 0) cJSON_AddNumberToObject(m, "imdbRating", (int)(e->vote * 10 + 0.5f) / 10.0);
    sb_fill_item(&out->items[out->n++], m, ty); cJSON_Delete(m); add++; }
  out->total = out->n; return add; }
float cinefill_vote(const char *id) {
  for (int m = 0; m < TMD_N && id && *id; m++) { Job *j = kept[m]; for (int i = 0; j && i < j->n; i++) if (!strcmp(j->e[i].imdb, id)) return j->e[i].vote; }
  return 0; }
