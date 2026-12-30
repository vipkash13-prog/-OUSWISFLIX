/* OUSWISFLIX: Private Cinema (OUSWIS PRIVATE CINEMA), a page of its own: its tab in the top bar, after My Space
   (core/app.c), nowhere else (Home, My Space, the Movies and Series pages show nothing of it). Royal black and
   champagne gold, laid out for a 1920x1080 TV and the remote:
   - The premiere: a big backdrop of the pick shown (For you's picks, or the chosen mood's), its name, words and facts,
     Watch now, Details, Another one (the next pick) and All picks for this mood (Discover on it; with no mood chosen:
     Discover as it is); its picks turn by themselves while the focus is elsewhere, the dots under them say which.
   - Star journey: the stars of this profile's taste (the cast of what it watched, core/cinepick.c); OK opens a star's
     works (screens/similar.c).
   - Choose your mood: Taste's own moods (core/taste.c, no second engine) in the cinema's words, each tile with its
     best pick's picture; OK makes it the page's mood: the premiere and Discover more show its picks.
   - Discover more: the picks shown, a title page each, and Discover's door at the row's end.
   Everything is the profile's own data (Taste, its history, TMDB's words and pictures); nothing made up. Back leaves
   for the page it was opened from (its tab pushes it on the back stack). The page is laid out for the reading start:
   the design's right in Arabic, mirrored in a left-to-right language. The mood lit in Discover is the profile's again
   when the cinema is left (unless All picks took it there). */
#include "screens/cinema.h"
#include "core/app.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "core/json.h"
#include "core/store.h"
#include "core/taste.h"
#include "core/stremio.h"
#include "core/credits.h"
#include "core/cinepick.h"
#include "core/tmdb.h"
#include "core/rating.h"
#include "core/profiles.h"
#include "core/mtrans.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/sound.h"
#include "ui/widgets.h"
#include "screens/player.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>

/* the cinema's royal palette: black, champagne gold (its light, its body and its depth) */
#define INK RGB(7, 6, 5)
#define INK_A(a) RGBA(7, 6, 5, (a))
#define GOLD RGB(214, 178, 110)
#define GOLD_A(a) RGBA(214, 178, 110, (a))
#define GOLDL RGB(240, 212, 156)
#define GOLDL_A(a) RGBA(240, 212, 156, (a))
#define GOLDD RGB(150, 112, 52)
#define GOLDD_A(a) RGBA(150, 112, 52, (a))
extern void board_disc_set_type(const char *t);
extern const char *board_home_type(void);

enum { Z_HERO = 0, Z_STARS, Z_MOODS, Z_MORE };
static const char *const ZN[4] = { "premiere", "stars", "moods", "discover more" };
static struct {
  char type[16]; int zone, btn, star, mood, more, held, pIdx, savedMood, keepMood, entered, waiting;
  ItemList picks; double rotAt, enterAt, changeAt;
  Tween sy, fx, fy, fw, fh, starOff, moodOff, moreOff; int focusSet;
  char bgFor[512]; char tileArt[CP_NMOODS][512]; int tileDone[CP_NMOODS], tileNext, tasteWas;
  char lastPick[SB_ID]; char art[512], artPrev[512]; double artAt; int barWas;
  int room, card; double moodAt, roomAt; /* (room -1: the lobby, its three doors; else the room its door opened: RM_*) */
} C;
enum { RM_MOODS = 0, RM_STARS, RM_DISC };
static const char *const RMN[3] = { "moods", "stars", "discover" };

/* ---- the Arabic page has Arabic words only: a source's Arabic first, else the machine's translation (core/mtrans.c,
   as it is, asked as other pages ask it), else the name in Arabic letters (core/cinepick.c); words of no Arabic left out ---- */
static int ar_ui(void) { return !strcmp(i18n_lang(), "ar"); }
static int has_ar(const char *s) { for (const unsigned char *q = (const unsigned char *)s; s && *q; q++) if (*q >= 0xd8 && *q <= 0xdb) return 1; return 0; }
static int has_latin(const char *s) { for (const char *q = s; s && *q; q++) if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z')) return 1; return 0; }
static const char *ar_name(const char *en) { /* a name: translated if the machine has it, else in Arabic letters */
  if (!ar_ui() || !en || !*en || !has_latin(en)) return en; const char *m = mtrans_ar(en); if (m && has_ar(m) && !has_latin(m)) return m;
  static char b[6][256]; static int k; k = (k + 1) % 6; cp_ar_letters(en, b[k], sizeof b[k]); return b[k]; }
static const char *ar_words(const char *t) { /* words: translated, else none */
  if (!ar_ui() || !t || !*t || !has_latin(t)) return t; const char *m = mtrans_ar(t); return m && has_ar(m) ? m : NULL; }


/* ---- the stars of this profile's taste: the cast of its newest watched titles, counted (core/cinepick.c) ---- */
#define CIN_WATCHED 16
static struct { char id[CIN_WATCHED][32], ty[CIN_WATCHED][8]; int n, next, done, day; double askedAt, builtAt; char who[64]; unsigned fp; CpStars st, base; } S; /* (base: as ranked; st: the day's order) */
static const char *profile_key(void) { return profiles_active(); }
/* the stars of the day (core/cinepick.c cp_stars_day): the day as this TV counts it (SB_CINE_DAY_ADD: development, days
   ahead); what each profile was shown and when, and the day's five, kept in the store as
   "day|history|tid,tid,...|tid:day,tid:day,..." (history: the watched titles' fingerprint) */
static int cine_today(void) { time_t t = time(NULL); struct tm lt; localtime_r(&t, &lt); long off = (long)lt.tm_gmtoff; const char *a = getenv("SB_CINE_DAY_ADD");
  return (int)(((long long)t + off) / 86400) + (a ? atoi(a) : 0); }
static void stars_day(void) {
  int today = cine_today(); S.day = today; S.st = S.base; if (S.base.n <= 1) return;
  char key[96]; snprintf(key, sizeof key, "cineStars_%s", S.who); const char *v = store_get(key, "");
  int pday = -1; unsigned pfp = 0; int chosen[8], nc = 0, sT[64], sD[64], ns = 0; const char *p = v;
  if (sscanf(p, "%d|%u|", &pday, &pfp) == 2) { p = strchr(p, '|'); p = p ? strchr(p + 1, '|') : NULL;
    if (p) { p++; while (*p && *p != '|' && nc < 8) { chosen[nc++] = atoi(p); while (*p && *p != ',' && *p != '|') p++; if (*p == ',') p++; }
      if (*p == '|') p++; while (*p && ns < 64) { int t2 = 0, d2 = 0; if (sscanf(p, "%d:%d", &t2, &d2) == 2 && today - d2 <= 30) { sT[ns] = t2; sD[ns] = d2; ns++; } while (*p && *p != ',') p++; if (*p == ',') p++; } } }
  int ord[CP_MAXSTARS], n = 0;
  if (pday == today && pfp == S.fp && nc) { /* (the same day, the same history: the same faces in the same order) */
    int used[CP_MAXSTARS] = { 0 }; for (int c = 0; c < nc; c++) for (int i = 0; i < S.base.n; i++) if (!used[i] && S.base.s[i].tid == chosen[c]) { used[i] = 1; ord[n++] = i; break; }
    for (int i = 0; i < S.base.n; i++) if (!used[i]) ord[n++] = i; }
  else { n = cp_stars_day(&S.base, today, sT, sD, ns, 4, ord);
    int show = n < 5 ? n : 5; for (int c = 0; c < show; c++) { int tid = S.base.s[ord[c]].tid, f = -1; for (int i = 0; i < ns; i++) if (sT[i] == tid) f = i;
      if (f < 0 && ns < 64) f = ns++; if (f >= 0) { sT[f] = tid; sD[f] = today; } }
    char out[1024]; size_t k = (size_t)snprintf(out, sizeof out, "%d|%u|", today, S.fp);
    for (int c = 0; c < show && k < sizeof out; c++) k += (size_t)snprintf(out + k, sizeof out - k, "%s%d", c ? "," : "", S.base.s[ord[c]].tid);
    if (k < sizeof out) k += (size_t)snprintf(out + k, sizeof out - k, "|");
    for (int i = 0; i < ns && k < sizeof out; i++) k += (size_t)snprintf(out + k, sizeof out - k, "%s%d:%d", i ? "," : "", sT[i], sD[i]);
    if (k < sizeof out) store_set(key, out); }
  for (int i = 0; i < n; i++) S.st.s[i] = S.base.s[ord[i]]; S.st.n = n;
  fprintf(stderr, "[cinema] stars of the day %d:", today); for (int i = 0; i < (n < 5 ? n : 5); i++) fprintf(stderr, " %s", S.st.s[i].name); fprintf(stderr, "\n"); }
static void stars_start(void) {
  double now = app_now();
  const cJSON *lib = store_node("lib"), *e; struct { const cJSON *o; const char *lw; } L[200]; int nl = 0;
  cJSON_ArrayForEach(e, lib) { if (nl >= 200) break; if (!e->string || strncmp(e->string, "tt", 2)) continue; const cJSON *st = js_obj(e, "state");
    if (js_num(st, "overallTimeWatched", 0) < 10 * 60000.0 && js_num(st, "timesWatched", 0) < 1) continue;
    L[nl].o = e; L[nl].lw = js_str(st, "lastWatched", ""); nl++; }
  for (int i = 1; i < nl; i++) { __typeof__(L[0]) v = L[i]; int k = i - 1; while (k >= 0 && strcmp(L[k].lw, v.lw) < 0) { L[k + 1] = L[k]; k--; } L[k + 1] = v; } /* newest first (ISO times) */
  unsigned fp = 2166136261u; for (int i = 0; i < nl && i < CIN_WATCHED; i++) for (const char *q = L[i].o->string; *q; q++) { fp ^= (unsigned char)*q; fp *= 16777619u; } /* (which titles, in which order) */
  if (!strcmp(S.who, profile_key()) && fp == S.fp && (S.done || S.n)) { if (S.done && S.day != cine_today()) stars_day(); return; } /* (the same history: no new reading; a new day: the next faces) */
  memset(&S, 0, sizeof S); snprintf(S.who, sizeof S.who, "%s", profile_key()); S.fp = fp; cp_stars_clear(&S.st); cp_stars_clear(&S.base);
  for (int i = 0; i < nl && S.n < CIN_WATCHED; i++) { snprintf(S.id[S.n], sizeof S.id[0], "%s", L[i].o->string); snprintf(S.ty[S.n], sizeof S.ty[0], "%s", !strcmp(js_str(L[i].o, "type", "movie"), "series") ? "series" : "movie"); S.n++; }
  S.askedAt = now; if (!S.n) { S.done = 1; S.builtAt = now; }
  fprintf(stderr, "[cinema] stars: %d watched titles to read\n", S.n);
}
static void stars_tick(void) { /* one title at a time: the title page's own people stay in the small memory of core/credits.c */
  if (S.done) return; double now = app_now();
  while (S.next < S.n) { const Credit *c = NULL; int k = credits_get(S.ty[S.next], S.id[S.next], &c);
    if (k < 0 && now - S.askedAt < 8) return; /* (on its way; a title that never answers is skipped after 8 s) */
    if (k > 0 && c) cp_stars_add(&S.st, c, k, 6, S.next);
    S.next++; S.askedAt = now; }
  cp_stars_rank(&S.st); S.base = S.st; stars_day(); S.done = 1; S.builtAt = now;
  fprintf(stderr, "[cinema] stars: %d from %d titles\n", S.st.n, S.st.titles);
}
static int nstars(void) { return S.done ? (S.st.n > 12 ? 12 : S.st.n) : 0; }
/* a star's name in the app's language: in Arabic, TMDB's own from the title it came from (the names a title page's
   lookup keeps, core/tmdb.c), else the machine's, else in Arabic letters; never in Latin letters */
static const char *star_name(int i) {
  const char *en = S.st.s[i].name; if (!ar_ui() || !has_latin(en)) return en;
  int f = S.st.s[i].first; if (f >= 0 && f < S.n) { const TmdbLoc *L = tmdb_loc(S.ty[f], S.id[f], 0); const char *a = tmdb_person_name(L, en); if (a && has_ar(a)) return a;
    if (tmdb_state(S.ty[f], S.id[f], 0) == TMDB_PENDING) { static char b[12][256]; cp_ar_letters(en, b[i % 12], sizeof b[0]); return b[i % 12]; } } /* (TMDB on its way: the letters meanwhile, the machine not asked yet) */
  return ar_name(en); }


/* a star's works: its IMDb id from TMDB, then the person's page of works (screens/similar.c), as a face on a title page */
static unsigned askGen;
static void on_star_imdb(const char *imdb, void *ud) {
  if ((unsigned)(uintptr_t)ud != askGen || SCR != SCR_CINEMA) return; int i = C.star; if (C.zone != Z_STARS || i >= nstars()) return;
  if (!imdb || !*imdb) { toast(T("No films found for this person"), 2600, NULL); return; }
  DetailParams p; memset(&p, 0, sizeof p); snprintf(p.it.type, sizeof p.it.type, "person"); snprintf(p.it.id, sizeof p.it.id, "%s", imdb);
  snprintf(p.it.name, sizeof p.it.name, "%s", S.st.s[i].name); if (S.st.s[i].img[0]) snprintf(p.it.poster, sizeof p.it.poster, "%s", S.st.s[i].img);
  fprintf(stderr, "[cinema] star opened: %s\n", imdb); app_go(SCR_SIM, &p, 0); }

/* ---- the picks shown: For you's (held -1) or a mood's, Taste's row for it (the same as Discover's on that pill) ---- */
static int cur_mood(void) { TasteMoment M; taste_moment(&M); return M.chosen > TMD_FORYOU && M.chosen < TMD_MORE ? M.chosen : TMD_FORYOU; }
static int held_engine(void) { return C.held >= 0 ? cp_mood_engine(C.held) : TMD_FORYOU; }
static void picks_load(int place) {
  itemlist_clear(&C.picks); C.pIdx = 0; C.held = place; int m = place >= 0 ? cp_mood_engine(place) : TMD_FORYOU; if (m < 0) return;
  taste_pick_moment(m); taste_row(&C.picks, 24); C.waiting = !taste_ready() && sb_signed_in(); /* (signed out: Taste builds nothing, so no wait shown that never ends) */
  int ns = 0; /* films and series in turn, the page's own kind first: the mood's own picks only (core/cinepick.c) */
  if (C.picks.n > 1) { int ser[24], ord[24], n = C.picks.n < 24 ? C.picks.n : 24; for (int i = 0; i < n; i++) ns += ser[i] = !strcmp(C.picks.items[i].type, "series");
    int k = cp_turns(ser, n, !strcmp(C.type, "series"), ord); Item *re = calloc((size_t)n, sizeof(Item));
    if (re && k == n) { for (int i = 0; i < n; i++) re[i] = C.picks.items[ord[i]]; memcpy(C.picks.items, re, sizeof(Item) * (size_t)n); } free(re); }
  else ns = C.picks.n && !strcmp(C.picks.items[0].type, "series");
  fprintf(stderr, "[cinema] %s %s: %d picks (%d series, %d films)\n", place >= 0 ? "mood" : "picks", place >= 0 ? cp_mood_words(place) : "for you", C.picks.n, ns, C.picks.n - ns);
  C.rotAt = app_now(); C.changeAt = app_now(); }
static const Item *pick(void) { return C.picks.n && C.pIdx < C.picks.n ? &C.picks.items[C.pIdx] : NULL; }
static void mood_restore(void) { if (!C.keepMood) taste_pick_moment(C.savedMood); }
/* a mood tile's picture: its best pick's backdrop, one mood a frame, never the same picture on two tiles */
static void tile_art_tick(void) {
  if (C.tileNext >= CP_NMOODS) { if (!C.tasteWas && taste_ready()) { C.tasteWas = 1; C.tileNext = 0; for (int i = 0; i < CP_NMOODS; i++) if (!C.tileArt[i][0]) C.tileDone[i] = 0; } return; }
  int i = C.tileNext++; if (C.tileDone[i]) return; C.tileDone[i] = 1;
  int m = cp_mood_engine(i); if (m < 0) return; ItemList l; memset(&l, 0, sizeof l); taste_pick_moment(m); taste_row(&l, 8);
  for (int q = 0; q < l.n && !C.tileArt[i][0]; q++) { const char *u = l.items[q].background[0] ? l.items[q].background : l.items[q].poster; int dup = !u[0];
    for (int o = 0; o < CP_NMOODS && !dup; o++) dup = o != i && !strcmp(C.tileArt[o], u);
    if (!dup) snprintf(C.tileArt[i], sizeof C.tileArt[i], "%s", u); }
  itemlist_clear(&l); taste_pick_moment(held_engine()); }

/* the art behind the page when it has no pick yet: For you's first pick, its backdrop */
void cinema_art(char *out, size_t cap) {
  out[0] = 0; int was = cur_mood(); taste_pick_moment(TMD_FORYOU); ItemList l; if (taste_row(&l, 4) > 0) for (int i = 0; i < l.n && !out[0]; i++) if (l.items[i].background[0]) snprintf(out, cap, "%s", l.items[i].background);
  itemlist_clear(&l); taste_pick_moment(was); }

/* the pick's words as the banner shows a title's: its name and genres in the app's language (core/tmdb.c, as they are),
   kind, genre, year, length, age */
static const char *pick_name(const Item *it) { const TmdbLoc *L = tmdb_loc(it->type, it->id, 1); return ar_name(L && L->name && L->name[0] ? L->name : it->name); }
static void pick_facts(const Item *it, char *out, size_t cap) {
  static MetaParts mp; static char mk[SB_ID + 100]; static unsigned mg; char kk[SB_ID + 100]; snprintf(kk, sizeof kk, "%s|%s", it->id, it->metaLine);
  if (strcmp(kk, mk) || mg != i18n_gen()) { snprintf(mk, sizeof mk, "%s", kk); mg = i18n_gen(); meta_prep(&mp, it->metaLine, NULL, NULL, 25); }
  const TmdbLoc *L = tmdb_loc(it->type, it->id, 1); const char *pt[6]; int n = 0;
  pt[n++] = T(strcmp(it->type, "series") ? "Movie" : "Series");
  if (L && L->ngenres > 0 && L->genres[0] && L->genres[0][0]) pt[n++] = L->genres[0]; else if (it->genre[0]) pt[n++] = T(it->genre);
  if (mp.year[0]) pt[n++] = mp.year; if (mp.rt[0]) pt[n++] = mp.rt;
  const char *ag = rating_label(it->type, it->id); if (ag && *ag) pt[n++] = ag;
  out[0] = 0; int w = 0; for (int i = 0; i < n; i++) { if (ar_ui() && has_latin(pt[i])) continue; /* (an age mark in Latin letters, a genre with no Arabic: left out) */
    size_t l = strlen(out); snprintf(out + l, cap - l, "%s%s", w++ ? "  \u2022  " : "", pt[i]); } }
static void act_play(const Item *it) { /* as Play from Home: a film its best stream, a series the episode it is at, else its page plays it */
  fprintf(stderr, "[cinema] play %s\n", it->id);
  if (strcmp(it->type, "series")) { player_choose_best(it->type, it->id, it->id); return; }
  const cJSON *st = js_obj(lib_get(it->id), "state"); const char *v = st && js_num(st, "timeOffset", 0) > 0 ? js_str(st, "video_id", "") : "";
  if (v[0] && strcmp(v, it->id)) { player_choose_best(it->type, it->id, v); return; }
  DetailParams p; memset(&p, 0, sizeof p); p.it = *it; p.playNow = 1; app_go(SCR_DETAIL, &p, 0); }

/* ---- drawing: the design's coordinates are the reading start's (Arabic: from the right), mirrored otherwise ---- */
static int R;
static float X(float x, float w) { return R ? x : SB_W - x - w; }       /* a box's left edge */
static float XT(float xr) { return R ? xr : SB_W - xr; }                 /* a text's start edge */
static float XC(float cx) { return R ? cx : SB_W - cx; }                 /* a centre */
static int AL(void) { return R ? ALIGN_RIGHT : ALIGN_LEFT; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float ease(float t) { t = clamp01(t); return 1 - (1 - t) * (1 - t) * (1 - t); }
/* a panel of the cinema: deep black glass, a warm sheen from its top, a hairline of gold, a gold thread under its title */
static void panel(float x, float y, float w, float h, float lit) {
  gfx_shadow(x, y + 18, w, h, 28, 46, BLACK_A(170));
  gfx_rrect_v(x, y, w, h, 28, RGBA(22, 18, 12, 236), RGBA(10, 8, 6, 244));
  gfx_rrect_v(x, y, w, h * 0.5f, 28, GOLDL_A((int)(16 + 10 * lit)), GOLDL_A(0));
  gfx_ring(x, y, w, h, 28, 1.5f, GOLD_A((int)(70 + 70 * lit)));
  gfx_alpha_tex(gfx_radial_tex(), R ? x + w - 520 : x - 220, y - 160, 740, 420, GOLD_A((int)(26 + 22 * lit))); } /* (a soft gold light at the title's corner) */
static void panel_title(float y, const char *icon, const char *title, const char *sub) {
  float xr = 1812; icon_draw(icon, R ? xr - 40 : SB_W - xr, y + 2, 40, GOLDL);
  text_draw(title, XT(xr - 56), y - 2, 38, 900, GOLDL, 0, 420, AL());
  if (sub) text_draw(sub, XT(xr), y + 54, 22, 500, WHITE_A(160), 0, 420, AL());
  float lx = R ? xr - 300 : SB_W - xr; gfx_rrect_h(lx, y + 92, 300, 2, 1, R ? GOLD_A(0) : GOLD_A(170), R ? GOLD_A(170) : GOLD_A(0)); }
static void chevron(float cx, float cy, int fwd) { /* the row goes on: a round gold-ringed arrow at its end */
  gfx_circle(cx, cy, 26, INK_A(200)); gfx_ring(cx - 26, cy - 26, 52, 52, 26, 1.5f, GOLD_A(170));
  int left = R ? fwd : !fwd; icon_draw(left ? "p_chev_l" : "p_chev_r", cx - 16, cy - 16, 32, GOLDL); }
/* the focus: a ring of light gold with a soft glow, gliding from one thing to the next */
static float tgx, tgy, tgw, tgh, tgr;
static void focus_at(float x, float y, float w, float h, float r) { tgx = x; tgy = y; tgw = w; tgh = h; tgr = r; }
static void focus_move(float dt) {
  (void)dt; if (tgw <= 0) return;
  if (!C.focusSet) { tween_set(&C.fx, tgx); tween_set(&C.fy, tgy); tween_set(&C.fw, tgw); tween_set(&C.fh, tgh); C.focusSet = 1; return; }
  if (fabsf(C.fx.to - tgx) > 0.5f) tween_to(&C.fx, tgx, 0.26f, EASE_CSS_EASE); if (fabsf(C.fy.to - tgy) > 0.5f) tween_to(&C.fy, tgy, 0.26f, EASE_CSS_EASE);
  if (fabsf(C.fw.to - tgw) > 0.5f) tween_to(&C.fw, tgw, 0.26f, EASE_CSS_EASE); if (fabsf(C.fh.to - tgh) > 0.5f) tween_to(&C.fh, tgh, 0.26f, EASE_CSS_EASE); }
static void focus_glow(void) { /* under the thing in focus: a breathing gold glow */
  if (topNav.active || tgw <= 0 || !C.focusSet) return; float x = C.fx.v, y = C.fy.v, w = C.fw.v, h = C.fh.v, pulse = 0.5f + 0.5f * sinf((float)app_now() * 2.4f);
  gfx_shadow(x - 6, y - 4, w + 12, h + 12, tgr + 6, 38, GOLD_A((int)(80 + 60 * pulse))); }
static void focus_draw(void) { /* over it: the ring of light gold */
  if (topNav.active || tgw <= 0 || !C.focusSet) return; float x = C.fx.v, y = C.fy.v, w = C.fw.v, h = C.fh.v, r = tgr;
  gfx_ring_out(x, y, w, h, r, 4, GOLDL_A(255)); gfx_ring_out(x - 4, y - 4, w + 8, h + 8, r + 4, 1.5f, GOLD_A(110)); }
/* a button: the first in gold (a gradient of champagne), the others black glass with a gold hairline */
static float btn_draw(float xr, float y, float h, const char *t, const char *icon, int primary, int lit) {
  float iz = icon ? 30 : 0, tw = text_width(t, 30, 700, 0), w = tw + h * 0.9f + (icon ? iz + 14 : 0), x = R ? xr - w : SB_W - xr;
  if (primary) { gfx_shadow(x, y + 10, w, h, h / 2, 26, GOLD_A(lit ? 120 : 60)); gfx_rrect_v(x, y, w, h, h / 2, GOLDL, GOLD);
    gfx_glare(x, y, w, h, h / 2, 0.5f + 0.5f * sinf((float)app_now() * 0.8f), WHITE_A(70)); }
  else { gfx_rrect(x, y, w, h, h / 2, lit ? RGBA(40, 32, 20, 235) : INK_A(170)); gfx_ring(x, y, w, h, h / 2, 1.5f, GOLD_A(lit ? 220 : 130)); }
  uint32_t col = primary ? RGB(26, 18, 6) : (lit ? GOLDL : WHITE_A(235)); float tx = x + w / 2;
  if (icon) { float ix = R ? x + w - h * 0.45f - iz : x + h * 0.45f; icon_draw(icon, ix, y + (h - iz) / 2, iz, col); tx = R ? x + (w - iz - 14) / 2 : x + iz + 14 + (w - iz - 14) / 2; }
  text_draw(t, tx, y + (h - text_line_height(30)) / 2, 30, 700, col, 0, 0, ALIGN_CENTER); return w; }
static int face(const char *img, float cx, float cy, float d, int lit) {
  GLuint t = img && img[0] ? img_get_shaped(img, (int)d, (int)d, d / 2, 2) : 0;
  if (lit) gfx_alpha_tex(gfx_radial_tex(), cx - d, cy - d, 2 * d, 2 * d, GOLD_A(90));
  gfx_circle(cx, cy, d / 2 + 4, GOLDD_A(200));
  if (t) gfx_image(t, cx - d / 2, cy - d / 2, d, d, 0, WHITE_A(255), 0, 0, 1, 1); else ph_circle(cx, cy, d / 2);
  gfx_ring(cx - d / 2 - 4, cy - d / 2 - 4, d + 8, d + 8, d / 2 + 4, 2.5f, lit ? GOLDL_A(255) : GOLD_A(200)); return t != 0; }

/* the premiere */
enum { B_PLAY, B_INFO, B_NEXT, B_ALL };
static int bt[4], nbt; static float btX[4], btW[4];
static void hero_buttons(void) { nbt = 0; const Item *it = pick(); if (it) { bt[nbt++] = B_PLAY; bt[nbt++] = B_INFO; if (C.picks.n > 1) bt[nbt++] = B_NEXT; } bt[nbt++] = B_ALL; if (C.btn >= nbt) C.btn = nbt - 1; }
static const char *btn_words(int b) { return b == B_PLAY ? T("Watch now") : b == B_INFO ? T("Details") : b == B_NEXT ? T("Another one") : C.held >= 0 ? T("All picks for this mood") : T("Every mood and every catalog"); }
static const char *btn_icon(int b) { return b == B_PLAY ? "play" : b == B_INFO ? "info" : b == B_NEXT ? "restart" : "cin_compass"; }
static int hero_lim(void) { return C.picks.n < 5 ? C.picks.n : 5; }
static void hero_draw(float a) {
  const Item *it = pick(); float xr = 1840, k = ease((float)(app_now() - C.changeAt) / 0.5f); gfx_opacity_push(a * k); gfx_offset_push(0, 14 * (1 - k));
  /* the badge: what this is */
  { gfx_opacity_push(1 - clamp01(C.sy.v / 50)); const char *b = C.held >= 0 ? T1("Picked for your mood: {m}", "m", T(cp_mood_words(C.held))) : T("Picked for you tonight"); float bw = text_width(b, 24, 700, 0) + 84, bx = R ? xr - bw : SB_W - xr;
    gfx_rrect(bx, 150, bw, 50, 25, INK_A(170)); gfx_ring(bx, 150, bw, 50, 25, 1.5f, GOLD_A(210)); icon_draw("star", R ? bx + bw - 44 : bx + 20, 161, 26, GOLDL);
    text_draw(b, R ? bx + (bw - 34) / 2 : bx + 34 + (bw - 34) / 2, 150 + (50 - text_line_height(24)) / 2, 24, 700, GOLDL, 0, 0, ALIGN_CENTER); gfx_opacity_pop(); }
  if (!it) { /* nothing to show yet: the cinema's own name, and why */
    text_draw(T("The private cinema"), XT(xr), 228, 88, 900, GOLDL, -0.5f, 1100, AL());
    text_draw(T("Your private screening room, chosen to your taste"), XT(xr), 352, 30, 500, WHITE_A(220), 0, 1000, AL());
    text_draw(T(C.waiting ? "Getting your picks ready…" : sb_signed_in() ? "Nothing for this mood yet" : "Sign in and watch a little, and your picks show here"), XT(xr), 404, 26, 500, GOLDL_A(230), 0, 1000, AL()); }
  else {
    const char *nm = pick_name(it); int px = text_width(nm, 88, 900, -0.5f) > 1120 ? 66 : 88;
    text_draw(nm, XT(xr), px == 88 ? 220 : 236, px, 900, GOLDL, -0.5f, 1160, AL());
    { char fl[256]; pick_facts(it, fl, sizeof fl); int src = 0, cold = 0; float vote = 0; taste_pick_facts(it->id, &src, &vote, &cold);
      float fx = xr; if (vote > 0) { char r[16]; snprintf(r, sizeof r, "%.1f", vote); float rw = text_width(r, 28, 800, 0);
        icon_draw("star", R ? fx - 30 : SB_W - fx, 333, 28, GOLDL); text_draw(r, XT(fx - 38), 331, 28, 800, WHITE_A(255), 0, 0, AL()); fx -= 38 + rw + 26;
        gfx_rect(R ? fx + 10 : SB_W - fx - 12, 336, 2, 24, GOLD_A(140)); fx -= 14; }
      text_draw(fl, XT(fx), 331, 27, 600, WHITE_A(215), 0, 900, AL());
      const TmdbLoc *L = tmdb_loc(it->type, it->id, 1); const char *ds = ar_words(tmdb_words(L, it->description));
      if (ds && *ds) text_draw_wrapped(ds, XT(xr), 384, 900, 2, 28, 500, WHITE_A(225), 0, AL(), 42);
      text_draw(T(cp_reason_key(src, cold)), XT(xr), 478, 24, 600, GOLD, 0, 1000, AL()); } }
  gfx_offset_pop(); gfx_opacity_pop();
  /* the buttons, then the dots that say which pick shows */
  hero_buttons(); gfx_opacity_push(a); float bx = xr, by = 528;
  for (int i = 0; i < nbt; i++) { int lit = C.zone == Z_HERO && C.btn == i && !topNav.active; float w = btn_draw(bx, by, 78, btn_words(bt[i]), btn_icon(bt[i]), i == 0 && bt[i] == B_PLAY, lit);
    btX[i] = bx; btW[i] = w; bx -= w + 18; }
  if (C.zone == Z_HERO) focus_at(R ? btX[C.btn] - btW[C.btn] : SB_W - btX[C.btn], by, btW[C.btn], 78, 39);
  { int n = hero_lim(); float cur = 1840; if (n > 1) for (int i = 0; i < n; i++) { int on = i == C.pIdx; float w = on ? 46 : 14; gfx_rrect(X(cur - w, w), 646, w, 12, 6, on ? GOLDL : WHITE_A(90)); cur -= w + 12; } }
  gfx_opacity_pop(); }

/* the rows: their first item kept in view as the focus walks (V shown at a time, whole: one going out of the row, or
   coming in, fades at its end rather than showing cut) */
static void row_follow(Tween *off, int idx, int n, int V) { float want = idx - (V - 2); if (want > n - V) want = n - V; if (want < 0) want = 0; if (fabsf(off->to - want) > 0.01f) tween_to(off, want, 0.32f, EASE_CSS_EASE); }
static float row_vis(float p, int V) { return clamp01(1 + p) * clamp01(V - p); }
#define ROW_XR 1392.0f /* (the items start after the panel's title, at the reading start) */
#define PANEL_X 48.0f
#define PANEL_W 1824.0f
#define ROWS_Y 690.0f
#define V_STARS 7
#define V_MOODS 6
#define V_MORE 5
static float zone_h(int z) { return z == Z_STARS ? 240 : z == Z_MOODS ? 212 : 410; }
/* the room's order of the rows under the premiere: the door's own row first */
static const int ROOM_ORD[3][3] = { { Z_MOODS, Z_STARS, Z_MORE }, { Z_STARS, Z_MOODS, Z_MORE }, { Z_MORE, Z_MOODS, Z_STARS } };
static int room_now(void) { return C.room >= 0 && C.room < 3 ? C.room : RM_MOODS; }
static int zone_at(int z) { for (int k = 0; k < 3; k++) if (ROOM_ORD[room_now()][k] == z) return k; return 0; }
static float zone_y(int z) { float y = ROWS_Y; for (int k = 0; k < 3; k++) { int q = ROOM_ORD[room_now()][k]; if (q == z) return y; y += zone_h(q) + 20; } return y; }
static int facesVis, facesShown; /* (the stars' faces in view, and those whose picture is in: told in the log as they change) */
static void star_label(const char *nm, float cx, float y, int lit) { /* a star's name whole: on two lines where it needs them, smaller where even they are short */
  float maxw = 164; int px = 21; while (px > 15 && text_width(nm, px, 700, 0) > maxw * 1.9f) px--;
  if (text_width(nm, px, 700, 0) <= maxw) text_draw(nm, cx, y, px, lit ? 800 : 600, lit ? GOLDL : WHITE_A(220), 0, 0, ALIGN_CENTER);
  else text_draw_wrapped(nm, cx, y, maxw, 3, px, lit ? 800 : 600, lit ? GOLDL : WHITE_A(220), 0, ALIGN_CENTER, px + 5); }
static void stars_draw(float a, float y) {
  float h = zone_h(Z_STARS); gfx_opacity_push(a); panel(X(PANEL_X, PANEL_W), y, PANEL_W, h, C.zone == Z_STARS);
  panel_title(y + 44, "star", T("Star journey"), T("Discover your favourite stars' works"));
  int n = nstars(); float d = 122, step = 172, cy = y + 86; facesVis = facesShown = 0;
  gfx_clip_push(X(112, 1300), y, 1300, h);
  if (!S.done) for (int i = 0; i < V_STARS; i++) ph_circle(XC(ROW_XR - d / 2 - i * step), cy, d / 2);
  else if (!n) text_draw(T("Your stars show here as you watch more"), XT(ROW_XR), cy - 16, 26, 500, WHITE_A(170), 0, 1200, AL());
  for (int i = 0; i < n; i++) { float p = i - C.starOff.v; if (p < -1 || p > V_STARS) continue; float va = row_vis(p, V_STARS); if (va <= 0.01f) continue;
    float cx = XC(ROW_XR - d / 2 - p * step); int lit = C.zone == Z_STARS && C.star == i && !topNav.active; gfx_opacity_push(va);
    int inView = p > -0.5f && p < V_STARS - 0.5f && S.st.s[i].img[0]; facesVis += inView; /* (a star TMDB has no picture of: not counted) */ if (face(S.st.s[i].img, cx, cy, lit ? d * 1.06f : d, lit) && inView) facesShown++; star_label(star_name(i), cx, cy + d / 2 + 14, lit); gfx_opacity_pop();
    if (C.zone == Z_STARS && C.star == i) { float dd = d * 1.06f + 8; focus_at(cx - dd / 2, cy - dd / 2, dd, dd, dd / 2); } }
  gfx_clip_pop();
  if (n > V_STARS && C.starOff.v < n - V_STARS - 0.05f) chevron(XC(80), cy, 1);
  gfx_opacity_pop(); }
static void moods_draw(float a, float y) {
  float h = zone_h(Z_MOODS), tw = 196, th = 150, step = 214; gfx_opacity_push(a); panel(X(PANEL_X, PANEL_W), y, PANEL_W, h, C.zone == Z_MOODS);
  panel_title(y + 44, "cin_clap", T("Choose your mood"), T("Films and series to fit how you feel now"));
  gfx_clip_push(X(112, 1300), y, 1300, h);
  for (int i = 0; i < CP_NMOODS; i++) { float p = i - C.moodOff.v; if (p < -1 || p > V_MOODS) continue; float va = row_vis(p, V_MOODS); if (va <= 0.01f) continue;
    float x = X(ROW_XR - tw - p * step, tw), ty = y + 31; int lit = C.zone == Z_MOODS && C.mood == i && !topNav.active, held = C.held == i; gfx_opacity_push(va);
    if (lit) { ty -= 6; gfx_alpha_tex(gfx_radial_tex(), x - 80, ty - 60, tw + 160, th + 120, GOLD_A(110)); }
    GLuint t = C.tileArt[i][0] ? img_get_shaped(C.tileArt[i], (int)tw, (int)th, 18, 1) : 0;
    if (t) gfx_image(t, x, ty, tw, th, 0, WHITE_A(lit ? 255 : 205), 0, 0, 1, 1); else gfx_rrect_v(x, ty, tw, th, 18, RGB(48, 38, 22), RGB(16, 12, 8));
    gfx_rrect_v(x, ty + th * 0.35f, tw, th * 0.65f, 18, INK_A(0), INK_A(235));
    if (!t) icon_draw(taste_moment_icon(cp_mood_engine(i)), x + tw / 2 - 26, ty + 26, 52, GOLD_A(220));
    text_draw(T(cp_mood_words(i)), x + tw / 2, ty + th - 48, 27, 800, lit || held ? GOLDL : WHITE_A(245), 0, tw - 16, ALIGN_CENTER);
    gfx_ring(x, ty, tw, th, 18, held ? 3 : 1.2f, held ? GOLD_A(255) : GOLD_A(lit ? 200 : 80)); gfx_opacity_pop();
    if (C.zone == Z_MOODS && C.mood == i) focus_at(x, ty, tw, th, 18); }
  gfx_clip_pop();
  if (CP_NMOODS > V_MOODS && C.moodOff.v < CP_NMOODS - V_MOODS - 0.05f) chevron(XC(80), y + 106, 1);
  gfx_opacity_pop(); }
static int more_n(void) { return C.picks.n + 1; } /* (the picks, then Discover's door) */
static void more_draw(float a, float y) {
  float h = zone_h(Z_MORE), pw = 204, ph = 306, step = 224; gfx_opacity_push(a); panel(X(PANEL_X, PANEL_W), y, PANEL_W, h, C.zone == Z_MORE);
  panel_title(y + 44, "cin_grid", T("Discover more"), C.held >= 0 ? T1("Picks for your mood: {m}", "m", T(cp_mood_words(C.held))) : T("Picked for you"));
  int n = more_n(); gfx_clip_push(X(112, 1300), y, 1300, h);
  for (int i = 0; i < n; i++) { float p = i - C.moreOff.v; if (p < -1 || p > V_MORE) continue; float va = row_vis(p, V_MORE); if (va <= 0.01f) continue;
    float x = X(ROW_XR - pw - p * step, pw), py = y + 52; int lit = C.zone == Z_MORE && C.more == i && !topNav.active; gfx_opacity_push(va);
    if (lit) { py -= 8; gfx_alpha_tex(gfx_radial_tex(), x - 90, py - 70, pw + 180, ph + 140, GOLD_A(100)); }
    if (i < C.picks.n) { const Item *it = &C.picks.items[i]; GLuint t = it->poster[0] ? img_get_shaped(it->poster, (int)pw, (int)ph, 16, 1) : 0;
      gfx_shadow(x, py + 12, pw, ph, 16, 26, BLACK_A(180));
      if (t) gfx_image(t, x, py, pw, ph, 0, WHITE_A(255), 0, 0, 1, 1); else { ph_box(x, py, pw, ph, 16); text_draw_wrapped(pick_name(it), x + pw / 2, py + ph / 2 - 30, pw - 20, 3, 24, 700, WHITE_A(220), 0, ALIGN_CENTER, 30); }
      gfx_ring(x, py, pw, ph, 16, 1.2f, GOLD_A(lit ? 220 : 70));
      if (i == C.pIdx) { gfx_rrect(x + pw / 2 - 30, py + ph + 12, 60, 6, 3, GOLDL_A(230)); } } /* (the one on the premiere) */
    else { /* Discover's door: every mood and every catalog, as they are */
      gfx_rrect_v(x, py, pw, ph, 16, RGB(40, 31, 18), RGB(12, 9, 6)); gfx_ring(x, py, pw, ph, 16, 1.8f, GOLD_A(lit ? 255 : 170));
      icon_draw("cin_compass", x + pw / 2 - 40, py + 70, 80, GOLDL); text_draw(T("Discover"), x + pw / 2, py + 176, 32, 900, GOLDL, 0, pw - 16, ALIGN_CENTER);
      text_draw_wrapped(T("Every mood and every catalog"), x + pw / 2, py + 222, pw - 28, 2, 21, 500, WHITE_A(200), 0, ALIGN_CENTER, 30); }
    gfx_opacity_pop();
    if (C.zone == Z_MORE && C.more == i) focus_at(x, py, pw, ph, 16); }
  gfx_clip_pop();
  if (n > V_MORE && C.moreOff.v < n - V_MORE - 0.05f) chevron(XC(80), y + 52 + ph / 2, 1);
  gfx_opacity_pop(); }

/* ---- the lobby: the room of the red armchair (its picture: assets/cinema/lobby.webp), the cinema's name under a gold
   crown and its three doors: Choose your mood, Star journey, Discover; OK opens the room of that door ---- */
static const char *lobby_art(void) { static char u[700]; if (!u[0]) { extern const char *plat_asset_dir(void); snprintf(u, sizeof u, "file://%s/cinema/lobby.webp", plat_asset_dir()); } return u; }
static const char *const DOOR_ICON[3] = { "cin_clap", "star", "cin_compass" };
static const char *door_title(int i) { return i == 0 ? T("Choose your mood") : i == 1 ? T("Star journey") : T("Discover"); }
static const char *door_sub(int i) { return i == 0 ? T("Films to fit how you feel now") : i == 1 ? T("Your favourite stars' works") : T("Picks chosen for you"); }
#define DOOR_W 500.0f
#define DOOR_H 300.0f
#define DOOR_Y 640.0f
#define DOOR_GAP 40.0f
static float door_x(int i) { float x0 = (SB_W - 3 * DOOR_W - 2 * DOOR_GAP) / 2; return R ? x0 + (2 - i) * (DOOR_W + DOOR_GAP) : x0 + i * (DOOR_W + DOOR_GAP); }
static void lobby_draw(float e) {
  gfx_rect(0, 0, SB_W, SB_H, INK);
  { GLuint t = img_get_shaped(lobby_art(), 1920, 1080, 0, 1); if (t) gfx_image(t, 0, 0, SB_W, SB_H, 0, WHITE_A((int)(255 * ease(e / 0.8f))), 0, 0, 1, 1); }
  gfx_rrect_v(0, SB_H - 520, SB_W, 520, 0, INK_A(0), INK_A(235)); /* (the doors read over the floor's dark) */
  float cx = 1400, k = ease(e / 0.6f); gfx_opacity_push(k); gfx_offset_push(0, 18 * (1 - k));
  gfx_alpha_tex(gfx_radial_tex(), cx - 640, 60, 1280, 560, GOLD_A(40));
  icon_draw("cin_crown", cx - 34, 168, 68, GOLDL);
  gfx_rrect_h(cx - 330, 202, 270, 2, 1, GOLD_A(0), GOLD_A(200)); gfx_rrect_h(cx + 60, 202, 270, 2, 1, GOLD_A(200), GOLD_A(0));
  { int px = 100; while (px > 60 && text_width(T("The private cinema"), px, 900, -0.5f) > 860) px -= 4; /* (a longer name, in another language: smaller, never past the screen) */
    float ty = 254 + (100 - px) * 0.6f; text_draw(T("The private cinema"), cx + 2, ty + 4, px, 900, BLACK_A(160), -0.5f, 0, ALIGN_CENTER);
    text_draw(T("The private cinema"), cx, ty, px, 900, GOLDL, -0.5f, 0, ALIGN_CENTER); }
  text_draw(T("Your own world of cinema, to your taste"), cx, 392, 36, 500, WHITE_A(225), 0, 0, ALIGN_CENTER);
  gfx_offset_pop(); gfx_opacity_pop();
  for (int i = 0; i < 3; i++) { float kd = ease((e - 0.15f - 0.08f * i) / 0.5f); int lit = C.card == i && !topNav.active; float x = door_x(i), y = DOOR_Y + 40 * (1 - kd) - (lit ? 10 : 0);
    gfx_opacity_push(kd);
    if (lit) gfx_alpha_tex(gfx_radial_tex(), x - 160, y - 120, DOOR_W + 320, DOOR_H + 240, GOLD_A(90));
    gfx_shadow(x, y + 18, DOOR_W, DOOR_H, 26, 40, BLACK_A(190));
    gfx_rrect_v(x, y, DOOR_W, DOOR_H, 26, lit ? RGBA(46, 36, 20, 240) : RGBA(26, 21, 14, 232), RGBA(10, 8, 6, 246));
    gfx_rrect_v(x, y, DOOR_W, DOOR_H * 0.5f, 26, GOLDL_A(lit ? 30 : 14), GOLDL_A(0));
    gfx_ring(x, y, DOOR_W, DOOR_H, 26, lit ? 3 : 1.5f, lit ? GOLDL_A(255) : GOLD_A(120));
    icon_draw(DOOR_ICON[i], x + DOOR_W / 2 - 46, y + 44, 92, lit ? GOLDL : GOLD);
    text_draw(door_title(i), x + DOOR_W / 2, y + 160, 44, 900, lit ? GOLDL : WHITE_A(245), 0, DOOR_W - 40, ALIGN_CENTER);
    text_draw(door_sub(i), x + DOOR_W / 2, y + 226, 26, 500, WHITE_A(lit ? 230 : 180), 0, DOOR_W - 40, ALIGN_CENTER);
    gfx_opacity_pop();
    if (C.card == i) focus_at(x, y, DOOR_W, DOOR_H, 26); }
  { float cy = DOOR_Y + DOOR_H / 2, a1 = C.card > 0 ? 1 : 0.35f, a2 = C.card < 2 ? 1 : 0.35f; /* (the arrows at the doors' ends: lit where there is a door that way) */
    gfx_opacity_push(a2 * ease(e / 0.6f)); chevron(XC(96), cy, 1); gfx_opacity_pop(); gfx_opacity_push(a1 * ease(e / 0.6f)); chevron(XC(SB_W - 96), cy, 0); gfx_opacity_pop(); } }

/* the screen behind it all: the pick's backdrop (the app's backdrop layer), darkened into royal black from the reading
   start and from below, a warm gold light over the title's corner and a slow beam of light passing over it */
static void art_draw(const char *u, float sy, float a) {
  if (!u[0] || a <= 0.001f) return; GLuint t = img_get_shaped(u, 1280, 720, 0, 1); if (!t) return;
  gfx_image(t, 0, -sy * 0.5f, SB_W, SB_H, 0, RGBA(255, 255, 255, (int)(255 * a)), 0, 0, 1, 1); }
static void stage_draw(float sy) {
  gfx_rect(0, 0, SB_W, SB_H, INK); /* (the premiere's own picture, sharp, crossfading from the one before; a little slower than the page as it scrolls) */
  { float k = ease((float)(app_now() - C.artAt) / 0.9f); if (k < 1) art_draw(C.artPrev, sy, 1); art_draw(C.art, sy, k); }
  gfx_rrect_h(0, 0, SB_W, SB_H, 0, INK_A(R ? 60 : 245), INK_A(R ? 245 : 60));
  gfx_rrect_h(0, 0, SB_W, SB_H, 0, INK_A(R ? 0 : 120), INK_A(R ? 120 : 0));
  float fy = 430 - sy; gfx_rrect_v(0, fy, SB_W, 330, 0, INK_A(0), INK_A(255)); if (fy + 330 < SB_H) gfx_rect(0, fy + 330, SB_W, SB_H - fy - 330, INK);
  gfx_alpha_tex(gfx_radial_tex(), XC(1500) - 700, -380 - sy, 1400, 900, GOLD_A(46));
  { float t = (float)fmod(app_now(), 14.0) / 14.0f; float bx = (R ? SB_W * 1.2f - t * SB_W * 1.6f : -SB_W * 0.2f + t * SB_W * 1.6f); gfx_glare(bx - 260, -sy, 520, 640, 0, 0.5f, GOLDL_A(18)); }
  gfx_rrect_v(0, SB_H - 120, SB_W, 120, 0, INK_A(0), INK_A(200)); }

/* ---- the remote: Right is the next one in reading order (core/app.c mirrors the arrows in Arabic) ---- */
static void zone_to(int z) { if (z == C.zone || z < 0) return; C.zone = z; sound_focus(); fprintf(stderr, "[cinema] now: %s\n", ZN[z]); }
static void open_disc(int onMood) {
  if (!onMood) { C.keepMood = 0; mood_restore(); } else C.keepMood = 1;
  board_disc_set_type(C.type); fprintf(stderr, "[cinema] Discover opened (%s)\n", onMood ? "on the mood" : "as it is"); app_go(SCR_DISC, NULL, 0); }
static void open_title(const Item *it) { DetailParams p; memset(&p, 0, sizeof p); p.it = *it; taste_row_opened(it->id); fprintf(stderr, "[cinema] title page: %s\n", it->id); app_go(SCR_DETAIL, &p, 0); }
static void show_pick(int i) { if (i == C.pIdx || i < 0 || i >= C.picks.n) return; C.pIdx = i; C.changeAt = app_now(); C.rotAt = app_now(); }
static void lobby_to(void) { C.room = -1; C.focusSet = 0; tgw = 0; C.roomAt = app_now(); tween_set(&C.sy, 0); fprintf(stderr, "[cinema] now: lobby\n"); }
static void room_to(int r) { /* a door: its room, the focus on its own row (the premiere above it shows that row's picks) */
  C.room = r; C.focusSet = 0; tgw = 0; C.roomAt = app_now(); C.enterAt = app_now(); int z = ROOM_ORD[r][0]; C.zone = -1; tween_set(&C.sy, 0);
  fprintf(stderr, "[cinema] room: %s\n", RMN[r]); zone_to(z); if (z == Z_MOODS) C.moodAt = app_now(); }
static int row_step(int dir) { /* Down / Up along the room's rows (Star journey with no stars passed by) */
  int k = C.zone == Z_HERO ? -1 : zone_at(C.zone);
  for (k += dir; k >= 0 && k < 3; k += dir) { int z = ROOM_ORD[room_now()][k]; if (z == Z_STARS && S.done && !nstars()) continue; zone_to(z); if (z == Z_MOODS) C.moodAt = app_now(); if (z == Z_MORE) C.more = 0; return 1; }
  if (dir < 0) { zone_to(Z_HERO); return 1; } return 0; }
static int key(int k) {
  if (k == K_BACK) { if (C.room >= 0) { lobby_to(); return 1; } return 0; } /* (Back: from a room its lobby, from the lobby the page it was opened from) */
  if (C.room < 0) { /* the lobby's doors */
    if (C.barWas && k == K_DOWN) { C.barWas = 0; fprintf(stderr, "[cinema] from the bar: the lobby\n"); return 1; }
    C.barWas = 0;
    if (k == K_RIGHT) { if (C.card < 2) { C.card++; sound_focus(); } return 1; }
    if (k == K_LEFT) { if (C.card > 0) { C.card--; sound_focus(); } return 1; }
    if (k == K_UP) { topnav_focus(); return 1; }
    if (k == K_OK) { sound_play(SND_TAB); room_to(C.card); return 1; }
    return 1; }
  if (C.barWas && k == K_DOWN) { C.barWas = 0; zone_to(Z_HERO); C.btn = 0; fprintf(stderr, "[cinema] from the bar: the premiere\n"); return 1; } /* (Down from the top bar: the premiere's first button) */
  C.barWas = 0; int n;
  switch (C.zone) {
  case Z_HERO:
    hero_buttons();
    if (k == K_RIGHT) { if (C.btn + 1 < nbt) { C.btn++; sound_focus(); } return 1; }
    if (k == K_LEFT) { if (C.btn > 0) { C.btn--; sound_focus(); } return 1; }
    if (k == K_UP) { topnav_focus(); return 1; }
    if (k == K_DOWN) { row_step(1); return 1; }
    if (k == K_OK) { const Item *it = pick(); int b = bt[C.btn]; sound_play(SND_TAB);
      if (b == B_PLAY && it) act_play(it); else if (b == B_INFO && it) open_title(it);
      else if (b == B_NEXT && it) { show_pick((C.pIdx + 1) % C.picks.n); fprintf(stderr, "[cinema] another one: %d of %d\n", C.pIdx + 1, C.picks.n); }
      else open_disc(C.held >= 0); return 1; }
    return 1;
  case Z_STARS:
    n = nstars();
    if (k == K_RIGHT) { if (C.star + 1 < n) { C.star++; sound_focus(); } return 1; }
    if (k == K_LEFT) { if (C.star > 0) { C.star--; sound_focus(); } return 1; }
    if (k == K_UP) { row_step(-1); return 1; }
    if (k == K_DOWN) { row_step(1); return 1; }
    if (k == K_OK) { sound_play(SND_TAB); if (C.star < n) credits_person_imdb(S.st.s[C.star].tid, on_star_imdb, (void *)(uintptr_t)++askGen); else toast(T("Your stars show here as you watch more"), 2600, NULL); return 1; }
    return 1;
  case Z_MOODS:
    if (k == K_RIGHT) { if (C.mood + 1 < CP_NMOODS) { C.mood++; sound_focus(); C.moodAt = app_now(); } return 1; }
    if (k == K_LEFT) { if (C.mood > 0) { C.mood--; sound_focus(); C.moodAt = app_now(); } return 1; }
    if (k == K_UP) { row_step(-1); return 1; }
    if (k == K_DOWN) { row_step(1); return 1; }
    if (k == K_OK) { sound_play(SND_TAB); picks_load(C.mood); C.more = 0; tween_set(&C.moreOff, 0); C.btn = 0; return 1; }
    return 1;
  default:
    n = more_n();
    if (k == K_RIGHT) { if (C.more + 1 < n) { C.more++; sound_focus(); } return 1; }
    if (k == K_LEFT) { if (C.more > 0) { C.more--; sound_focus(); } return 1; }
    if (k == K_UP) { row_step(-1); return 1; }
    if (k == K_DOWN) { row_step(1); return 1; }
    if (k == K_OK) { sound_play(SND_TAB); if (C.more < C.picks.n) open_title(&C.picks.items[C.more]); else open_disc(0); return 1; }
    return 1; }
}

/* ---- the screen ---- */
static void set_bg(void) {
  char u[512] = ""; const Item *it = pick();
  if (it && it->background[0]) snprintf(u, sizeof u, "%s", it->background); else if (it && it->poster[0]) snprintf(u, sizeof u, "%s", it->poster); else cinema_art(u, sizeof u);
  if (u[0] && strcmp(u, C.bgFor)) { snprintf(C.bgFor, sizeof C.bgFor, "%s", u); bg_set(u, 200, NULL);
    snprintf(C.artPrev, sizeof C.artPrev, "%s", C.art); snprintf(C.art, sizeof C.art, "%s", u); C.artAt = app_now(); } }
static void fresh(const char *type, int toMood) {
  snprintf(C.type, sizeof C.type, "%s", type && type[0] ? type : "movie"); itemlist_clear(&C.picks);
  C.zone = toMood ? Z_MOODS : Z_HERO; C.btn = 0; C.star = 0; C.mood = 0; C.more = 0; C.pIdx = 0; C.held = -1; C.room = toMood ? RM_MOODS : -1; C.card = 0; C.moodAt = app_now(); C.roomAt = app_now();
  C.savedMood = cur_mood(); C.keepMood = 0; C.bgFor[0] = 0; C.art[0] = 0; C.artPrev[0] = 0; C.focusSet = 0; tgw = 0;
  tween_set(&C.sy, 0); tween_set(&C.starOff, 0); tween_set(&C.moodOff, 0); tween_set(&C.moreOff, 0);
  memset(C.tileArt, 0, sizeof C.tileArt); memset(C.tileDone, 0, sizeof C.tileDone); C.tileNext = 0; C.tasteWas = taste_ready();
  C.enterAt = app_now(); picks_load(-1);
  fprintf(stderr, "[cinema] opened (%s, %s)\n[cinema] now: %s\n", C.type, toMood ? "moods" : "page", C.room < 0 ? "lobby" : ZN[C.zone]); }
static void enter(const void *pp) {
  if (pp) { const CinemaParams *cp = pp; fresh(cp->type, cp->mood); }
  else if (!C.entered && app_came_back() && C.type[0]) { /* back from a title page, a star's works or Discover: the same pick, the same place */
    int keep = C.pIdx; taste_pick_moment(held_engine()); taste_row(&C.picks, 24); C.pIdx = keep < C.picks.n ? keep : 0; C.focusSet = 0; C.changeAt = app_now() - 1;
    fprintf(stderr, "[cinema] back (%s)\n[cinema] now: %s\n", C.type, C.room < 0 ? "lobby" : ZN[C.zone]); }
  else { const char *t = board_home_type(); fresh(!strcmp(t, "series") ? "series" : "movie", 0); } /* (its tab: the page fresh, the Movies or Series page's kind first) */
  C.keepMood = 0; C.entered = 1; stars_start(); }
static void leave(void) { mood_restore(); C.entered = 0; }
static void tick(float dt) {
  C.barWas = topNav.active; stars_tick(); tile_art_tick();
  { static int lv = -1, ls = -1; if (C.room >= 0 && S.done && (facesVis != lv || facesShown != ls)) { lv = facesVis; ls = facesShown; fprintf(stderr, "[cinema] star faces: %d of %d shown\n", ls, lv); } }
  if (C.waiting && taste_ready()) picks_load(C.held);
  /* the premiere turns by itself while the focus is elsewhere, among its first five */
  { int lim = hero_lim(); if (lim > 1 && C.pIdx < lim && (C.zone != Z_HERO || topNav.active) && app_now() - C.rotAt > 12) { show_pick((C.pIdx + 1) % lim); } }
  { float want = 0; if (C.room >= 0 && C.zone != Z_HERO) { want = zone_y(C.zone) + zone_h(C.zone) + 30 - SB_H; if (want < 0) want = 0; } /* (the row in focus whole on the screen) */
    if (fabsf(C.sy.to - want) > 0.5f) tween_to(&C.sy, want, 0.45f, EASE_CSS_EASE); }
  /* Choose your mood: the mood the focus rests on is the premiere's (its film shown above the row), OK too */
  if (C.room >= 0 && C.zone == Z_MOODS && !topNav.active && C.held != C.mood && app_now() - C.moodAt > 0.7) { picks_load(C.mood); C.more = 0; tween_set(&C.moreOff, 0); C.btn = 0; }
  row_follow(&C.starOff, C.star, nstars(), V_STARS); row_follow(&C.moodOff, C.mood, CP_NMOODS, V_MOODS); row_follow(&C.moreOff, C.more, more_n(), V_MORE);
  tween_tick(&C.sy, dt); tween_tick(&C.starOff, dt); tween_tick(&C.moodOff, dt); tween_tick(&C.moreOff, dt);
  tween_tick(&C.fx, dt); tween_tick(&C.fy, dt); tween_tick(&C.fw, dt); tween_tick(&C.fh, dt);
  set_bg();
  { const Item *it = pick(); if (it && strcmp(it->id, C.lastPick)) { snprintf(C.lastPick, sizeof C.lastPick, "%s", it->id); fprintf(stderr, "[cinema] premiere: %s (%d of %d)\n", it->id, C.pIdx + 1, C.picks.n); } }
}
static void draw(void) {
  R = app_rtl(); float sy = C.sy.v, e = (float)(app_now() - C.enterAt);
  if (C.room < 0) { lobby_draw((float)(app_now() - C.roomAt)); focus_move(app_dt()); focus_draw(); return; }
  stage_draw(sy);
  gfx_offset_push(0, -sy); focus_glow();
  hero_draw(ease(e / 0.5f) * (1 - clamp01((sy - 120) / 160))); /* (a far row risen: the premiere's words fade away under the bar) */
  for (int k = 0; k < 3; k++) { int z = ROOM_ORD[room_now()][k]; float kk = ease((e - 0.12f - 0.1f * k) / 0.5f), y = zone_y(z);
    gfx_offset_push(0, 40 * (1 - kk)); if (z == Z_STARS) stars_draw(kk, y); else if (z == Z_MOODS) moods_draw(kk, y); else more_draw(kk, y); gfx_offset_pop(); }
  focus_move(app_dt()); focus_draw();
  gfx_offset_pop();
}
static const Item *focused(void) { return NULL; } /* (the buttons are buttons: OK is theirs, never the default open of a card) */
static int origin(float *x, float *y) { if (!C.focusSet) return 0; *x = C.fx.v + C.fw.v / 2; *y = C.fy.v + C.fh.v / 2 - C.sy.v; return 1; }
Screen cinemaScreen = { enter, leave, key, tick, draw, focused, NULL, NULL, origin };

void cinema_open(const char *type) { CinemaParams p; memset(&p, 0, sizeof p); snprintf(p.type, sizeof p.type, "%s", type ? type : "movie"); app_go(SCR_CINEMA, &p, 0); }
void cinema_dev_open(const char *spec) { CinemaParams p; memset(&p, 0, sizeof p); snprintf(p.type, sizeof p.type, "movie"); p.mood = spec && !strcmp(spec, "mood"); app_go(SCR_CINEMA, &p, 0); }
