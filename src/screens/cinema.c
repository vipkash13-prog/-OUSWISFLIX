/* OUSWISFLIX: Private Cinema (OUSWIS PRIVATE CINEMA), a section of its own opened from the Genres menu of the Movies
   and Series pages (screens/genremenu.c). Phase 1: its lobby and its watch mood.
   - The lobby: two glass doors (Star journey, Watch mood), the stars of this profile's taste (the cast of what it
     watched, core/cinepick.c), and Discover's door (the same page as ever, every mood and catalog in it).
   - Watch mood: Taste's own moods (core/taste.c, no second engine) in the cinema's words; the one in focus shows the
     best pick Taste has for it, why it was picked, and Another one (the next pick of that mood), the title page, and
     All picks for this mood (Discover on that mood).
   Home, its backdrop and its rows are never touched from here; the mood lit in Discover is the profile's again when
   the cinema is left (unless All picks took it there). The page is laid out for the reading start: the design's
   right in Arabic, mirrored in a left-to-right language. */
#include "screens/cinema.h"
#include "core/app.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "core/json.h"
#include "core/store.h"
#include "core/taste.h"
#include "core/mtrans.h"
#include "core/stremio.h"
#include "core/credits.h"
#include "core/cinepick.h"
#include "core/cinefill.h"
#include "core/tmdb.h"
#include "core/rating.h"
#include "core/profiles.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/sound.h"
#include "ui/widgets.h"
#include "screens/player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define GOLD RGB(214, 178, 110)
#define GOLDL RGB(240, 212, 156)
#define GOLDL_A(a) RGBA(240, 212, 156, (a))
#define GOLD_A(a) RGBA(214, 178, 110, (a))
#define GOLDD RGB(150, 112, 52)
#define INK_A(a) RGBA(7, 6, 5, (a))
#define GOLD_HI RGB(228, 190, 118)
#define GOLD_LO RGB(178, 134, 60)
#define INK_TXT RGB(12, 8, 2)
#define CREAM_HI RGB(252, 244, 226)
#define CREAM_LO RGB(236, 218, 178) /* (OUSWISFLIX: the Play button light, its words near-black: they read on any picture) */
extern void board_disc_set_type(const char *t);

enum { M_LOBBY = 0, M_MOOD, M_HARVEST, M_GUESS, M_AFTER }; /* (OUSWISFLIX, Majid 379: the inner pages, screens/cinema_pages.inc) */
static void harvest_open(void); static void guess_open(void); static void after_open(void);
static int sub_current(void); static const char *title_ar(const char *nm);
static struct {
  char type[16]; int mode, zone, idx, savedMood, keepMood, entered;
  /* the mood page: the mood in focus (its place), the one whose picks are held, the picks, the one shown */
  int tile, held, btn, pIdx; ItemList picks; double moodAt; int waiting;
  Tween ringA; float fx, fy, fw, fh, fr; int focusRound; Timer1 pop;
  char bgFor[512];
  double modeAt; int modeWas; char tileArt[CP_NMOODS][512]; int tileNext; /* (OUSWISFLIX: the royal look: when the page last changed, each mood's picture) */
  int fillFor; /* (OUSWISFLIX, Majid 378: the mood whose TMDB fill is awaited, 0 none) */
  int sub, subIdx; /* (Majid 382: the focus on the cinema's sub-navigation, and which of its sections) */
} C;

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
  int today = cine_today(); S.day = today; S.st = S.base; if (S.base.n >= 0) { fprintf(stderr, "[cinema] stars as watched: %d\n", S.st.n); return; } /* (Majid 384: the stars of what was watched, changed as soon as a title is; no day's turn) */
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

/* a star's works: its IMDb id from TMDB, then the person's page of works (screens/similar.c), as a face on a title page */
static unsigned askGen;
static void on_star_imdb(const char *imdb, void *ud) {
  if ((unsigned)(uintptr_t)ud != askGen || SCR != SCR_CINEMA) return; int i = C.idx; if (C.zone != 1 || i >= nstars()) return;
  if (!imdb || !*imdb) { toast(T("No films found for this person"), 2600, NULL); return; }
  DetailParams p; memset(&p, 0, sizeof p); snprintf(p.it.type, sizeof p.it.type, "person"); snprintf(p.it.id, sizeof p.it.id, "%s", imdb);
  snprintf(p.it.name, sizeof p.it.name, "%s", S.st.s[i].name); if (S.st.s[i].img[0]) snprintf(p.it.poster, sizeof p.it.poster, "%s", S.st.s[i].img);
  fprintf(stderr, "[cinema] star opened: %s\n", imdb); app_go(SCR_SIM, &p, 0); }

/* ---- the picks of a mood: Taste's row for it (the same as Discover's For you on that pill) ---- */
static int cur_mood(void) { TasteMoment M; taste_moment(&M); return M.chosen > TMD_FORYOU && M.chosen < TMD_MORE ? M.chosen : TMD_FORYOU; }
static void picks_load(int place) {
  itemlist_clear(&C.picks); C.pIdx = 0; C.held = place; C.fillFor = 0; int m = cp_mood_engine(place); if (m < 0) return;
  taste_row_peek(m, &C.picks, 24); int own = C.picks.n; if (own < 10) taste_row_fill(m, &C.picks, 24); /* (OUSWISFLIX, Majid 376: under ten of its own, the same kind after them: «غيره» never silent) */
  if (C.picks.n < 10) { if (cinefill_ready(m)) cinefill_add(m, &C.picks, 24); else { cinefill_ask(m); if (!cinefill_ready(m)) C.fillFor = m; else cinefill_add(m, &C.picks, 24); } } /* (Majid 378: still under ten, TMDB's best rated of the same kind after them; the engine never asked) */ /* (read only: opening the cinema or looking through its moods takes no mood and changes neither Discover's order nor For you; only OK counts one) */ C.waiting = !taste_ready() && sb_signed_in(); /* (signed out: Taste builds nothing, so no wait shown that never ends) */
  int ns = 0; /* films and series in turn, the page's own kind first: the mood's own picks only (core/cinepick.c) */
  if (C.picks.n > 1) { int ser[24], ord[24], n = C.picks.n < 24 ? C.picks.n : 24; for (int i = 0; i < n; i++) ns += ser[i] = !strcmp(C.picks.items[i].type, "series");
    int k = cp_turns(ser, n, !strcmp(C.type, "series"), ord); Item *re = calloc((size_t)n, sizeof(Item));
    if (re && k == n) { for (int i = 0; i < n; i++) re[i] = C.picks.items[ord[i]]; memcpy(C.picks.items, re, sizeof(Item) * (size_t)n); } free(re); }
  else ns = C.picks.n && !strcmp(C.picks.items[0].type, "series");
  fprintf(stderr, "[cinema] mood %s: %d picks (%d series, %d films; %d its own)\n", cp_mood_words(place), C.picks.n, ns, C.picks.n - ns, own);
  { char nl[600] = ""; for (int i = 0; i < C.picks.n && i < 8; i++) snprintf(nl + strlen(nl), sizeof nl - strlen(nl), "%s%s", i ? " | " : "", C.picks.items[i].id); fprintf(stderr, "[cinema] mood %s titles: %s\n", cp_mood_words(place), nl); } /* (which titles: the emulator's walk and a report read them) */
}
static void picks_reload_keep(void) { /* the held mood's picks again (filled since, or back from a title page): the same pick shown, by its id */
  char id[SB_ID] = ""; if (C.pIdx < C.picks.n) snprintf(id, sizeof id, "%s", C.picks.items[C.pIdx].id); picks_load(C.held);
  for (int i = 0; i < C.picks.n && id[0]; i++) if (!strcmp(C.picks.items[i].id, id)) { C.pIdx = i; break; } }
static const Item *pick(void) { return C.picks.n && C.pIdx < C.picks.n ? &C.picks.items[C.pIdx] : NULL; }
static void mood_restore(void) { } /* (nothing to put back: the cinema never takes a mood, it reads the moods' rows) */

/* the art behind the lobby and on the Genres menu's card: For you's first pick, its backdrop */
void cinema_art(char *out, size_t cap) {
  out[0] = 0; ItemList l; if (taste_row_peek(TMD_FORYOU, &l, 4) > 0) for (int i = 0; i < l.n && !out[0]; i++) if (l.items[i].background[0]) snprintf(out, cap, "%s", l.items[i].background); /* (read, no mood taken) */
  itemlist_clear(&l); }

/* ---- drawing helpers: the design's coordinates are the reading start's (Arabic: from the right) ---- */
static int R;
static float X(float x, float w) { return R ? x : SB_W - x - w; }       /* a box's left edge */
static float XT(float xr) { return R ? xr : SB_W - xr; }                 /* a text's start edge */
static int AL(void) { return R ? ALIGN_RIGHT : ALIGN_LEFT; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float ease(float t) { t = clamp01(t); return 1 - (1 - t) * (1 - t) * (1 - t); }
/* a panel of the royal cinema: deep black glass, a warm sheen from its top, a hairline of champagne gold, a soft gold
   light at its reading-start corner (warm: the one in focus or the mood held, its gold brighter) */
static void glass_box(float x, float y, float w, float h, float r, int warm, float a) {
  gfx_shadow(x, y + 18, w, h, r, 44, BLACK_A((int)(170 * a)));
  gfx_rrect_v(x, y, w, h, r, RGBA(24, 19, 12, (int)(236 * a)), RGBA(9, 7, 5, (int)(246 * a)));
  gfx_rrect_v(x, y, w, h * 0.5f, r, GOLDL_A((int)((warm ? 30 : 14) * a)), GOLDL_A(0));
  gfx_alpha_tex(gfx_radial_tex(), R ? x + w - w * 0.55f : x - w * 0.1f, y - h * 0.35f, w * 0.65f, h * 0.9f, GOLD_A((int)((warm ? 34 : 18) * a)));
  gfx_ring(x, y, w, h, r, 1.5f, GOLD_A((int)((warm ? 190 : 90) * a))); }
static float g_dy; /* (OUSWISFLIX, Majid 382: how far the page is drawn down, under the cinema's sub-navigation: the focus ring follows it) */
static void offset_off(void) { gfx_offset_push(0, -g_dy); } static void offset_on(void) { gfx_offset_pop(); } /* (a thing drawn at the screen's own place: the foot, the ground) */
static void focus_at(float x, float y, float w, float h, float r) { y += g_dy; /* the focus: a ring of light gold, a breathing gold glow, a small lift as it lands */
  if (C.fx != x || C.fy != y || C.fw != w) timer_start(&C.pop, 0.22f); C.fx = x; C.fy = y; C.fw = w; C.fh = h; C.fr = r; }
static void focus_draw(void) {
  if (topNav.active || C.fw <= 0) return; float k = C.pop.on ? 1 + 0.025f * sinf(timer_x(&C.pop) * 3.14159f) : 1, cx = C.fx + C.fw / 2, cy = C.fy + C.fh / 2;
  float w = C.fw * k, h = C.fh * k, x = cx - w / 2, y = cy - h / 2, pulse = 0.5f + 0.5f * sinf((float)app_now() * 2.4f);
  gfx_shadow(x - 4, y - 2, w + 8, h + 8, C.fr + 4, 30, GOLD_A((int)(50 + 40 * pulse)));
  gfx_ring_out(x, y, w, h, C.fr, 4, GOLDL_A(255)); gfx_ring_out(x - 4, y - 4, w + 8, h + 8, C.fr + 4, 1.5f, GOLD_A(110)); }
static int ar_ui(void) { return !strcmp(i18n_lang(), "ar"); }
static int has_latin(const char *s) { for (const char *q = s; s && *q; q++) if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z')) return 1; return 0; }
static int has_ar(const char *s) { for (const unsigned char *q = (const unsigned char *)s; s && *q; q++) if (*q >= 0xd8 && *q <= 0xdb) return 1; return 0; }
/* a star's name as the page shows it: in Arabic letters on the Arabic page (core/cinepick.c), as TMDB has it otherwise */
static const char *star_name(int i) { if (!ar_ui() || !has_latin(S.st.s[i].name)) return S.st.s[i].name; static char b[12][160]; int k = i % 12; cp_ar_letters(S.st.s[i].name, b[k], sizeof b[k]); return b[k]; }
static void star_label(const char *nm, float cx, float y, float maxw, int lit) { /* the whole name: two lines where it needs them, smaller where even they are short */
  int px = 21; while (px > 15 && text_width(nm, px, 700, 0) > maxw * 1.9f) px--;
  if (text_width(nm, px, 700, 0) <= maxw) text_draw(nm, cx, y, px, lit ? 800 : 600, lit ? GOLDL : WHITE_A(225), 0, 0, ALIGN_CENTER);
  else text_draw_wrapped(nm, cx, y, maxw, 3, px, lit ? 800 : 600, lit ? GOLDL : WHITE_A(225), 0, ALIGN_CENTER, px + 5); }
/* a face: TMDB's picture in a gold ring; a star TMDB has no picture of: the first letter of the name on gold, never an empty circle */
static void face_n(const char *img, const char *nm, float cx, float cy, float d) {
  char big[512]; const char *w = img ? strstr(img, "/t/p/w185/") : NULL; /* (a big face: TMDB's sharper size of the same picture, h632, not the small w185 stretched) */
  if (w && d > 120) { snprintf(big, sizeof big, "%.*s/t/p/h632/%s", (int)(w - img), img, w + 10); img = big; }
  GLuint t = img && img[0] ? img_get_shaped(img, (int)d, (int)d, d / 2, 2) : 0;
  gfx_circle(cx, cy, d / 2 + 4, RGBA(150, 112, 52, 200));
  if (t) gfx_image(t, cx - d / 2, cy - d / 2, d, d, 0, WHITE_A(255), 0, 0, 1, 1);
  else if (nm && nm[0] && !(img && img[0])) { gfx_circle(cx, cy, d / 2, RGB(40, 31, 18)); char ini[8] = ""; int l = ((unsigned char)nm[0] & 0x80) ? (((unsigned char)nm[0] & 0xe0) == 0xc0 ? 2 : 3) : 1; snprintf(ini, sizeof ini, "%.*s", l, nm);
    text_draw(ini, cx, cy - text_line_height((int)(d * 0.42f)) / 2, (int)(d * 0.42f), 800, GOLDL, 0, 0, ALIGN_CENTER); }
  else ph_circle(cx, cy, d / 2);
  gfx_ring(cx - d / 2 - 4, cy - d / 2 - 4, d + 8, d + 8, d / 2 + 4, 2, GOLD_A(210)); }
static void face(const char *img, float cx, float cy, float d) { face_n(img, NULL, cx, cy, d); }
static const char *cine_asset(const char *name) { static char b[8][300]; static int k; extern const char *plat_asset_dir(void); k = (k + 1) % 8; snprintf(b[k], sizeof b[k], "file://%s/cinema/%s", plat_asset_dir(), name); return b[k]; }
static uint32_t picTint = 0xffffffffu; /* (the ornaments' light: softer on the small doors) */
static void pic(const char *name, float x, float y, float w, float h, float u0, float v0, float u1, float v1) { float a; GLuint t = img_get(cine_asset(name), (int)w, (int)h, &a); if (t) gfx_image(t, x, y, w, h, 0, picTint, u0, v0, u1, v1); }
static void ornate_corners(float x, float y, float w, float h, float c) { /* his framed box's gold corner at the four corners (Majid 382: the lobby's cards, as his design) */
  pic("qcorner-raw.png", x - 4, y - 4, c, c * 0.8f, 0, 0, 1, 1); pic("qcorner-raw.png", x + w - c + 4, y - 4, c, c * 0.8f, 1, 0, 0, 1);
  pic("qcorner-raw.png", x - 4, y + h - c * 0.8f + 4, c, c * 0.8f, 0, 1, 1, 0); pic("qcorner-raw.png", x + w - c + 4, y + h - c * 0.8f + 4, c, c * 0.8f, 1, 1, 0, 0); }
static void gold_line(float xr, float y, float w) { /* a thin gold line fading away from the title's start */
  float x0 = R ? xr - w : xr; gfx_rrect_h(x0, y, w, 2, 1, R ? GOLD_A(0) : GOLDL_A(210), R ? GOLDL_A(210) : GOLD_A(0)); }
static void header(const char *title, const char *sub) { /* the page's name under a gold crown, in champagne gold */
  float tw = text_width(title, 56, 900, 0), ix = R ? 1848 - tw - 64 : SB_W - 1848 + tw + 20; /* (OUSWISFLIX, the royal design: the crown in a medallion of gold) */
  gfx_alpha_tex(gfx_radial_tex(), ix - 30, 124 - 30, 104, 104, GOLD_A(40)); gfx_circle(ix + 22, 154, 30, RGBA(30, 22, 12, 230)); gfx_ring(ix - 8, 124, 60, 60, 30, 2, GOLD_A(220)); gfx_ring(ix - 13, 119, 70, 70, 35, 1, GOLD_A(110));
  { float a2; GLuint ct = img_get(cine_asset("crown-raw.png"), 64, 64, &a2); if (ct) gfx_image(ct, ix - 4, 128, 52, 52 * a2 > 0 ? 52 / a2 : 52, 0, WHITE_A(255), 0, 0, 1, 1); else icon_draw("cin_crown", ix + 2, 134, 40, GOLDL); } /* (his crown, Majid 382) */
  text_draw(title, XT(1848), 120, 56, 900, GOLDL, 0, 1200, AL());
  text_draw(sub, XT(1848), 196, 26, 500, WHITE_A(200), 0, 1200, AL()); gold_line(XT(1848), 246, 520); }
static void footer(const char *hint) { /* (the royal design: the keys' hint in a black glass pill, a gold hairline) */
  float dyk = g_dy; offset_off(); g_dy = 0; float w = text_width(hint, 22, 500, 0) + 48; if (w > 1560) w = 1560; float x = R ? 1848 - w : SB_W - 1848;
  gfx_rrect(x, SB_H - 72, w, 46, 23, INK_A(190)); gfx_ring(x, SB_H - 72, w, 46, 23, 1.2f, GOLD_A(110));
  text_draw(hint, x + w / 2, SB_H - 72 + (46 - text_line_height(22)) / 2, 22, 500, GOLDL_A(200), 0, w - 30, ALIGN_CENTER); g_dy = dyk; offset_on(); }
static float pill_icon(float xr, float y, float h, const char *t, int px, int wt, int primary, int lit, const char *icon) { /* a pill from the reading-start edge xr (an icon before its words); returns its width: the first in gold, the others black glass with a gold hairline */
  float iz = icon ? 26 : 0, tw = text_width(t, px, wt, 0), w = tw + h + (icon ? iz + 12 : 0), x = R ? xr - w : SB_W - xr;
  if (primary) { gfx_shadow(x, y + 8, w, h, h / 2, 22, GOLD_A(lit ? 110 : 50)); gfx_rrect_v(x, y, w, h, h / 2, CREAM_HI, CREAM_LO); gfx_ring(x, y, w, h, h / 2, 1.5f, GOLD_A(200)); } /* (a deeper gold under near-black words: they read clearly, focused or not) */
  else { gfx_rrect(x, y, w, h, h / 2, lit ? RGBA(46, 36, 20, 235) : INK_A(170)); gfx_ring(x, y, w, h, h / 2, 1.5f, GOLD_A(lit ? 220 : 120)); }
  uint32_t col = primary ? RGB(6, 3, 0) : (lit ? GOLDL : WHITE_A(240)); if (primary) wt = 900; /* (Majid 384: dark and clear on the TV) */ float tx = x + w / 2;
  if (icon) { float ix = R ? x + w - h / 2 - iz : x + h / 2; icon_draw(icon, ix, y + (h - iz) / 2, iz, col); tx = R ? x + (w - iz - 12) / 2 : x + iz + 12 + (w - iz - 12) / 2; }
  text_draw(t, tx, y + (h - text_line_height(px)) / 2, px, wt, col, 0, 0, ALIGN_CENTER); return w; }
static float pill(float xr, float y, float h, const char *t, int px, int wt, int primary, int lit) { return pill_icon(xr, y, h, t, px, wt, primary, lit, NULL); }
static const char *mood_art(int i) { /* (OUSWISFLIX, Majid 378: each mood's own scene, drawn by tools/ouswisflix/cinema-art.py: never a film's still, never a face) */
  static char u[CP_NMOODS][300]; if (i < 0 || i >= CP_NMOODS) return ""; if (!u[i][0]) { extern const char *plat_asset_dir(void); snprintf(u[i], sizeof u[i], "file://%s/cinema/mood-%d.jpg", plat_asset_dir(), i); } return u[i]; }
static void mood_tile(float x, float y, float w, float h, int i, int lit, int held, int px) { /* a mood: its own scene, a gold icon over its name, a dark foot under the words */
  GLuint t = img_get_shaped(mood_art(i), (int)w, (int)h, 18, 1);
  if (lit) gfx_alpha_tex(gfx_radial_tex(), x - 70, y - 50, w + 140, h + 100, GOLD_A(90));
  if (t) gfx_image(t, x, y, w, h, 0, WHITE_A(lit || held ? 255 : 200), 0, 0, 1, 1); else gfx_rrect_v(x, y, w, h, 18, RGB(48, 38, 22), RGB(16, 12, 8));
  gfx_rrect_v(x, y + h * 0.3f, w, h * 0.7f, 18, INK_A(0), INK_A(235));
  gfx_rrect_v(x, y, w, h * 0.45f, 18, INK_A(120), INK_A(0)); /* (the icon reads on any scene) */
  { float iz = h * 0.46f; char nm[32]; snprintf(nm, sizeof nm, "mood-icon-%d.png", i); pic(nm, x + w / 2 - iz / 2, y + h * 0.06f, iz, iz, 0, 0, 1, 1); } /* (his gold icon, Majid 382) */
  text_draw(T(cp_mood_words(i)), x + w / 2, y + h - text_line_height(px) - 10, px, 800, lit || held ? GOLDL : WHITE_A(245), 0, w - 16, ALIGN_CENTER);
  gfx_ring(x, y, w, h, 18, held || lit ? 2.5f : 1.2f, held ? GOLD_A(255) : GOLD_A(lit ? 230 : 120)); }
/* the lobby's mood chip (the royal design): black glass, a gold hairline, the mood's gold icon over its name */
static void mood_chip(float x, float y, float w, float h, int i, int held) {
  gfx_rrect_v(x, y, w, h, 14, RGBA(40, 32, 20, 220), RGBA(14, 11, 8, 235)); gfx_rrect_v(x, y, w, h * 0.5f, 14, GOLDL_A(16), GOLDL_A(0));
  { char nm[32]; snprintf(nm, sizeof nm, "mood-icon-%d.png", i); float iz = h - 18; pic(nm, R ? x + w - 14 - iz : x + 14, y + (h - iz) / 2, iz, iz, 0, 0, 1, 1); /* (his gold icon before the name, as his design) */
    const char *t = T(cp_mood_words(i)); float tw = w - iz - 40; int px = 28; while (px > 18 && text_width(t, px, 800, 0) > tw) px--; /* (the whole name) */
    text_draw(t, R ? x + w - 28 - iz : x + 28 + iz, y + (h - text_line_height(px)) / 2, px, 800, held ? GOLDL : WHITE_A(245), 0, 0, AL()); }
  gfx_ring(x, y, w, h, 14, held ? 2.5f : 1.2f, held ? GOLD_A(255) : GOLD_A(130)); }
/* a star's portrait in the lobby's fan: TMDB's picture in a gold frame (the first letter of the name where it has none) */
static void portrait(const char *img, const char *nm, float cx, float cy, float w, float h, int big) {
  char hi[512]; const char *q = img ? strstr(img, "/t/p/w185/") : NULL; if (q && big) { snprintf(hi, sizeof hi, "%.*s/t/p/h632/%s", (int)(q - img), img, q + 10); img = hi; }
  float x = cx - w / 2, y = cy - h / 2; GLuint t = img && img[0] ? img_get_shaped(img, (int)w, (int)h, 12, 1) : 0;
  gfx_shadow(x, y + 8, w, h, 12, 22, BLACK_A(200));
  if (t) gfx_image(t, x, y, w, h, 0, WHITE_A(255), 0, 0, 1, 1);
  else { gfx_rrect_v(x, y, w, h, 12, RGB(48, 38, 22), RGB(20, 15, 9)); if (nm && nm[0]) { char ini[8] = ""; int l = ((unsigned char)nm[0] & 0x80) ? (((unsigned char)nm[0] & 0xe0) == 0xc0 ? 2 : 3) : 1; snprintf(ini, sizeof ini, "%.*s", l, nm);
      text_draw(ini, cx, cy - text_line_height((int)(w * 0.4f)) / 2, (int)(w * 0.4f), 800, GOLDL, 0, 0, ALIGN_CENTER); } }
  gfx_ring(x, y, w, h, 12, big ? 3 : 1.5f, big ? GOLDL_A(240) : GOLD_A(170)); }

/* ---- the lobby ---- */
#define CARD_Y 262.0f
#define CARD_H2 410.0f
#define DOOR_W 760.0f
#define SJ_W 866.0f /* (OUSWISFLIX, the royal design: Star journey the wider door, Watch mood beside it) */
#define WM_W 860.0f /* (Majid 386: from the screen's edge by Discover to Star journey: no gap) */
static void reel_at(float cx, float cy, float r, uint32_t c);
static void lobby_draw(void) {
  header(T("Private Cinema"), T("Your private screening room, chosen to your taste"));
  /* Star journey (the royal design: its name and words at the top, the stars' portraits in a fan below) */
  float ax = X(980, SJ_W), bx = X(72, WM_W);
  glass_box(ax, CARD_Y, SJ_W, CARD_H2, 34, 1, 1); ornate_corners(ax, CARD_Y, SJ_W, CARD_H2, 80);
  text_draw(T("Star journey"), XT(1798), CARD_Y + 40, 56, 900, GOLDL, 0, SJ_W - 100, AL());
  text_draw(T("Pick a star and step into their works, directors and co-stars"), XT(1798), CARD_Y + 124, 27, 500, WHITE_A(215), 0, SJ_W - 100, AL());
  text_draw(T("From their best known works to their newest"), XT(1798), CARD_Y + 170, 23, 400, GOLDL_A(235), 0, SJ_W - 100, AL());
  { int n = nstars(); float fcx = ax + SJ_W / 2, fcy = CARD_Y + 318;
    reel_at(ax + 62, fcy, 26, GOLD_A(120)); reel_at(ax + SJ_W - 62, fcy, 26, GOLD_A(120)); /* (a reel at each end of the strip) */
    gfx_rrect_h(ax + 96, fcy - 1, SJ_W - 192, 2, 1, GOLD_A(0), GOLD_A(0)); gfx_rrect_h(ax + 96, fcy - 1, (SJ_W - 192) / 2, 2, 1, GOLD_A(0), GOLDL_A(120)); gfx_rrect_h(fcx, fcy - 1, (SJ_W - 192) / 2, 2, 1, GOLDL_A(120), GOLD_A(0));
    if (!n) text_draw_wrapped(T("Your stars show here after you watch"), fcx, fcy - 26, SJ_W - 260, 2, 30, 700, GOLDL, 0, ALIGN_CENTER, 42); /* (no stars yet: what brings them, plainly; never empty frames) */
    else { static const float pw[4] = { 124, 100, 84, 70 }, ph[4] = { 160, 130, 110, 92 }, po[4] = { 0, 104, 190, 262 }; int show = n > 7 ? 7 : n;
      for (int r = 3; r >= 0; r--) for (int sd = 1; sd >= 0; sd--) { int i = r == 0 ? 0 : (sd ? 2 * r - 1 : 2 * r); if (r == 0 && sd == 0) continue; if (i >= show) continue; /* (the first in the middle, the next ones by turns at its sides, smaller) */
          float cx = fcx + (r == 0 ? 0 : ((sd ? 1 : -1) * (R ? 1 : -1) * po[r])); if (r == 0) gfx_alpha_tex(gfx_radial_tex(), cx - 140, fcy - 140, 280, 280, GOLD_A(70));
          portrait(S.st.s[i].img, star_name(i), cx, fcy, pw[r], ph[r], r == 0); }
      pic("i-star.png", fcx - 22, fcy - 80 - 44, 44, 44, 0, 0, 1, 1); } } /* (a gold star over the first, as his design) */
  /* Watch mood */
  glass_box(bx, CARD_Y, WM_W, CARD_H2, 34, 0, 1); ornate_corners(bx, CARD_Y, WM_W, CARD_H2, 80);
  float wr = R ? bx + WM_W - 48 : SB_W - (bx + 48); /* (its words' start edge, as the design's) */
  text_draw(T("Watch mood"), XT(wr), CARD_Y + 40, 56, 900, GOLDL, 0, WM_W - 96, AL());
  text_draw(T("Tell us your mood and we pick one title for it"), XT(wr), CARD_Y + 124, 25, 500, WHITE_A(215), 0, WM_W - 96, AL());
  text_draw(T("No scrolling through lists"), XT(wr), CARD_Y + 166, 23, 400, GOLDL_A(235), 0, WM_W - 96, AL());
  { static const int SIX[6] = { 0, 1, 2, 5, 4, 3 }; float cw = (WM_W - 96 - 2 * 18) / 3, ch = 74; for (int k = 0; k < 6; k++) { int i = SIX[k]; float xr = wr - (k % 3) * (cw + 18), x = R ? xr - cw : SB_W - xr, y = CARD_Y + 226 + (k / 3) * (ch + 16); /* (Majid 386: six, as his design: Mystery, Action, Thrill / Epic, Romantic, Funny) */ /* (six moods, each its gold icon over its name) */
      mood_chip(x, y, cw, ch, i, C.held == i); } }
  /* the stars of this taste */
  float lw = text_width(T("Stars from your taste"), 32, 700, 0);
  text_draw(T("Stars from your taste"), XT(1848), 700, 32, 700, GOLDL, 0, 900, AL());
  text_draw(T("The ones you watch most"), XT(1848 - lw - 22), 708, 22, 400, WHITE_A(150), 0, 600, AL());
  int n = nstars(), shown = n > 5 ? 5 : n;
  if (!n && S.done) { float mx = X(1454, 392); glass_box(mx, 766, 392, 104, 24, 0, 1); text_draw_wrapped(T("Your stars show here after you watch"), mx + 196, 794, 340, 2, 24, 600, GOLDL_A(235), 0, ALIGN_CENTER, 32); } /* (no dark circles: the words, in a glass box) */
  for (int i = 0; i < shown; i++) { float cx = R ? 1788 - i * 184 : SB_W - 1788 + i * 184; int lit = C.zone == 1 && C.idx == i && !topNav.active; /* (every star's name under its face) */
    if (lit) gfx_alpha_tex(gfx_radial_tex(), cx - 110, 710, 220, 220, GOLD_A(80)); pic("laurel-raw.png", cx - 76, 820 - 78, 152, 152, 0, 0, 1, 1); face_n(S.st.s[i].img, star_name(i), cx, 820, 96); star_label(star_name(i), cx, 884, 172, lit); } /* (each face in his laurels; Majid 386: names further apart) */
  /* Discover's door and, beside it, the three small ones (Majid 379): the last film watched, Guess the scene, the harvest */
  static const char *const DE[4] = { "door-after.png", "door-guess.png", "door-harvest.png", NULL };
  static const char *const DN[4] = { "Last film you watched", "Guess the scene", "Your harvest", "Discover" }, *const DS[4] = { "Its seal, its story, what next", "Ten scenes, four titles", "Your month in numbers", "Every mood and catalog" }, *const DI[4] = { "cin_clap", "g_star", "d_award", "cin_compass" };
  for (int d = 0; d < 4; d++) { float dx = X(735 - d * 221, 205); glass_box(dx, 770, 205, 140, 24, 0, 0.85f); picTint = WHITE_A(140); ornate_corners(dx, 770, 205, 140, 40); picTint = 0xffffffffu; /* (Majid 384: the small doors' glow softer) */
    if (DE[d]) pic(DE[d], R ? dx + 205 - 20 - 46 : dx + 20, 780, 46, 46, 0, 0, 1, 1); else icon_draw(DI[d], R ? dx + 205 - 24 - 36 : dx + 24, 786, 36, GOLDL);
    text_draw(T(DN[d]), R ? dx + 205 - 20 : dx + 20, 832, 22, 800, GOLDL, 0, 170, AL()); text_draw(T(DS[d]), R ? dx + 205 - 20 : dx + 20, 868, 16, 500, WHITE_A(190), 0, 170, AL()); }
  footer(T("Left and Right between the cards · Down for the stars · OK opens · Back leaves"));
  /* the focus */
  if (C.zone == 0) { if (C.idx == 0) focus_at(ax, CARD_Y, SJ_W, CARD_H2, 34); else focus_at(bx, CARD_Y, WM_W, CARD_H2, 34); }
  else if (C.idx < shown) { float cx = R ? 1788 - C.idx * 184 : SB_W - 1788 + C.idx * 184; focus_at(cx - 48, 820 - 48, 96, 96, 48); }
  else { int d = C.idx - shown; float dx = X(735 - d * 221, 205); focus_at(dx, 770, 205, 140, 24); }
}
/* the Discover door sits after the stars in the bottom line (at the line's far end) */
static int line_n(void) { int n = nstars(); return (n > 5 ? 5 : n) + 4; } /* (the stars, then the last film, Guess the scene, the harvest and Discover) */
static void open_disc(int onMood) {
  if (onMood && C.held >= 0) taste_moment_quiet(cp_mood_engine(C.held)); /* («All of this mood's picks», pressed: Discover opens on that mood) */
  board_disc_set_type(C.type); fprintf(stderr, "[cinema] Discover opened (%s)\n", onMood ? "on the mood" : "as it is"); app_go(SCR_DISC, NULL, 0); }
static int lobby_key(int k) {
  if (C.zone == 0) {
    if (k == K_RIGHT && C.idx == 0) { C.idx = 1; sound_focus(); return 1; }
    if (k == K_LEFT && C.idx == 1) { C.idx = 0; sound_focus(); return 1; }
    if (k == K_UP) { C.sub = 1; C.subIdx = sub_current(); sound_focus(); return 1; } /* (Majid 382: the cinema's sub-navigation, then the app's bar) */
    if (k == K_DOWN) { C.zone = 1; C.idx = C.idx == 0 ? 0 : line_n() - 1; sound_focus(); return 1; }
    if (k == K_OK) { sound_play(SND_TAB);
      if (C.idx == 1) { C.mode = M_MOOD; C.zone = 0; C.tile = C.held >= 0 ? C.held : 0; C.btn = 0; picks_load(C.tile); fprintf(stderr, "[cinema] watch mood opened\n[cinema] now: watch mood\n"); return 1; }
      if (nstars()) { C.zone = 1; C.idx = 0; } else toast(T("Your stars show here as you watch more"), 2600, NULL); return 1; }
    return k != K_BACK; }
  if (k == K_RIGHT && C.idx + 1 < line_n()) { C.idx++; sound_focus(); return 1; }
  if (k == K_LEFT && C.idx > 0) { C.idx--; sound_focus(); return 1; }
  if (k == K_UP) { C.zone = 0; C.idx = C.idx >= line_n() - 4 ? 1 : 0; sound_focus(); return 1; } /* (from the doors under Watch mood: Watch mood) */
  if (k == K_OK) { sound_play(SND_TAB); int sh = line_n() - 4; if (C.idx == line_n() - 1) open_disc(0); else if (C.idx == sh) after_open(); else if (C.idx == sh + 1) guess_open(); else if (C.idx == sh + 2) harvest_open(); else credits_person_imdb(S.st.s[C.idx].tid, on_star_imdb, (void *)(uintptr_t)++askGen); return 1; }
  if (k == K_BACK) { C.zone = 0; C.idx = 0; return 1; }
  return 1;
}

/* ---- watch mood ---- */
#define TILE_W 300.0f
#define TILE_H 100.0f
#define TILE_G 20.0f
#define TILES_Y 262.0f
static float tile_x(int i) { return 1848 - TILE_W - (i % 2) * (TILE_W + TILE_G); }
static float tile_y(int i) { return TILES_Y + (i / 2) * (TILE_H + TILE_G); }
static const char *BTN[4] = { "Play this", "Another one", "Title page", "All picks for this mood" };
static float btn_xr[4], btn_w[4];
static const char *pick_name(const Item *it); static int pick_parts(const Item *it, const char **pt);
/* the pick's place while it has none (signed out, nothing watched yet, the picks still coming, or none for the mood):
   a reel in the cinema's gold on a warm screen with a strip of film at its top and foot, the mood's name and why it is
   empty, never a bare grey box */
static void reel_at(float cx, float cy, float r, uint32_t c) {
  gfx_ring(cx - r, cy - r, 2 * r, 2 * r, r, 4, c); gfx_rrect(cx - r * 0.16f, cy - r * 0.16f, r * 0.32f, r * 0.32f, r * 0.16f, c);
  for (int q = 0; q < 5; q++) { float a = -1.5708f + q * 1.2566f, hx = cx + cosf(a) * r * 0.55f, hy = cy + sinf(a) * r * 0.55f, hr = r * 0.2f; gfx_ring(hx - hr, hy - hr, 2 * hr, 2 * hr, hr, 3, c); } }
static void empty_pick(float x, float y, float w, float h) {
  gfx_rrect_v(x, y, w, h, 24, RGBA(52, 40, 22, 150), RGBA(18, 14, 9, 210)); gfx_ring(x, y, w, h, 24, 1.5f, GOLDL_A(60));
  for (int e = 0; e < 2; e++) { float sy = e ? y + h - 40 : y + 18; for (float sx = x + 34; sx + 26 <= x + w - 30; sx += 52) gfx_rrect(sx, sy, 26, 22, 6, GOLDL_A(26)); } /* (the film's holes) */
  float cx = x + w / 2, cy = y + h * 0.36f; gfx_circle(cx, cy, 92, GOLDL_A(18)); reel_at(cx, cy, 64, GOLDL_A(225));
  const char *mn = C.held >= 0 ? T(cp_mood_words(C.held)) : T("Watch mood");
  text_draw(mn, cx, cy + 96, 44, 900, GOLDL, 0, w - 80, ALIGN_CENTER);
  text_draw(T(C.waiting ? "Getting your picks ready…" : sb_signed_in() ? "Nothing for this mood yet" : "Sign in and watch a little, and your picks show here"), cx, cy + 160, 27, 600, WHITE_A(205), 0, w - 120, ALIGN_CENTER); }
/* an overview without the empty quotes a missing name leaves ("" or «», with or without a space in them: Majid 378) */
static const char *no_empty_quotes(const char *in) {
  static char b[1400]; if (!in || !*in) return in; size_t o = 0; const char *q = in;
  static const char *const PAIR[][2] = { { "\"", "\"" }, { "\u00ab", "\u00bb" }, { "\u201c", "\u201d" } };
  while (*q && o + 4 < sizeof b) { int hit = 0;
    for (int k = 0; k < 3 && !hit; k++) { size_t a = strlen(PAIR[k][0]); if (strncmp(q, PAIR[k][0], a)) continue; const char *r = q + a; while (*r == ' ') r++; size_t z = strlen(PAIR[k][1]);
      if (!strncmp(r, PAIR[k][1], z)) { q = r + z; while (*q == ' ' && o && b[o - 1] == ' ') q++; hit = 1; } }
    if (!hit) b[o++] = *q++; }
  b[o] = 0; return b; }
static void mood_draw(void) {
  header(T("Watch mood"), T("What's your mood tonight? Pick one, we choose one title"));
  for (int i = 0; i < CP_NMOODS; i++) { float x = X(tile_x(i), TILE_W), y = tile_y(i); int foc = C.zone == 0 && C.tile == i, held = C.held == i;
    mood_tile(x, y, TILE_W, TILE_H, i, foc, held, 30);
    if (foc) focus_at(x, y, TILE_W, TILE_H, 18); }
  /* the pick */
  float rx = X(72, 1100), ry = TILES_Y, rw = 1100, rh = 5 * TILE_H + 4 * TILE_G; glass_box(rx, ry, rw, rh, 34, 1, 1);
  const Item *it = pick(); float ix = rx + 24, iy = ry + 24, iw = rw - 48, ih = 284; /* (Majid 379: the picture a little lower, so the lines under it end above the buttons) */
  if (!it) { empty_pick(rx + 24, ry + 24, rw - 48, rh - 48); return; }
  { float k = ease((float)(app_now() - C.modeAt) / 0.5f); gfx_opacity_push(k); } /* (a pick coming in: faded in) */
  GLuint tex = it->background[0] ? img_get_shaped(it->background, (int)iw, (int)ih, 24, 1) : 0;
  if (tex) gfx_image(tex, ix, iy, iw, ih, 0, WHITE_A(255), 0, 0, 1, 1); else ph_box(ix, iy, iw, ih, 24);
  gfx_rrect_v(ix, iy + ih * 0.3f, iw, ih * 0.7f, 24, INK_A(0), INK_A(240)); gfx_ring(ix, iy, iw, ih, 24, 1.5f, GOLD_A(120));
  { const char *g = T("Picked for you"); float gw = text_width(g, 23, 700, 0) + 40, gx = R ? ix + iw - 24 - gw : ix + 24; gfx_shadow(gx, iy + 28, gw, 48, 24, 16, BLACK_A(190)); gfx_rrect_v(gx, iy + 24, gw, 48, 24, GOLDL, GOLD_HI); gfx_ring(gx, iy + 24, gw, 48, 24, 1.5f, RGBA(255, 236, 196, 230)); /* (a bright gold under near-black words) */ text_draw(g, gx + gw / 2, iy + 24 + (48 - text_line_height(23)) / 2, 23, 800, INK_TXT, 0, 0, ALIGN_CENTER); }
  { const char *nm = title_ar(pick_name(it)); /* (Majid 384: a Latin-only title in Arabic letters) */ int px = text_width(nm, 66, 900, -0.5f) > iw - 70 ? 52 : 66; text_draw(nm, XT(1112), iy + ih - 150 + (66 - px), px, 900, GOLDL, -0.5f, iw - 70, AL()); }
  int src = 0, cold = 0; float vote = 0; if (!taste_pick_facts(it->id, &src, &vote, &cold)) { float v = cinefill_vote(it->id); if (v > 0) { vote = v; cold = 1; } } /* (Majid 378: a title of TMDB's fill: among the best rated for the mood) */
  if (vote > 0) { float bw = 92, bh = bw * 1.0f, bx = R ? rx - bw / 2 : rx + rw - bw / 2, by = ry + 30; /* (Majid 386: on the card's edge, half over it) */ /* (Majid 384: at the card's corner, never over the picture's own title) */ pic("rating-raw.png", bx, by, bw, bh, 0, 0, 1, 1); char r[16]; snprintf(r, sizeof r, "%.1f", vote); /* (his empty badge, the real rating written on it) */
    text_draw(r, bx + bw / 2, by + bh * 0.47f - text_line_height(30) / 2, 30, 900, RGB(58, 38, 10), 0, 0, ALIGN_CENTER); }
  { const char *pt[6]; int np = pick_parts(it, pt); float xr = 1112, cy = iy + ih - 66, chh = 42, lim = iw - 60; /* (the royal design: its facts as chips, its rating and kind first under a gold star) */
    for (int k = 0; k < np; k++) { char t[160]; snprintf(t, sizeof t, "%s", pt[k]); /* (the rating on his badge, over the picture: Majid 382) */
      float iz = 0, w = text_width(t, 22, 600, 0) + 32 + (iz ? iz + 8 : 0); if (1112 - xr + w > lim) break; float x = R ? xr - w : SB_W - xr;
      gfx_rrect(x, cy, w, chh, chh / 2, INK_A(170)); gfx_ring(x, cy, w, chh, chh / 2, 1.2f, GOLD_A(130));
      if (iz) icon_draw("star", R ? x + w - 16 - iz : x + 16, cy + (chh - iz) / 2, iz, GOLDL);
      text_draw(t, iz ? (R ? x + (w - iz - 8) / 2 : x + iz + 8 + (w - iz - 8) / 2) : x + w / 2, cy + (chh - text_line_height(22)) / 2, 22, 600, WHITE_A(235), 0, 0, ALIGN_CENTER); xr -= w + 10; } }
  { const TmdbLoc *L = tmdb_loc(it->type, it->id, 1); const char *ds = tmdb_words(L, it->description); /* its real words: TMDB's in the app's language, else the addon's; on the Arabic page Arabic only (the app's translation, as the title page has it) */
    if (ds && *ds && ar_ui() && has_latin(ds) && !has_ar(ds)) { const char *m = mtrans_ar(ds); ds = m && has_ar(m) ? m : NULL; }
    ds = no_empty_quotes(ds); if (ds && *ds) text_draw_wrapped(ds, XT(1124), iy + ih + 14, iw - 20, 2, 24, 500, WHITE_A(215), 0, AL(), 34); }
  text_draw(T(cp_reason_key(src, cold)), XT(1124), iy + ih + 88, 25, 600, GOLDL, 0, iw - 20, AL());
  { char line[200]; snprintf(line, sizeof line, "%s · %s", T(lib_item_watched(it) ? "Watched" : "Not watched yet"), T(lib_has(it->id) ? "In your list" : "Not in your list"));
    text_draw(line, XT(1124), iy + ih + 124, 22, 400, WHITE_A(160), 0, iw - 20, AL()); } /* (it ends above the buttons: Majid 379) */
  gfx_opacity_pop();
  float xr = 1124, by = ry + rh - 94; for (int b = 0; b < 4; b++) { float w = pill_icon(xr, by, 70, T(BTN[b]), 26, 700, b == 0, C.zone == 1 && C.btn == b, b == 0 ? "play" : NULL);
    btn_xr[b] = xr; btn_w[b] = w; xr -= w + 16; }
  if (C.zone == 1) { float x = R ? btn_xr[C.btn] - btn_w[C.btn] : SB_W - btn_xr[C.btn]; focus_at(x, by, btn_w[C.btn], 70, 35); }
}
/* the pick's words as the banner shows a title's: its name and genres in the app's language (core/tmdb.c, as they are),
   kind, genre, year, length, age */
static const char *pick_name(const Item *it) { const TmdbLoc *L = tmdb_loc(it->type, it->id, 1); return L && L->name && L->name[0] ? L->name : it->name; }
static int pick_parts(const Item *it, const char **pt) {
  static MetaParts mp; static char mk[SB_ID + 100]; static unsigned mg; char kk[SB_ID + 100]; snprintf(kk, sizeof kk, "%s|%s", it->id, it->metaLine);
  if (strcmp(kk, mk) || mg != i18n_gen()) { snprintf(mk, sizeof mk, "%s", kk); mg = i18n_gen(); meta_prep(&mp, it->metaLine, NULL, NULL, 25); }
  const TmdbLoc *L = tmdb_loc(it->type, it->id, 1); int n = 0;
  pt[n++] = T(strcmp(it->type, "series") ? "Movie" : "Series");
  if (L && L->ngenres > 0 && L->genres[0] && L->genres[0][0]) pt[n++] = L->genres[0]; else if (it->genre[0]) pt[n++] = T(it->genre);
  if (mp.year[0]) pt[n++] = mp.year; if (mp.rt[0]) pt[n++] = mp.rt;
  const char *ag = rating_label(it->type, it->id); if (ag && *ag) pt[n++] = ag;
  return n; }
static void act_play(const Item *it) { /* as Play from Home: a film its best stream, a series the episode it is at, else its page plays it */
  fprintf(stderr, "[cinema] play %s\n", it->id);
  if (strcmp(it->type, "series")) { player_choose_best(it->type, it->id, it->id); return; }
  const cJSON *st = js_obj(lib_get(it->id), "state"); const char *v = st && js_num(st, "timeOffset", 0) > 0 ? js_str(st, "video_id", "") : "";
  if (v[0] && strcmp(v, it->id)) { player_choose_best(it->type, it->id, v); return; }
  DetailParams p; memset(&p, 0, sizeof p); p.it = *it; p.playNow = 1; app_go(SCR_DETAIL, &p, 0); }
static int mood_key(int k) {
  if (C.zone == 0) {
    int c = C.tile % 2, r = C.tile / 2;
    if (k == K_UP) { if (r > 0) C.tile -= 2; else { C.sub = 1; C.subIdx = sub_current(); sound_focus(); return 1; } }
    else if (k == K_DOWN) { if (r < CP_NMOODS / 2 - 1) C.tile += 2; else return 1; }
    else if (k == K_RIGHT) { if (c == 0) C.tile++; else if (pick()) { C.zone = 1; C.btn = 0; sound_focus(); return 1; } else return 1; }
    else if (k == K_LEFT) { if (c == 1) C.tile--; else return 1; }
    else if (k == K_OK) { if (C.held != C.tile) picks_load(C.tile); taste_mood_count(cp_mood_engine(C.tile)); if (pick()) { C.zone = 1; C.btn = 0; } sound_play(SND_TAB); return 1; }
    else if (k == K_BACK) { C.mode = M_LOBBY; C.zone = 0; C.idx = 1; fprintf(stderr, "[cinema] now: lobby\n"); return 1; } /* (the line the emulator's walk reads: where it is now) */
    else return 1;
    sound_focus(); C.moodAt = app_now(); return 1; } /* (the mood in focus shows its pick a moment after the focus rests there) */
  const Item *it = pick();
  if (k == K_RIGHT && C.btn < 3) { C.btn++; sound_focus(); return 1; }
  if (k == K_LEFT) { if (C.btn > 0) C.btn--; else C.zone = 0; sound_focus(); return 1; }
  if (k == K_UP || k == K_BACK) { C.zone = 0; sound_focus(); return 1; }
  if (k == K_OK && it) { sound_play(SND_TAB);
    if (C.btn == 0) act_play(it);
    else if (C.btn == 1) { if (C.picks.n > 1) C.pIdx = (C.pIdx + 1) % C.picks.n; else toast(T("Only this pick for this mood right now"), 2600, NULL); fprintf(stderr, "[cinema] another one: %d of %d\n", C.pIdx + 1, C.picks.n); }
    else if (C.btn == 2) { DetailParams p; memset(&p, 0, sizeof p); p.it = *it; taste_row_opened(it->id); app_go(SCR_DETAIL, &p, 0); }
    else open_disc(1);
    return 1; }
  return 1;
}

#include "screens/cinema_pages.inc"

/* ---- the screen ---- */
static void set_bg(void) { /* (OUSWISFLIX, the royal design: the cinema's own velvet ground, tools/ouswisflix/cinema-art.py, on both its pages) */
  char u[512]; extern const char *plat_asset_dir(void); snprintf(u, sizeof u, "file://%s/cinema/bg.jpg", plat_asset_dir());
  if (C.mode == M_AFTER) { cJSON *e = lib_get(A.id); const TmdbLoc *L = e ? tmdb_loc("movie", A.id, 1) : NULL; const char *b = L && L->backdrop && L->backdrop[0] ? L->backdrop : e ? js_str(e, "background", "") : ""; if (b[0]) snprintf(u, sizeof u, "%s", b); } /* (after the film: the film's own picture) */
  if (u[0] && strcmp(u, C.bgFor)) { snprintf(C.bgFor, sizeof C.bgFor, "%s", u); bg_set(u, 250, NULL); } }
static void enter(const void *pp) {
  if (pp) { const CinemaParams *cp = pp; memset(&C.type, 0, sizeof C.type); snprintf(C.type, sizeof C.type, "%s", cp->type[0] ? cp->type : "movie");
    itemlist_clear(&C.picks); C.mode = cp->mood ? M_MOOD : M_LOBBY; C.zone = 0; C.idx = 0; C.tile = 0; C.btn = 0; C.held = -1; C.pIdx = 0;
    C.savedMood = cur_mood(); C.keepMood = 0; C.bgFor[0] = 0; C.fw = 0; C.modeAt = app_now(); C.modeWas = C.mode; memset(C.tileArt, 0, sizeof C.tileArt); C.tileNext = 0; if (C.mode == M_MOOD) picks_load(0);
    fprintf(stderr, "[cinema] opened (%s, %s)\n[cinema] now: %s\n", C.type, C.mode == M_MOOD ? "watch mood" : "lobby", C.mode == M_MOOD ? "watch mood" : "lobby"); }
  else if (C.mode == M_MOOD && C.held >= 0) picks_reload_keep(); /* (back from a title page: the same pick, the list as it was filled) */
  C.keepMood = 0; C.entered = 1; stars_start(); tween_set(&C.ringA, 1);
}
static void leave(void) { mood_restore(); C.entered = 0; fprintf(stderr, "[cinema] left: the moment %d (it was %d)\n", cur_mood(), C.savedMood); } /* (the walk reads that leaving changed nothing) */
static int barWas; /* (OUSWISFLIX: the focus was on the top bar a frame ago: Down from Private Cinema's tab) */
static int key(int k) {
  if (barWas && k == K_DOWN) { barWas = 0; C.zone = 0; if (C.mode != M_MOOD) C.idx = 0; sound_focus(); fprintf(stderr, "[cinema] from the bar: %s\n", C.mode == M_MOOD ? "the moods" : "the lobby's cards"); return 1; } /* (from its tab: the first card, as the page opens) */
  barWas = 0; if (C.sub) return subnav_key(k); if (C.mode == M_MOOD) return mood_key(k); if (C.mode == M_HARVEST) return harvest_key(k); if (C.mode == M_GUESS) return guess_key(k); if (C.mode == M_AFTER) return after_key(k); return lobby_key(k); }
static void tick(float dt) {
  barWas = topNav.active; timer_tick(&C.pop, dt); stars_tick();
  if (C.mode == M_MOOD) { if (C.zone == 0 && C.tile != C.held && app_now() - C.moodAt > 0.25) picks_load(C.tile);
    if (C.waiting && taste_ready()) picks_load(C.held >= 0 ? C.held : 0);
    if (C.fillFor && C.held >= 0 && cp_mood_engine(C.held) == C.fillFor && cinefill_ready(C.fillFor)) picks_reload_keep(); } /* (TMDB's fill came: added after, the pick shown kept) */
  set_bg();
}
static void draw(void) {
  R = app_rtl();
  gfx_rrect_v(0, 0, SB_W, 330, 0, BLACK_A(150), BLACK_A(0)); /* (Majid 379: the velvet ground as the approved design's, not darker: only the top shaded, under the bar) */
  gfx_alpha_tex(gfx_radial_tex(), (R ? SB_W - 760 : -560), -420, 1320, 900, GOLD_A(40)); /* (a soft gold light over the title's corner, a slow beam passing) */
  { float t = (float)fmod(app_now(), 16.0) / 16.0f, bx = R ? SB_W * 1.2f - t * SB_W * 1.6f : -SB_W * 0.2f + t * SB_W * 1.6f; gfx_glare(bx - 240, 0, 480, SB_H, 0, 0.5f, GOLDL_A(10)); }
  if (C.mode != C.modeWas) { C.modeWas = C.mode; C.modeAt = app_now(); }
  { float k = ease((float)(app_now() - C.modeAt) / 0.45f); gfx_opacity_push(k); gfx_offset_push(0, 24 * (1 - k)); /* (the lobby and the moods' page: each comes in, softly) */
    g_dy = C.mode == M_LOBBY || C.mode == M_MOOD ? 68 : C.mode == M_AFTER ? 50 : 40; /* (Majid 384: more room between the app's bar and the cinema's sub-navigation) */ gfx_offset_push(0, g_dy); /* (under the cinema's sub-navigation) */
    if (C.mode == M_MOOD) { mood_draw(); footer(T("Arrows between the moods · OK chooses · «Another one» brings the next pick of the same mood")); } else if (C.mode == M_HARVEST) harvest_draw(); else if (C.mode == M_GUESS) guess_draw(); else if (C.mode == M_AFTER) after_draw(); else lobby_draw();
    gfx_offset_pop(); g_dy = 0; subnav_draw();
    gfx_offset_pop(); gfx_opacity_pop(); }
  focus_draw();
}
static const Item *focused(void) { return NULL; } /* (the buttons are buttons: OK is theirs, never the default open of a card) */
static int origin(float *x, float *y) { if (C.fw <= 0) return 0; *x = C.fx + C.fw / 2; *y = C.fy + C.fh / 2; return 1; }
Screen cinemaScreen = { enter, leave, key, tick, draw, focused, NULL, NULL, origin };

void cinema_open(const char *type) { CinemaParams p; memset(&p, 0, sizeof p); snprintf(p.type, sizeof p.type, "%s", type ? type : "movie"); app_go(SCR_CINEMA, &p, 0); }
void cinema_dev_open(const char *spec) { CinemaParams p; memset(&p, 0, sizeof p); snprintf(p.type, sizeof p.type, "movie"); p.mood = spec && !strcmp(spec, "mood"); app_go(SCR_CINEMA, &p, 0); }
