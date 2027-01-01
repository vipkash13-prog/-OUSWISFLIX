/* OUSWISFLIX (Majid 379): Private Cinema's inner pages, part of screens/cinema.c (included there, its helpers shared):
   - Your cinema harvest: this month's (or year's) watching: hours, films and episodes, the taste by genre, the first
     star, the countries visited (on the design's gold map), shared to a phone on the home network as a picture.
   - Guess the scene: ten scenes (TMDB's textless backdrops), four titles each, a timer, three helps, points kept.
   - After the film: the last film watched: its country's seal (kept in the passport when asked), a true fact (the AI,
     no spoiler, shown only when sure), Liked it?, its director, cast and music, three to watch next.
   The ornaments are pictures cut from Majid's approved designs (tools/ouswisflix/cinema-cut.py); every poster, face,
   name and number is the real data's. */
#include "ui/qr.h"
#include "core/httpd.h"
#include "core/aichain.h"
#include "core/mtrans.h"
#include "platform/plat.h"
#include "stb_image_write.h"

#define INK_BTN RGB(6, 3, 0) /* (OUSWISFLIX, Majid 382: the light buttons' words near-black and heavy: clear on the TV) */
static const char *ar_count(int n, const char *one, const char *two, const char *few, const char *many) { /* the noun after a number, as Arabic counts */
  int m = n % 100; return n == 1 ? one : n == 2 ? two : (m >= 3 && m <= 10) ? few : many; }
static const char *count_words(int n, const char *en1, const char *enN, const char *one, const char *two, const char *few, const char *many) { /* "13 ساعة" in Arabic, "13 hours" otherwise */
  static char b[4][120]; static int k; k = (k + 1) % 4; if (ar_ui()) snprintf(b[k], sizeof b[k], "%d %s", n, n == 1 ? one : n == 2 ? two : ar_count(n, one, two, few, many)); else snprintf(b[k], sizeof b[k], "%d %s", n, n == 1 ? en1 : enN); return b[k]; }
static const char *count_noun(int n, const char *en1, const char *enN, const char *one, const char *two, const char *few, const char *many) { return ar_ui() ? ar_count(n, one, two, few, many) : n == 1 ? en1 : enN; }
static void text_fit(const char *t, float x, float y, float maxw, int px, int minpx, int wt, uint32_t c, int al, int lines) { /* the whole words: smaller until they fit, then on more lines, never cut */
  while (px > minpx && text_width(t, px, wt, 0) > maxw) px--; if (text_width(t, px, wt, 0) <= maxw || lines < 2) text_draw(t, x, y, px, wt, c, 0, 0, al); else text_draw_wrapped(t, x, y, maxw, lines, px, wt, c, 0, al, px + 6); }
static const char *title_ar(const char *nm) { /* a title TMDB has only in Latin letters, in Arabic letters on the Arabic page (as the stars' names are) */
  static char b[4][300]; static int k; if (!ar_ui() || !has_latin(nm) || has_ar(nm)) return nm; k = (k + 1) % 4; cp_ar_letters(nm, b[k], sizeof b[k]); return b[k]; }
static const char *asset(const char *name) { static char b[8][300]; static int k; k = (k + 1) % 8; snprintf(b[k], sizeof b[k], "file://%s/cinema/%s", plat_asset_dir(), name); return b[k]; }
static const char *flag_url(const char *cc) { static char b[4][300]; static int k; k = (k + 1) % 4; snprintf(b[k], sizeof b[k], "file://%s/flags/%s.png", plat_asset_dir(), cc); return b[k]; }
static void image_at(const char *url, float x, float y, float w, float h, uint32_t tint) { float a; GLuint t = img_get(url, (int)w, (int)h, &a); if (t) gfx_image(t, x, y, w, h, 0, tint, 0, 0, 1, 1); }
static void glow_at(float cx, float cy, float rw, float rh, uint32_t c) { gfx_alpha_tex(gfx_radial_tex(), cx - rw, cy - rh, 2 * rw, 2 * rh, c); }
static void particles(void) { /* the designs' gold dust: still points, each breathing slowly */
  float t = (float)app_now(); for (int i = 0; i < 90; i++) { unsigned h = (unsigned)i * 2654435761u; float x = (float)(h % 1920), y = (float)((h >> 11) % 1080), s = 1.5f + (float)((h >> 5) % 3);
    int a = (int)(60 + 90 * (0.5f + 0.5f * sinf(t * (0.6f + (h % 7) * 0.1f) + i))); gfx_circle(x, y, s, GOLDL_A(a)); } }
static void beam(float cx, float top, float w, float h, int a) { /* a soft beam of light from above */
  for (int i = 0; i < 6; i++) { float k = i / 5.0f, bw = w * (0.35f + 0.65f * k); gfx_rrect_v(cx - bw / 2, top + h * k * 0.15f, bw, h * (1 - k * 0.15f), bw / 2, GOLDL_A(a / 6), GOLDL_A(0)); } }
static void page_ground(void) { particles(); }
static void velvet_cover(void) { offset_off(); image_at(asset("bg.jpg"), 0, 0, SB_W, SB_H, WHITE_A(255)); gfx_rrect_v(0, 0, SB_W, 330, 0, BLACK_A(150), BLACK_A(0)); offset_on(); } /* (the velvet over the whole screen: no title's picture behind a question) */
static void card_box(float x, float y, float w, float h, int lit) { glass_box(x, y, w, h, 22, lit, 1); if (lit) { gfx_ring_out(x, y, w, h, 22, 2.5f, GOLDL_A(240)); gfx_shadow(x - 4, y - 2, w + 8, h + 8, 26, 30, GOLD_A(60)); } }
static void card_title(const char *icon, const char *t, float xr, float y) { /* a card's name in gold, its icon before it */
  float tw = text_width(t, 27, 800, 0); text_draw(t, XT(xr), y, 27, 800, GOLDL, 0, 600, AL()); if (icon) icon_draw(icon, R ? xr - tw - 40 : SB_W - xr + tw + 10, y + 2, 30, GOLD); }
static void key_cap(const char *k, float x, float y, float *w) { float tw = text_width(k, 18, 700, 0) + 22; gfx_rrect_v(x, y, tw, 30, 7, RGB(58, 44, 24), RGB(26, 18, 10)); gfx_ring(x, y, tw, 30, 7, 1.2f, GOLD_A(190)); text_draw(k, x + tw / 2, y + (30 - text_line_height(18)) / 2, 18, 700, GOLDL, 0, 0, ALIGN_CENTER); *w = tw; }
static void keys_hint(const char *const *parts, int n, float y) { /* the keys' hint with drawn keys (the after-film design): key, words, · ... centred */
  float tot = 0, w; for (int i = 0; i < n; i++) tot += (i % 2 ? text_width(parts[i], 20, 500, 0) + 14 : text_width(parts[i], 18, 700, 0) + 22 + 8) + (i % 2 && i + 1 < n ? 24 : 0);
  float x = R ? (SB_W + tot) / 2 : (SB_W - tot) / 2;
  for (int i = 0; i < n; i++) { if (i % 2 == 0) { float kw = text_width(parts[i], 18, 700, 0) + 22; key_cap(parts[i], R ? x - kw : x, y, &w); x += R ? -(w + 8) : w + 8; }
    else { float tw = text_width(parts[i], 20, 500, 0); text_draw(parts[i], XT(R ? x : SB_W - x), y + 4, 20, 500, WHITE_A(215), 0, 0, AL()); x += R ? -(tw + 14) : tw + 14; if (i + 1 < n) { text_draw("\u00b7", R ? x - 6 : x + 6, y + 4, 20, 700, GOLD_A(200), 0, 0, ALIGN_CENTER); x += R ? -24 : 24; } } } }

/* a title's country, as its original language says it (TMDB's), for the map and the seal */
typedef struct { const char *lang, *cc, *name; float lon, lat; } Land;
static const Land LANDS[] = {
  { "en", "US", "United States", -98, 39 }, { "ja", "JP", "Japan", 138, 36 }, { "ko", "KR", "Korea", 128, 36 }, { "tr", "TR", "Turkey", 35, 39 },
  { "ar", "EG", "Egypt", 30, 27 }, { "es", "ES", "Spain", -4, 40 }, { "hi", "IN", "India", 79, 22 }, { "fr", "FR", "France", 2, 46 },
  { "de", "DE", "Germany", 10, 51 }, { "it", "IT", "Italy", 12, 42 }, { "zh", "CN", "China", 104, 35 }, { "cn", "HK", "Hong Kong", 114, 22 },
  { "ru", "RU", "Russia", 60, 58 }, { "pt", "BR", "Brazil", -52, -10 }, { "th", "TH", "Thailand", 101, 15 }, { "fa", "IR", "Iran", 53, 32 },
  { "sv", "SE", "Sweden", 16, 62 }, { "da", "DK", "Denmark", 10, 56 }, { "no", "NO", "Norway", 9, 61 }, { "pl", "PL", "Poland", 19, 52 },
  { "id", "ID", "Indonesia", 117, -2 }, { "ta", "IN", "India", 79, 22 }, { "te", "IN", "India", 79, 22 }, { "ml", "IN", "India", 79, 22 }, { "tl", "PH", "Philippines", 122, 12 } };
static const Land *land_of(const char *imdb) { const char *l = tmdb_orig_lang(imdb); if (!l || !*l) return NULL; for (size_t i = 0; i < sizeof LANDS / sizeof LANDS[0]; i++) if (!strcmp(LANDS[i].lang, l)) return &LANDS[i]; return NULL; }
static double iso_time(const char *s) { struct tm t; memset(&t, 0, sizeof t); if (!s || sscanf(s, "%d-%d-%dT%d:%d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec) < 3) return 0; t.tm_year -= 1900; t.tm_mon -= 1; return (double)timegm(&t); }
static const char *MONTHS[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static double lib_when(const cJSON *e) { const cJSON *st = js_obj(e, "state"); double t = iso_time(js_str(st, "lastWatched", "")); if (!t) t = iso_time(js_str(e, "_mtime", "")); return t; }
static int lib_seen(const cJSON *e) { const cJSON *st = js_obj(e, "state"); return js_num(st, "timesWatched", 0) > 0 || js_num(st, "overallTimeWatched", 0) > 5 * 60000.0; }

/* ======================= Your cinema harvest ======================= */
#define HG_MAX 12
static struct {
  int year, ready, films, eps, nG, nL, shareAt; double hours, prevHours, builtAt, shotAt; char shot[600], url[300];
  char gName[HG_MAX][64], gArt[HG_MAX][512]; int gN[HG_MAX]; int total;
  struct { const Land *l; char poster[512]; int n; } L[12]; char odd[200];
  char starWorks[5][300]; int starTid, starAsked, nWorks; int zone, btn;
} H;
static void star_works_cb(int st, const unsigned char *b, size_t len, void *ud) {
  if ((int)(intptr_t)ud != H.starTid) return; cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *c; H.nWorks = 0; double best[5] = { 0 };
  cJSON_ArrayForEach(c, cJSON_GetObjectItem(d, "cast")) { const char *pp = cJSON_GetStringValue(cJSON_GetObjectItem(c, "poster_path")); double pop = cJSON_GetNumberValue(cJSON_GetObjectItem(c, "popularity")); if (!pp) continue;
    const char *mt = js_str(c, "media_type", ""), *ch = js_str(c, "character", ""); if (strcmp(mt, "movie") && strcmp(mt, "tv")) continue; if (strstr(ch, "Self") || strstr(ch, "self") || strstr(ch, "Himself") || strstr(ch, "Herself") || strstr(ch, "Host")) continue; /* (Majid 381: films and series only) */
    { int bad = 0; const cJSON *g; cJSON_ArrayForEach(g, cJSON_GetObjectItem(c, "genre_ids")) { int gi = (int)cJSON_GetNumberValue(g); bad |= gi == 10767 || gi == 10763 || gi == 10764 || gi == 99; } if (bad) continue; } /* (no talk show, news, reality or documentary) */
    int at = H.nWorks < 5 ? H.nWorks : -1; for (int i = 0; i < 5 && at < 0; i++) if (pop > best[i]) at = i; if (at < 0) continue; if (H.nWorks < 5) H.nWorks++;
    for (int i = 4; i > at; i--) { best[i] = best[i - 1]; memcpy(H.starWorks[i], H.starWorks[i - 1], sizeof H.starWorks[0]); }
    best[at] = pop; snprintf(H.starWorks[at], sizeof H.starWorks[0], "https://image.tmdb.org/t/p/w185%s", pp); }
  cJSON_Delete(d); }
static void harvest_build(void) { /* the period's numbers from the account's library (hours, films) and this TV's play log (episodes) */
  time_t now = time(NULL); struct tm lt; localtime_r(&now, &lt); struct tm a = lt, b = lt; a.tm_mday = 1; a.tm_hour = a.tm_min = a.tm_sec = 0; if (H.year) a.tm_mon = 0;
  b = a; if (H.year) b.tm_year--; else b.tm_mon--; double from = (double)mktime(&a), pfrom = (double)mktime(&b);
  H.films = H.eps = 0; H.hours = H.prevHours = 0; H.nG = 0; H.nL = 0; H.total = 0; H.odd[0] = 0; int pending = 0;
  const cJSON *e; cJSON_ArrayForEach(e, store_node("lib")) { if (!e->string || strncmp(e->string, "tt", 2) || !lib_seen(e)) continue; double t = lib_when(e); const cJSON *st = js_obj(e, "state"); double hrs = js_num(st, "overallTimeWatched", 0) / 3.6e6;
    if (t >= pfrom && t < from) { H.prevHours += hrs; continue; } if (t < from) continue;
    const char *ty = !strcmp(js_str(e, "type", "movie"), "series") ? "series" : "movie"; H.hours += hrs; if (*ty == 'm') H.films++;
    const TmdbLoc *L = tmdb_loc(ty, e->string, 1); if (!L) pending = 1;
    for (int g = 0; L && g < L->ngenres && g < 2; g++) { const char *gn = L->genres[g]; if (!gn || !*gn) continue; int k = 0; while (k < H.nG && strcmp(H.gName[k], gn)) k++;
      if (k == H.nG && H.nG < HG_MAX) { snprintf(H.gName[k], sizeof H.gName[0], "%s", gn); H.gN[k] = 0; snprintf(H.gArt[k], sizeof H.gArt[0], "%s", js_str(e, "background", js_str(e, "poster", ""))); H.nG++; }
      if (k < H.nG) { H.gN[k] += g ? 1 : 2; H.total += g ? 1 : 2; } }
    const Land *l = land_of(e->string); if (!l && !tmdb_orig_lang(e->string)) pending = 1;
    if (l) { int k = 0; while (k < H.nL && H.L[k].l != l) k++; if (k == H.nL && H.nL < 12) { H.L[k].l = l; H.L[k].n = 0; snprintf(H.L[k].poster, sizeof H.L[k].poster, "%s", js_str(e, "poster", "")); H.nL++; } if (k < H.nL) H.L[k].n++; } }
  for (int i = 1; i < H.nG; i++) for (int k = i; k > 0 && H.gN[k] > H.gN[k - 1]; k--) { char n[64], a2[512]; int c = H.gN[k]; memcpy(n, H.gName[k], 64); memcpy(a2, H.gArt[k], 512); memcpy(H.gName[k], H.gName[k - 1], 64); memcpy(H.gArt[k], H.gArt[k - 1], 512); H.gN[k] = H.gN[k - 1]; memcpy(H.gName[k - 1], n, 64); memcpy(H.gArt[k - 1], a2, 512); H.gN[k - 1] = c; }
  if (H.nL > 1) { int r = 0; for (int i = 1; i < H.nL; i++) if (H.L[i].n < H.L[r].n) r = i; /* (the rarest country: its title) */
    cJSON_ArrayForEach(e, store_node("lib")) { if (!e->string || strncmp(e->string, "tt", 2) || !lib_seen(e) || lib_when(e) < from) continue; if (land_of(e->string) == H.L[r].l) { snprintf(H.odd, sizeof H.odd, "%s", js_str(e, "name", "")); break; } } }
  const cJSON *s; cJSON_ArrayForEach(s, store_node("tasteStarts")) { double t = s->string ? atof(s->string) : 0; if (t < from) continue; const cJSON *id0 = cJSON_GetArrayItem(s, 0); cJSON *li = cJSON_IsString(id0) ? lib_get(id0->valuestring) : NULL;
    if (!li || strcmp(js_str(li, "type", ""), "series")) continue; H.eps++;
    const Land *l = land_of(id0->valuestring); if (!l && !tmdb_orig_lang(id0->valuestring)) pending = 1; /* (Majid 382: a series' episodes count its country too) */
    if (l) { int k = 0; while (k < H.nL && H.L[k].l != l) k++; if (k == H.nL && H.nL < 12) { H.L[k].l = l; H.L[k].n = 0; snprintf(H.L[k].poster, sizeof H.L[k].poster, "%s", js_str(li, "poster", "")); H.nL++; } if (k < H.nL) H.L[k].n++; } }
  if (nstars() && S.st.s[0].tid != H.starTid) { H.starTid = S.st.s[0].tid; H.nWorks = 0; char p[80]; snprintf(p, sizeof p, "/person/%d/combined_credits", H.starTid); tmdb_request(p, star_works_cb, (void *)(intptr_t)H.starTid); }
  H.ready = !pending; H.builtAt = app_now();
  fprintf(stderr, "[cinema] harvest (%s): %.0f hours, %d films, %d episodes, %d genres, %d countries%s\n", H.year ? "year" : "month", H.hours, H.films, H.eps, H.nG, H.nL, pending ? " (TMDB still asked)" : ""); }
static void harvest_open(void) { H.btn = 0; H.zone = 0; H.shotAt = 0; harvest_build(); H.shareAt = 0; C.mode = M_HARVEST; fprintf(stderr, "[cinema] now: harvest\n"); }
static const uint32_t GCOL[5] = { RGB(233, 199, 132), RGB(163, 38, 58), RGB(45, 143, 138), RGB(224, 138, 44), RGB(122, 75, 176) };
static void donut(float cx, float cy, float r, float th) { /* the taste by genre: a glowing ring of the first five and the rest */
  glow_at(cx, cy, r * 1.5f, r * 1.5f, GOLD_A(60)); float tot = (float)(H.total ? H.total : 1), acc = 0; int seg = 0; float segEnd = H.nG ? H.gN[0] / tot : 1;
  for (int d = 0; d < 360; d += 2) { float f = d / 360.0f; while (seg < 5 && seg < H.nG && f > segEnd) { seg++; acc = segEnd; segEnd = seg < H.nG && seg < 5 ? acc + H.gN[seg] / tot : 1; }
    float an = -1.5708f + f * 6.2832f; uint32_t c = !H.nG ? GOLD_A(60) : seg < 5 && seg < H.nG ? GCOL[seg] : RGB(110, 100, 90); gfx_circle(cx + cosf(an) * r * (R ? -1 : 1), cy + sinf(an) * r, th / 2, c); }
  gfx_ring(cx - r + th, cy - r + th, 2 * (r - th), 2 * (r - th), r - th, 2, GOLD_A(170)); }
static void harvest_shot(void) { /* the page as a picture (the TV's own screen), for the phone on the home network */
  if (!H.ready || H.shotAt || app_now() - C.modeAt < 2.5) return; H.shotAt = app_now(); snprintf(H.shot, sizeof H.shot, "%s/cinema-harvest.png", plat_data_dir());
  int vp[4]; glGetIntegerv(GL_VIEWPORT, vp); int w = vp[2], h = vp[3]; unsigned char *px = malloc((size_t)w * h * 4), *fl = malloc((size_t)w * h * 4); if (!px || !fl) { free(px); free(fl); return; }
  glReadPixels(vp[0], vp[1], w, h, GL_RGBA, GL_UNSIGNED_BYTE, px); for (int y = 0; y < h; y++) memcpy(fl + (size_t)y * w * 4, px + (size_t)(h - 1 - y) * w * 4, (size_t)w * 4); for (size_t i = 3; i < (size_t)w * h * 4; i += 4) fl[i] = 255;
  int ok = stbi_write_png(H.shot, w, h, 4, fl, w * 4); free(px); free(fl); if (ok) { httpd_set_share(H.shot); httpd_url("/harvest.png", H.url, sizeof H.url); } fprintf(stderr, "[cinema] harvest picture: %s\n", ok ? "ready for the phone" : "not written"); }
static void harvest_draw(void) {
  if (app_now() - H.builtAt > 2 && !H.ready) harvest_build();
  velvet_cover(); beam(R ? 1600 : SB_W - 1600, 70, 420, 700, 60); page_ground();
  { char sub[200]; time_t now = time(NULL); struct tm lt; localtime_r(&now, &lt); const Profile *pf = profiles_get(profiles_active());
    text_draw(T("Your cinema harvest"), XT(1840), 182, 62, 900, GOLDL, 0, 1000, AL());
    if (H.year) snprintf(sub, sizeof sub, "%d  \u00b7  %s \u00ab%s\u00bb", lt.tm_year + 1900, T("Profile"), pf ? pf->name : ""); else snprintf(sub, sizeof sub, "%s %d  \u00b7  %s \u00ab%s\u00bb", T(MONTHS[lt.tm_mon]), lt.tm_year + 1900, T("Profile"), pf ? pf->name : "");
    float sw = text_width(sub, 26, 500, 0); text_draw(sub, XT(1840), 268, 26, 500, WHITE_A(215), 0, 1000, AL()); pic("laurel-raw.png", R ? 1840 - sw - 44 : SB_W - 1840 + sw + 8, 266, 38, 38, 0, 0, 1, 1); }
  /* the month / the year */
  { float x = X(81, 320); gfx_rrect(x, 200, 320, 60, 30, INK_A(200)); gfx_ring(x, 200, 320, 60, 30, 1.5f, GOLD_A(140)); for (int k = 0; k < 2; k++) { int on = H.year == k; float bx = R ? x + 320 - 5 - 150 - k * 160 : x + 5 + k * 160;
      if (on) { gfx_rrect_v(bx, 205, 150, 50, 25, CREAM_HI, CREAM_LO); gfx_shadow(bx, 209, 150, 50, 25, 18, GOLD_A(90)); } text_draw(T(k ? "Year" : "Month"), bx + 75, 205 + (50 - text_line_height(26)) / 2, 26, on ? 900 : 600, on ? INK_BTN : WHITE_A(230), 0, 0, ALIGN_CENTER); }
    if (H.zone == 0) focus_at(x, 200, 320, 60, 30); }
  /* the taste (the tall card) */
  { float x = X(1272, 568), y = 326; card_box(x, y, 568, 600, 1); float xr = 1840 - 32; { const char *tt = T(H.year ? "Your taste this year" : "Your taste this month"); text_draw(tt, XT(xr) + 2, y + 30, 28, 900, BLACK_A(200), 0, 600, AL()); text_draw(tt, XT(xr), y + 28, 28, 900, RGB(255, 236, 190), 0, 600, AL()); } /* (Majid 384: clearer) */
    float cx = x + 284, cy = y + 232; donut(cx, cy, 128, 30);
    if (H.nG) { char pc[16]; snprintf(pc, sizeof pc, "%d%%", H.gN[0] * 100 / (H.total ? H.total : 1)); text_draw(pc, cx, cy - 52, 64, 900, GOLDL, 0, 0, ALIGN_CENTER); text_draw(H.gName[0], cx, cy + 22, 28, 800, WHITE_A(240), 0, 220, ALIGN_CENTER); }
    else text_draw(T(H.year ? "Watch a little this year" : "Watch a little this month"), cx, cy - 16, 24, 600, GOLDL_A(220), 0, 220, ALIGN_CENTER);
    for (int k = 0; k < 2 && k < H.nG; k++) { float by = y + 406 + k * 62, bw = k ? 438 : 508, bx = R ? x + 568 - 30 - bw : x + 30; gfx_rrect(bx, by, bw, 50, 12, INK_A(180)); gfx_ring(bx, by, bw, 50, 12, k ? 1.5f : 2.5f, k ? GCOL[1] : GOLDL_A(240));
      if (H.gArt[k][0]) { GLuint t = img_get_shaped(H.gArt[k], 80, 44, 8, 1); if (t) gfx_image(t, R ? bx + bw - 86 : bx + 6, by + 3, 80, 44, 0, WHITE_A(255), 0, 0, 1, 1); }
      char pc[16]; snprintf(pc, sizeof pc, "%d%%", H.gN[k] * 100 / (H.total ? H.total : 1)); text_draw(H.gName[k], R ? bx + bw - 100 : bx + 100, by + (50 - text_line_height(23)) / 2, 23, 700, WHITE_A(240), 0, bw - 200, AL()); text_draw(pc, R ? bx + 16 : bx + bw - 16, by + (50 - text_line_height(23)) / 2, 23, 900, GOLDL, 0, 0, R ? ALIGN_LEFT : ALIGN_RIGHT); }
    { float cw = (568 - 64 - 32) / 3.0f; for (int k = 2; k < 5; k++) { float xx = R ? x + 568 - 32 - (k - 2) * (cw + 16) - cw : x + 32 + (k - 2) * (cw + 16); char t[96]; int more = k == 4;
        int n = more ? 0 : (k < H.nG ? H.gN[k] : 0); if (more) for (int j = 4; j < H.nG; j++) n += H.gN[j]; if ((!more && k >= H.nG) || (more && !n)) continue;
        snprintf(t, sizeof t, "%s %d%%", more ? T("Others") : H.gName[k], n * 100 / (H.total ? H.total : 1)); text_draw(t, R ? xx + cw : xx, y + 534, 21, 700, WHITE_A(225), 0, cw, AL()); gfx_rrect(xx, y + 572, cw, 5, 2.5f, more ? RGB(120, 110, 100) : GCOL[k]); } } }
  /* the hours, the reel of the design */
  { float x = X(676, 564), y = 326; card_box(x, y, 564, 282, 0); card_title("st_clock", T("Watching hours"), 1240 - 30, y + 26);
    pic("reel-raw.png", R ? x + 8 : x + 564 - 238, y + 44, 230, 210, 0, 0, 1, 1);
    char hs[16]; snprintf(hs, sizeof hs, "%.0f", H.hours); float hw = text_width(hs, 130, 900, 0); text_draw(hs, XT(1240 - 30), y + 62, 130, 900, GOLDL, 0, 0, AL()); text_draw(count_noun((int)(H.hours + 0.5), "hour", "hours", "\u0633\u0627\u0639\u0629", "\u0633\u0627\u0639\u062a\u064a\u0646", "\u0633\u0627\u0639\u0627\u062a", "\u0633\u0627\u0639\u0629"), XT(1240 - 30 - hw - 16), y + 132, 44, 800, GOLDL, 0, 0, AL());
    if (H.prevHours > 0.5) { double d = H.hours - H.prevHours; char cmp[160]; { int dn = (int)(fabs(d) + 0.5); char n[64]; snprintf(n, sizeof n, "%s", count_words(dn, "hour", "hours", "\u0633\u0627\u0639\u0629", "\u0633\u0627\u0639\u062a\u064a\u0646", "\u0633\u0627\u0639\u0627\u062a", "\u0633\u0627\u0639\u0629")); snprintf(cmp, sizeof cmp, "%s", T1(d >= 0 ? (H.year ? "{n} more than the year before" : "{n} more than the month before") : (H.year ? "{n} less than the year before" : "{n} less than the month before"), "n", n)); }
      text_draw(cmp, XT(1240 - 30), y + 232, 20, 600, d >= 0 ? RGB(127, 212, 146) : RGB(230, 120, 110), 0, 480, AL()); } }
  /* what was watched, between the design's film strips */
  { float x = X(80, 568), y = 326; card_box(x, y, 568, 256, 0);
    gfx_clip_push(x + 2, y + 2, 564, 252); pic("strip-a.png", x - 40, y - 30, 190, 300, 0, 0, 1, 1); pic("strip-b.png", x + 568 - 150, y - 30, 190, 300, 0, 0, 1, 1); gfx_clip_pop(); /* (his strip at the card's two sides, clear of the numbers) */
    card_title("tmo_film", T("Watched"), 648 - 150, y + 22);
    char a[16], b[16]; snprintf(a, sizeof a, "%d", H.films); snprintf(b, sizeof b, "%d", H.eps); float c1 = R ? x + 568 - 230 : x + 230, c2 = R ? x + 568 - 376 : x + 376;
    text_draw(a, c1, y + 70, 104, 900, GOLDL, 0, 0, ALIGN_CENTER); text_draw(count_noun(H.films, "film", "films", "\u0641\u064a\u0644\u0645", "\u0641\u064a\u0644\u0645\u064a\u0646", "\u0623\u0641\u0644\u0627\u0645", "\u0641\u064a\u0644\u0645"), c1, y + 186, 30, 800, WHITE_A(240), 0, 0, ALIGN_CENTER);
    gfx_rect((c1 + c2) / 2, y + 84, 2, 120, GOLD_A(130));
    text_draw(b, c2, y + 70, 104, 900, GOLDL, 0, 0, ALIGN_CENTER); text_draw(count_noun(H.eps, "episode", "episodes", "\u062d\u0644\u0642\u0629", "\u062d\u0644\u0642\u062a\u064a\u0646", "\u062d\u0644\u0642\u0627\u062a", "\u062d\u0644\u0642\u0629"), c2, y + 186, 30, 800, WHITE_A(240), 0, 0, ALIGN_CENTER); }
  /* the countries, on the design's gold map */
  { float x = X(80, 568), y = 608; card_box(x, y, 568, 318, 0); char t[96]; snprintf(t, sizeof t, "%s %d", T("Countries you visited"), H.nL); card_title("story_map", t, 648 - 30, y + 22);
    float mx = x + 30, my = y + 66, mw = 494, mh = 206; pic("map-raw.png", mx - 6, my - 4, mw + 12, mh + 8, 0, 0, 1, 1); glow_at(mx + mw * 0.55f, my + mh * 0.4f, mw * 0.5f, mh * 0.6f, GOLD_A(26));
    float px[12], py[12], box[24][4]; int nb = 0;
    for (int i = 0; i < H.nL; i++) { px[i] = mx + (H.L[i].l->lon + 170) / 360 * mw; py[i] = my + (80 - H.L[i].l->lat) / 140 * mh; }
    for (int i = 1; i < H.nL; i++) for (int s = 1; s < 24; s++) { float f = s / 24.0f, ax = px[i - 1] + (px[i] - px[i - 1]) * f, ay = py[i - 1] + (py[i] - py[i - 1]) * f - sinf(f * 3.1416f) * 30; gfx_circle(ax, ay, 1.6f, GOLDL_A(200)); } /* (a glowing arc from each to the next) */
    for (int i = 0; i < H.nL; i++) { gfx_circle(px[i], py[i], 4, RGBA(255, 244, 212, 255)); glow_at(px[i], py[i], 12, 12, GOLDL_A(120));
      float fx = px[i] - 17, fy = py[i] - 34; image_at(flag_url(H.L[i].l->cc), fx, fy, 34, 23, WHITE_A(255)); gfx_ring(fx, fy, 34, 23, 3, 1, GOLD_A(220)); box[nb][0] = fx; box[nb][1] = fy; box[nb][2] = 34; box[nb][3] = 23; nb++; }
    for (int i = 0; i < H.nL; i++) { /* each name where it covers no flag nor another name: under its flag, else above, else beside */
      const char *nm = T(H.L[i].l->name); float tw = text_width(nm, 15, 700, 0), th = 20, cand[3][2] = { { px[i] - tw / 2, py[i] + 6 }, { px[i] - tw / 2, py[i] - 58 }, { px[i] + 20, py[i] - 30 } }; int pick2 = 0;
      for (int c = 0; c < 3; c++) { int hit = 0; for (int k = 0; k < nb && !hit; k++) hit = cand[c][0] < box[k][0] + box[k][2] && cand[c][0] + tw > box[k][0] && cand[c][1] < box[k][1] + box[k][3] && cand[c][1] + th > box[k][1]; if (!hit) { pick2 = c; break; } }
      text_draw(nm, cand[pick2][0], cand[pick2][1], 15, 700, WHITE_A(240), 0, 0, ALIGN_LEFT); if (nb < 24) { box[nb][0] = cand[pick2][0]; box[nb][1] = cand[pick2][1]; box[nb][2] = tw; box[nb][3] = th; nb++; } }
    if (H.odd[0]) { char o[260]; snprintf(o, sizeof o, "%s %s", T("Most unusual pick:"), H.odd); text_draw(o, XT(648 - 30), y + 276, 20, 500, WHITE_A(215), 0, 500, AL()); } }
  /* the first star, the design's glowing gold frame round the real face */
  { float x = X(676, 564), y = 638; card_box(x, y, 564, 288, 0); glow_at(R ? x + 150 : x + 414, y + 170, 220, 160, RGBA(120, 22, 30, 140)); card_title("g_star", T("Your first star"), 1240 - 30, y + 22);
    float fcx = R ? x + 150 : x + 564 - 150, fcy = y + 158; glow_at(fcx, fcy, 150, 150, GOLD_A(90));
    if (nstars()) { const char *img = S.st.s[0].img; char big2[512]; const char *w = strstr(img, "/t/p/w185/"); if (w) { snprintf(big2, sizeof big2, "%.*s/t/p/h632/%s", (int)(w - img), img, w + 10); img = big2; }
      GLuint t = img[0] ? img_get_shaped(img, 154, 154, 77, 2) : 0; if (t) gfx_image(t, fcx - 77, fcy - 77, 154, 154, 0, WHITE_A(255), 0, 0, 1, 1); /* (the face inside his frame's opening) */
      text_fit(star_name(0), XT(1240 - 30), y + 76, 248, 38, 26, 900, WHITE_A(250), AL(), 2); /* (the whole name, beside the frame, never under it) */ char nw[96]; { int wn = S.st.s[0].n; if (ar_ui()) snprintf(nw, sizeof nw, "%s \u0634\u0627\u0647\u062f\u062a\u0647%s \u0644\u0647", count_words(wn, "", "", "\u0639\u0645\u0644", "\u0639\u0645\u0644\u064a\u0646", "\u0623\u0639\u0645\u0627\u0644", "\u0639\u0645\u0644"), wn >= 3 && wn <= 10 ? "\u0627" : ""); else { char n[16]; snprintf(n, sizeof n, "%d", wn); snprintf(nw, sizeof nw, "%s", T1("{n} of their works you watched", "n", n)); } }
      text_draw(nw, XT(1240 - 30), y + 146, 22, 500, WHITE_A(200), 0, 248, AL());
      for (int i = 0; i < H.nWorks && i < 4; i++) { float wx = R ? x + 564 - 20 - (i + 1) * 58 : x + 20 + i * 58; GLuint pt = img_get_shaped(H.starWorks[i], 52, 78, 6, 1); if (pt) gfx_image(pt, wx, y + 192, 52, 78, 0, WHITE_A(255), 0, 0, 1, 1); } }
    else text_draw(T("Your stars show here after you watch"), XT(1240 - 30), y + 100, 24, 600, GOLDL_A(220), 0, 300, AL());
    pic("star-frame-raw.png", fcx - 130, fcy - 130, 260, 260, 0, 0, 1, 1); }
  /* share it, the whole year */
  { const char *b0 = T("Share your harvest"), *b1 = T("The whole year"); float w0 = text_width(b0, 27, 800, 0) + 70, w1 = text_width(b1, 27, 800, 0) + 70, x0 = R ? 1840 - w0 : SB_W - 1840, x1 = R ? 1840 - w0 - 18 - w1 : SB_W - 1840 + w0 + 18;
    gfx_shadow(x0, 966, w0, 62, 31, 26, GOLD_A(110)); gfx_rrect_v(x0, 960, w0, 62, 31, CREAM_HI, CREAM_LO); gfx_ring(x0, 960, w0, 62, 31, 1.5f, GOLD_A(220)); text_draw(b0, x0 + w0 / 2, 960 + (62 - text_line_height(27)) / 2, 27, 900, INK_BTN, 0, 0, ALIGN_CENTER);
    gfx_rrect_v(x1, 960, w1, 62, 31, RGBA(44, 34, 20, 230), RGBA(14, 10, 7, 240)); gfx_ring(x1, 960, w1, 62, 31, 1.5f, GOLD_A(150)); text_draw(b1, x1 + w1 / 2, 960 + (62 - text_line_height(27)) / 2, 27, 800, WHITE_A(240), 0, 0, ALIGN_CENTER);
    if (H.zone == 1) focus_at(H.btn ? x1 : x0, 960, H.btn ? w1 : w0, 62, 31); }
  /* the phone's code: the page's picture from this TV, on the home network */
  { float x = X(81, 440); card_box(x, 944, 440, 92, 0); text_draw_wrapped(T("Scan with your phone and the picture comes ready"), R ? x + 440 - 22 : x + 22, 956, 270, 2, 20, 600, WHITE_A(235), 0, AL(), 28); /* (Majid 384: a roomier card) */
    if (H.url[0]) { float qx = R ? x + 16 : x + 440 - 88; gfx_rrect(qx - 3, 951, 78, 78, 6, WHITE_A(255)); qr_draw(H.url, qx, 954, 72, 4, 2); } else text_draw("\u2026", R ? x + 52 : x + 388, 975, 30, 700, GOLD, 0, 0, ALIGN_CENTER);
    icon_draw("g_phone", R ? x + 110 : x + 440 - 142, 978, 32, GOLD); }
  harvest_shot();
}
static int harvest_key(int k) {
  if (k == K_BACK) { C.mode = M_LOBBY; C.zone = 1; fprintf(stderr, "[cinema] now: lobby\n"); return 1; }
  if (k == K_UP) { if (H.zone == 1) H.zone = 0; else { C.sub = 1; C.subIdx = sub_current(); } sound_focus(); return 1; }
  if (k == K_DOWN) { H.zone = 1; sound_focus(); return 1; }
  if (H.zone == 0) { if (k == K_LEFT || k == K_RIGHT || k == K_OK) { H.year = !H.year; H.shotAt = 0; H.url[0] = 0; harvest_build(); sound_play(SND_TAB); } return 1; }
  if (k == K_RIGHT && H.btn == 0) { H.btn = 1; sound_focus(); return 1; } if (k == K_LEFT && H.btn == 1) { H.btn = 0; sound_focus(); return 1; }
  if (k == K_OK) { sound_play(SND_TAB); if (H.btn == 1) { H.year = 1; H.shotAt = 0; H.url[0] = 0; harvest_build(); } else { H.shotAt = 0; toast(T("Scan the code with your phone on the same home network"), 3000, NULL); } fprintf(stderr, "[cinema] harvest: %s\n", H.btn ? "the whole year" : "share"); }
  return 1; }

/* ======================= Guess the scene ======================= */
#define GQ_POOL 60
typedef struct { int tid, tv, year, rank; char name[160], back[80], scene[80], genre[8]; } GEnt;
static struct { GEnt e[GQ_POOL]; int n, lists, asked; int q, order[10], opt[4], answer, sel, zone, help, used[3], hidden[2], picked, right, score, pts, started; double qAt, shownAt, extra; char hint[200]; } G;
static int gq_take(const cJSON *r, int tv, int rank) { /* a title for the game: a picture, a name in the page's language (Arabic letters on the Arabic page), no cartoon, talk, reality or news show */
  if (G.n >= GQ_POOL) return 0; const char *bp = cJSON_GetStringValue(cJSON_GetObjectItem(r, "backdrop_path")), *nm = cJSON_GetStringValue(cJSON_GetObjectItem(r, tv ? "name" : "title"));
  int id = (int)cJSON_GetNumberValue(cJSON_GetObjectItem(r, "id")), dup = 0; if (!bp || !nm || !*nm || id <= 0 || (ar_ui() && !has_ar(nm))) return 0;
  const cJSON *g; cJSON_ArrayForEach(g, cJSON_GetObjectItem(r, "genre_ids")) { int gi = (int)cJSON_GetNumberValue(g); if (gi == 16 || gi == 10762 || gi == 10767 || gi == 10764 || gi == 10763 || gi == 99) return 0; }
  for (int i = 0; i < G.n && !dup; i++) dup = G.e[i].tid == id && G.e[i].tv == tv; if (dup) return 0;
  GEnt *e = &G.e[G.n]; memset(e, 0, sizeof *e); e->tid = id; e->tv = tv; e->rank = rank; snprintf(e->name, sizeof e->name, "%s", nm); snprintf(e->back, sizeof e->back, "%s", bp);
  const char *dt = cJSON_GetStringValue(cJSON_GetObjectItem(r, tv ? "first_air_date" : "release_date")); if (dt) e->year = atoi(dt); G.n++; return 1; }
static void gq_find_cb(int st, const unsigned char *b, size_t len, void *ud) { /* a title watched: TMDB's record of it, first in the game (easy) */
  cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *r = cJSON_GetArrayItem(cJSON_GetObjectItem(d, "movie_results"), 0); int tv = 0;
  if (!r) { r = cJSON_GetArrayItem(cJSON_GetObjectItem(d, "tv_results"), 0); tv = 1; } if (r) gq_take(r, tv, 0); cJSON_Delete(d); G.lists--; }
static void gq_list_cb(int st, const unsigned char *b, size_t len, void *ud) {
  int tv = (int)(intptr_t)ud; cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *r;
  cJSON_ArrayForEach(r, cJSON_GetObjectItem(d, "results")) { if (G.n >= GQ_POOL) break; if (cJSON_GetNumberValue(cJSON_GetObjectItem(r, "vote_count")) < (tv ? 800 : 3000)) continue; gq_take(r, tv, 12 + G.n); }
  cJSON_Delete(d); G.lists--; }
static void gq_scene_cb(int st, const unsigned char *b, size_t len, void *ud) { /* a real scene (Majid 382): a series' episode still; a film's textless wide backdrop, not its cover, the best voted */
  GEnt *e = &G.e[(int)(intptr_t)ud]; cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *L = cJSON_GetObjectItem(d, "stills"); if (!cJSON_GetArraySize(L)) L = cJSON_GetObjectItem(d, "backdrops");
  const cJSON *c, *best = NULL; double bv = -1; int i = 0; cJSON_ArrayForEach(c, L) { const char *fp = js_str(c, "file_path", ""); double ar = js_num(c, "aspect_ratio", 0), v = js_num(c, "vote_average", 0) + js_num(c, "vote_count", 0) * 0.01;
    if (!*fp || ar < 1.6 || !strcmp(fp, e->back) || (cJSON_GetObjectItem(d, "backdrops") == L && i++ == 0)) continue; if (v > bv) { bv = v; best = c; } }
  snprintf(e->scene, sizeof e->scene, "%s", best ? js_str(best, "file_path", e->back) : e->back); cJSON_Delete(d); }
static void gq_fetch(void) { /* the titles watched (up to 20) and TMDB's best known films and series */
  if (G.asked) return; G.asked = 1; const char *lang = app_rtl() ? "ar" : "en-US"; char p[200]; int nw = 0; const cJSON *e;
  cJSON_ArrayForEach(e, store_node("lib")) { if (nw >= 20) break; if (!e->string || strncmp(e->string, "tt", 2) || !lib_seen(e)) continue; snprintf(p, sizeof p, "/find/%s?external_source=imdb_id&language=%s", e->string, lang); G.lists++; if (tmdb_request(p, gq_find_cb, NULL)) nw++; else G.lists--; }
  const char *L[4] = { "movie/top_rated?page=1", "movie/popular?page=1", "movie/top_rated?page=2", "tv/top_rated?page=1" };
  for (int i = 0; i < 4; i++) { snprintf(p, sizeof p, "/%s&language=%s", L[i], lang); G.lists++; if (!tmdb_request(p, gq_list_cb, (void *)(intptr_t)(i == 3))) G.lists--; } }
static const char *gq_url(const char *path, int w) { static char b[4][200]; static int k; k = (k + 1) % 4; snprintf(b[k], sizeof b[k], "https://image.tmdb.org/t/p/w%d%s", w, path); return b[k]; }
static void gq_question(void) { /* the next scene: its title and three others of the same kind, in a shuffled order */
  int a = G.order[G.q]; GEnt *e = &G.e[a]; char p[120]; if (!e->scene[0]) { if (e->tv) snprintf(p, sizeof p, "/tv/%d/season/1/episode/%d/images", e->tid, 1 + rand() % 3); else snprintf(p, sizeof p, "/movie/%d/images?include_image_language=null", e->tid); if (!tmdb_request(p, gq_scene_cb, (void *)(intptr_t)a)) snprintf(e->scene, sizeof e->scene, "%s", e->back); }
  int o[4] = { a, -1, -1, -1 }, k = 1, guard = 0; while (k < 4 && guard++ < 400) { int c = rand() % G.n; int dup = 0; for (int j = 0; j < k; j++) dup |= o[j] == c; if (dup || G.e[c].tv != e->tv) continue; o[k++] = c; }
  for (int j = 0; j < 4; j++) { int s = rand() % 4, t = o[j]; o[j] = o[s]; o[s] = t; } memcpy(G.opt, o, sizeof o); for (int j = 0; j < 4; j++) if (G.opt[j] == a) G.answer = j;
  G.sel = 0; G.zone = 0; G.picked = -1; G.hidden[0] = G.hidden[1] = -1; G.hint[0] = 0; G.extra = 0; G.qAt = app_now(); fprintf(stderr, "[cinema] guess: question %d of 10\n", G.q + 1); }
static void guess_open(void) {
  C.mode = M_GUESS; fprintf(stderr, "[cinema] now: guess\n"); gq_fetch(); G.started = 0; G.q = 0; G.right = 0; memset(G.used, 0, sizeof G.used); G.pts = atoi(store_get("cineQuizPoints", "0")); }
static void gq_start(void) { int idx[GQ_POOL]; for (int i = 0; i < G.n; i++) idx[i] = i; srand((unsigned)time(NULL)); for (int i = G.n - 1; i > 0; i--) { int j = rand() % (i + 1), t = idx[i]; idx[i] = idx[j]; idx[j] = t; }
  for (int i = 0; i < 10; i++) G.order[i] = idx[i % G.n]; G.started = 1; G.q = 0; G.right = 0; G.score = 0; memset(G.used, 0, sizeof G.used); gq_question(); }
static int gq_stars(const GEnt *e) { return e->rank < 12 ? 1 : e->rank < 36 ? 2 : 3; } /* (a title watched: easy; the best known: medium; the rest: hard) */
static float gq_left(void) { return G.picked >= 0 ? 0 : 15 + (float)G.extra - (float)(app_now() - G.qAt); }
static void gq_answer(int j) { if (G.picked >= 0) return; G.picked = j; G.shownAt = app_now(); GEnt *e = &G.e[G.order[G.q]]; int ok = j == G.answer, left = (int)fmaxf(0, 15 + (float)G.extra - (float)(app_now() - G.qAt));
  if (ok) { G.right++; int got = 100 * gq_stars(e) + 10 * left; G.score += got; G.pts += got; char b[24]; snprintf(b, sizeof b, "%d", G.pts); store_set("cineQuizPoints", b); }
  fprintf(stderr, "[cinema] guess: answered %s (%d right)\n", ok ? "right" : j < 0 ? "out of time" : "wrong", G.right); }
static void guess_draw(void) {
  velvet_cover(); beam(R ? 960 : SB_W - 960, 70, 380, 620, 40); page_ground();
  int lvl = 1 + G.pts / 500; if (lvl > 10) lvl = 10;
  { char s[120]; snprintf(s, sizeof s, "%s %d/10   |   %s %d", T("Level:"), lvl, T("Points:"), G.pts); float w = text_width(s, 22, 700, 0) + 96, x = X(120, w); /* (Majid 386: inside the TV's safe area) */ gfx_rrect(x, 140, w, 52, 26, INK_A(200)); gfx_ring(x, 140, w, 52, 26, 1.5f, GOLD_A(150)); pic("laurel-raw.png", R ? x + 8 : x + w - 46, 142, 38, 38, 0, 0, 1, 1); text_draw(s, R ? x + w - 24 : x + 24, 140 + (52 - text_line_height(22)) / 2, 22, 700, GOLDL, 0, 0, AL()); } /* (the words from the start edge, the medal at the far end: nothing over them) */
  { float x = X(243, 404); gfx_rrect(x, 206, 404, 50, 25, INK_A(200)); gfx_ring(x, 206, 404, 50, 25, 1.5f, GOLD_A(150)); for (int i = 0; i < 10; i++) { float cx = R ? x + 404 - 32 - i * 38 : x + 32 + i * 38; int done = G.started && i < G.q, now = G.started && i == G.q;
      if (done) gfx_circle(cx, 231, 13, GOLD); else if (now) { glow_at(cx, 231, 22, 22, GOLDL_A(150)); gfx_circle(cx, 231, 13, CREAM_HI); } gfx_ring(cx - 13, 218, 26, 26, 13, 2, GOLD_A(200)); if (done) icon_draw("check", cx - 9, 222, 18, INK_BTN); } }
  text_draw(T("Guess the movie scene"), XT(1672), 186, 58, 900, GOLDL, 0, 1000, AL());
  if (!G.started) { gq_fetch(); if (G.n >= 14 && !G.lists) gq_start(); else { text_draw(T("Getting the scenes ready\u2026"), SB_W / 2, 500, 32, 700, GOLDL, 0, 0, ALIGN_CENTER); return; } }
  if (G.q >= 10) { /* the round's end */
    float x = X(240, 1440); card_box(x, 323, 1440, 394, 1); char s[200]; snprintf(s, sizeof s, "%s %d / 10", T("Right answers:"), G.right); text_draw(T("The round is over"), SB_W / 2, 400, 56, 900, GOLDL, 0, 0, ALIGN_CENTER);
    text_draw(s, SB_W / 2, 490, 36, 700, WHITE_A(240), 0, 0, ALIGN_CENTER); snprintf(s, sizeof s, "+%s", count_words(G.score, "point", "points", "\u0646\u0642\u0637\u0629", "\u0646\u0642\u0637\u062a\u064a\u0646", "\u0646\u0642\u0627\u0637", "\u0646\u0642\u0637\u0629")); text_draw(s, SB_W / 2, 556, 36, 900, GOLDL, 0, 0, ALIGN_CENTER);
    text_draw(T("OK for another round \u00b7 Back leaves"), SB_W / 2, 640, 26, 500, WHITE_A(200), 0, 0, ALIGN_CENTER); return; }
  GEnt *e = &G.e[G.order[G.q]]; float left = gq_left(); if (G.picked < 0 && left <= 0) gq_answer(-1);
  if (G.picked >= 0 && app_now() - G.shownAt > 3.2) { G.q++; if (G.q < 10) gq_question(); return; }
  { char sub[160]; const char *lvT[3] = { "Easy", "Medium", "Hard" }; int st = gq_stars(e); snprintf(sub, sizeof sub, "%s %d %s 10  \u00b7  %s %s  %s", T("Question"), G.q + 1, T("of"), T("Difficulty:"), T(lvT[st - 1]), st == 1 ? "\u2605\u2606\u2606" : st == 2 ? "\u2605\u2605\u2606" : "\u2605\u2605\u2605");
    text_draw(sub, XT(1672), 268, 24, 500, WHITE_A(215), 0, 1000, AL()); }
  { float cx = R ? 1772 : SB_W - 1772, cy = 252; glow_at(cx, cy, 110, 110, GOLDL_A(100)); pic("timer-raw.png", cx - 92, cy - 92, 184, 184, 0, 0, 1, 1); /* (his dial, Majid 382) */ float f = fmaxf(0, left) / (15 + (float)G.extra); for (int d = 0; d < 360; d += 3) { float an = -1.5708f + d / 360.0f * 6.2832f; gfx_circle(cx + cosf(an) * 60, cy + sinf(an) * 60, 5, d / 360.0f <= f ? GOLDL : WHITE_A(30)); }
    gfx_circle(cx, cy, 54, RGB(26, 17, 9)); char n[8]; snprintf(n, sizeof n, "%d", (int)ceilf(fmaxf(0, left))); text_draw(n, cx, cy - text_line_height(56) / 2, 56, 900, GOLDL, 0, 0, ALIGN_CENTER); }
  { float x = X(240, 1440), y = 323; gfx_shadow(x, y + 10, 1440, 394, 20, 40, GOLD_A(70)); GLuint t = e->scene[0] ? img_get_shaped(gq_url(e->scene, 1280), 1440, 394, 20, 1) : 0; if (t) gfx_image(t, x, y, 1440, 394, 0, WHITE_A(255), 0, 0, 1, 1); else ph_box(x, y, 1440, 394, 20);
    gfx_ring(x, y, 1440, 394, 20, 2.5f, GOLD_A(230)); char sc[96]; snprintf(sc, sizeof sc, "%s %d  \u00b7  %s", T("Scene"), e->rank + 1, T(e->tv ? "Which series is this scene from?" : "Which film is this scene from?")); float sw = text_width(sc, 21, 600, 0) + 36, sx = R ? x + 1440 - 20 - sw : x + 20;
    gfx_rrect(sx, y + 394 - 58, sw, 40, 20, INK_A(210)); gfx_ring(sx, y + 394 - 58, sw, 40, 20, 1.2f, GOLD_A(150)); text_draw(sc, sx + sw / 2, y + 394 - 58 + (40 - text_line_height(21)) / 2, 21, 600, WHITE_A(235), 0, 0, ALIGN_CENTER); }
  { static const char *LET[4] = { "A", "B", "C", "D" }; for (int j = 0; j < 4; j++) { float ox = X(j % 2 ? 976 : 240, 704) , oy = 758 + (j / 2) * 108; int hid = G.hidden[0] == j || G.hidden[1] == j, foc = G.zone == 0 && G.sel == j, rev = G.picked >= 0;
      ox = X(j % 2 ? 240 : 976, 704); gfx_rrect_v(ox, oy, 704, 88, 16, RGBA(48, 36, 22, 235), RGBA(14, 10, 7, 242)); uint32_t rc = rev && j == G.answer ? RGB(110, 210, 130) : rev && j == G.picked ? RGB(220, 80, 80) : foc ? GOLDL : GOLD_A(130);
      gfx_ring(ox, oy, 704, 88, 16, rev && (j == G.answer || j == G.picked) ? 3 : foc ? 3 : 1.5f, rc); if (foc && !rev) glow_at(ox + 352, oy + 44, 400, 80, GOLD_A(40));
      float lx = R ? ox + 704 - 22 - 52 : ox + 22; gfx_rrect(lx, oy + 18, 52, 52, 10, INK_A(160)); gfx_ring(lx, oy + 18, 52, 52, 10, 1.5f, GOLD_A(200)); text_draw(T(LET[j]), lx + 26, oy + 18 + (52 - text_line_height(28)) / 2, 28, 800, GOLDL, 0, 0, ALIGN_CENTER);
      if (hid) { text_draw("\u2014", R ? lx - 24 : lx + 76, oy + 22, 32, 800, WHITE_A(80), 0, 0, AL()); continue; }
      { const char *on = title_ar(G.e[G.opt[j]].name); float mw = rev ? 400 : 590; int px = 33; while (px > 22 && text_width(on, px, 800, 0) > mw) px--; /* (Majid 384: smaller before it is ever cut) */
        text_draw(on, R ? lx - 22 : lx + 74, oy + (88 - text_line_height(px)) / 2, px, 800, WHITE_A(245), 0, mw, AL()); }
      if (rev) { GLuint t = img_get_shaped(gq_url(G.e[G.opt[j]].back, 300), 180, 70, 10, 1); if (t) gfx_image(t, R ? ox + 24 : ox + 704 - 204, oy + 9, 180, 70, 0, WHITE_A(230), 0, 0, 1, 1); } } } /* (each title's picture once answered: never giving the answer away) */
  if (G.hint[0]) text_draw(G.hint, SB_W / 2, 726, 22, 700, GOLDL, 0, 1300, ALIGN_CENTER);
  /* the confirm button and the helps */
  float dyk = g_dy; offset_off(); g_dy = 0; gfx_rect(0, SB_H - 84, SB_W, 84, INK_A(200)); gfx_rect(0, SB_H - 84, SB_W, 1, GOLD_A(90));
  { const char *c = T("Confirm the answer"); float w = text_width(c, 26, 800, 0) + 70, x = R ? 1838 - w : SB_W - 1838; gfx_shadow(x, 1014, w, 56, 28, 22, GOLD_A(100)); gfx_rrect_v(x, 1008, w, 56, 28, CREAM_HI, CREAM_LO); text_draw(c, x + w / 2, 1008 + (56 - text_line_height(26)) / 2, 26, 900, INK_BTN, 0, 0, ALIGN_CENTER);
    icon_draw("wn_remote", R ? x - 44 : x + w + 14, 1022, 26, GOLD); text_draw(T("Press OK to confirm"), XT(R ? 1838 - w - 56 : 1838 - w - 56), 1022, 21, 500, WHITE_A(200), 0, 0, AL());
    if (G.zone == 1 && G.help == 0) focus_at(x, 1008, w, 56, 28); }
  { const char *hl[3] = { "Quick hint", "Extra time (+10s)", "Remove two (50:50)" }, *ic[3] = { "star", "st_clock", "check" }; float xl = R ? 82 : SB_W - 82;
    for (int i = 2; i >= 0; i--) { const char *t = T(hl[i]); float w = text_width(t, 20, 600, 0) + 70, x = R ? xl : xl - w; int off = G.used[i]; gfx_rrect(x, 1014, w, 44, 22, INK_A(off ? 120 : 200)); gfx_ring(x, 1014, w, 44, 22, 1.2f, GOLD_A(off ? 50 : 150));
      icon_draw(ic[i], R ? x + w - 38 : x + 14, 1023, 24, off ? WHITE_A(70) : GOLD); text_draw(t, R ? x + w - 46 : x + 46, 1014 + (44 - text_line_height(20)) / 2, 20, 600, off ? WHITE_A(80) : WHITE_A(235), 0, 0, AL());
      if (G.zone == 1 && G.help == i + 1) focus_at(x, 1014, w, 44, 22); xl += R ? w + 28 : -(w + 28); } /* (Majid 384: the helps further apart) */
    text_draw(T("Helps:"), R ? xl : xl, 1022, 20, 500, WHITE_A(180), 0, 0, R ? ALIGN_LEFT : ALIGN_RIGHT); }
  g_dy = dyk; offset_on();
  if (G.zone == 0) { float ox = X(G.sel % 2 ? 240 : 976, 704), oy = 758 + (G.sel / 2) * 108; focus_at(ox, oy, 704, 88, 16); }
}
static int guess_key(int k) {
  if (k == K_BACK) { C.mode = M_LOBBY; C.zone = 1; fprintf(stderr, "[cinema] now: lobby\n"); return 1; }
  if (!G.started) return 1;
  if (G.q >= 10) { if (k == K_OK) { gq_start(); sound_play(SND_TAB); } return 1; }
  if (G.picked >= 0) { if (k == K_OK) { G.q++; if (G.q < 10) gq_question(); } return 1; }
  if (G.zone == 0) {
    int c = G.sel % 2, r = G.sel / 2;
    if (k == K_RIGHT && c == 0) G.sel++; else if (k == K_LEFT && c == 1) G.sel--; else if (k == K_UP && r == 1) G.sel -= 2; else if (k == K_DOWN) { if (r == 0) G.sel += 2; else { G.zone = 1; G.help = 0; } } else if (k == K_UP) { C.sub = 1; C.subIdx = sub_current(); sound_focus(); return 1; }
    else if (k == K_OK) { if (G.hidden[0] != G.sel && G.hidden[1] != G.sel) { gq_answer(G.sel); sound_play(SND_TAB); } return 1; } else return 1;
    sound_focus(); return 1; }
  if (k == K_UP) { G.zone = 0; sound_focus(); return 1; }
  if (k == K_RIGHT && G.help < 3) { G.help++; sound_focus(); return 1; } if (k == K_LEFT && G.help > 0) { G.help--; sound_focus(); return 1; } /* (forward: the confirm button, then the hint, the time, the 50:50) */
  if (k == K_OK) { GEnt *e = &G.e[G.order[G.q]]; sound_play(SND_TAB);
    if (G.help == 0) { if (G.hidden[0] != G.sel && G.hidden[1] != G.sel) gq_answer(G.sel); }
    else if (!G.used[G.help - 1]) { G.used[G.help - 1] = 1;
      if (G.help == 1) { char y[16]; snprintf(y, sizeof y, "%d", e->year); snprintf(G.hint, sizeof G.hint, "%s %s  \u00b7  %s", T("Hint:"), T(e->tv ? "A series" : "A film"), e->year ? T1("from {year}", "year", y) : ""); }
      else if (G.help == 2) G.extra += 10;
      else { int h = 0; for (int j = 0; j < 4 && h < 2; j++) if (j != G.answer && j != G.sel) G.hidden[h++] = j; if (h < 2) for (int j = 0; j < 4 && h < 2; j++) if (j != G.answer && j != G.hidden[0]) G.hidden[h++] = j; } }
    fprintf(stderr, "[cinema] guess: help %d\n", G.help); }
  return 1; }

/* ======================= After the film ======================= */
typedef struct { Item it; char tag[96], art[300]; int kind; } ANext;
static struct { char id[24], fact[700]; const Land *land; double when; int runtime, year, tmdb, dir, cast0, genre, factAsked, factSt, zone, btn, nNext, cdOn; double openAt; char dirName[160], castNames[260], music[160]; ANext next[3]; int nextPend[3], nextTid[3]; } A;
static const cJSON *after_film(void) { const cJSON *e, *best = NULL; double bt = 0; cJSON_ArrayForEach(e, store_node("lib")) { if (!e->string || strncmp(e->string, "tt", 2) || strcmp(js_str(e, "type", ""), "movie") || !lib_seen(e)) continue; double t = lib_when(e); if (t >= bt) { bt = t; best = e; } } return best; }
static void an_ids_cb(int st, const unsigned char *b, size_t len, void *ud) { int k = (int)(intptr_t)ud; cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const char *im = cJSON_GetStringValue(cJSON_GetObjectItem(d, "imdb_id"));
  if (im && !strncmp(im, "tt", 2)) snprintf(A.next[k].it.id, sizeof A.next[k].it.id, "%s", im); cJSON_Delete(d); A.nextPend[k] = 0; }
static void an_pick(int k, const cJSON *list, const char *tag) { /* the best rated of a list (not this film, nothing watched, none twice), its IMDb id asked */
  const cJSON *c, *best = NULL; double bv = -1; cJSON_ArrayForEach(c, list) { int id = (int)cJSON_GetNumberValue(cJSON_GetObjectItem(c, "id")); const char *bp = cJSON_GetStringValue(cJSON_GetObjectItem(c, "backdrop_path")); double v = cJSON_GetNumberValue(cJSON_GetObjectItem(c, "vote_average")) * log1p(cJSON_GetNumberValue(cJSON_GetObjectItem(c, "vote_count")));
    if (id == A.tmdb || !bp || cJSON_GetNumberValue(cJSON_GetObjectItem(c, "vote_count")) < 50) continue; int dup = 0; for (int j = 0; j < 3; j++) dup |= A.nextTid[j] == id; if (dup) continue; if (v > bv) { bv = v; best = c; } }
  if (!best) return; ANext *n = &A.next[k]; memset(n, 0, sizeof *n); A.nextTid[k] = (int)cJSON_GetNumberValue(cJSON_GetObjectItem(best, "id"));
  const char *nm = cJSON_GetStringValue(cJSON_GetObjectItem(best, "title")), *bp = cJSON_GetStringValue(cJSON_GetObjectItem(best, "backdrop_path")), *pp = cJSON_GetStringValue(cJSON_GetObjectItem(best, "poster_path"));
  snprintf(n->it.name, sizeof n->it.name, "%s", nm ? nm : ""); snprintf(n->it.type, sizeof n->it.type, "movie"); snprintf(n->art, sizeof n->art, "https://image.tmdb.org/t/p/w780%s", bp); snprintf(n->it.background, sizeof n->it.background, "https://image.tmdb.org/t/p/w1280%s", bp);
  if (pp) snprintf(n->it.poster, sizeof n->it.poster, "https://image.tmdb.org/t/p/w342%s", pp); snprintf(n->tag, sizeof n->tag, "%s", tag); n->kind = k;
  char p[64]; snprintf(p, sizeof p, "/movie/%d/external_ids", A.nextTid[k]); A.nextPend[k] = 1; if (!tmdb_request(p, an_ids_cb, (void *)(intptr_t)k)) A.nextPend[k] = 0; if (A.nNext < k + 1) A.nNext = k + 1; }
static void an_list_cb(int st, const unsigned char *b, size_t len, void *ud) { int k = (int)(intptr_t)ud; cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL;
  if (k == 0) { char g[160]; snprintf(g, sizeof g, "%s", T("Because you liked it")); an_pick(0, cJSON_GetObjectItem(d, "results"), g); }
  else if (k == 1) { cJSON *crew = cJSON_GetObjectItem(d, "crew"), *dl = cJSON_CreateArray(); const cJSON *c; cJSON_ArrayForEach(c, crew) if (!strcmp(js_str(c, "job", ""), "Director")) cJSON_AddItemToArray(dl, cJSON_Duplicate(c, 1)); an_pick(1, dl, T("Same director")); cJSON_Delete(dl); }
  else an_pick(2, cJSON_GetObjectItem(d, "cast"), T("Same star"));
  cJSON_Delete(d); }
static void an_detail_cb(int st, const unsigned char *b, size_t len, void *ud) { /* its people (director, the first two of its cast, its music) and the three lists to pick from */
  cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *cr = cJSON_GetObjectItem(d, "credits"), *c; int nc = 0; A.castNames[0] = A.dirName[0] = A.music[0] = 0;
  cJSON_ArrayForEach(c, cJSON_GetObjectItem(cr, "crew")) { const char *job = js_str(c, "job", ""); if (!strcmp(job, "Director") && !A.dirName[0]) { snprintf(A.dirName, sizeof A.dirName, "%s", js_str(c, "name", "")); A.dir = (int)js_num(c, "id", 0); }
    if ((!strcmp(job, "Original Music Composer") || !strcmp(job, "Music")) && !A.music[0]) snprintf(A.music, sizeof A.music, "%s", js_str(c, "name", "")); }
  cJSON_ArrayForEach(c, cJSON_GetObjectItem(cr, "cast")) { if (nc >= 2) break; if (!nc) A.cast0 = (int)js_num(c, "id", 0); snprintf(A.castNames + strlen(A.castNames), sizeof A.castNames - strlen(A.castNames), "%s%s", nc ? (ar_ui() ? "\u060c " : ", ") : "", js_str(c, "name", "")); nc++; }
  const cJSON *g = cJSON_GetArrayItem(cJSON_GetObjectItem(d, "genres"), 0); A.genre = g ? (int)js_num(g, "id", 0) : 0; A.runtime = (int)js_num(d, "runtime", 0); A.year = atoi(js_str(d, "release_date", "0")); cJSON_Delete(d);
  const char *lang = app_rtl() ? "ar" : "en-US"; char p[240];
  if (A.genre) { snprintf(p, sizeof p, "/discover/movie?language=%s&with_genres=%d&sort_by=vote_average.desc&vote_count.gte=2000&page=1", lang, A.genre); tmdb_request(p, an_list_cb, (void *)0); }
  if (A.dir) { snprintf(p, sizeof p, "/person/%d/movie_credits?language=%s", A.dir, lang); tmdb_request(p, an_list_cb, (void *)1); }
  if (A.cast0) { snprintf(p, sizeof p, "/person/%d/movie_credits?language=%s", A.cast0, lang); tmdb_request(p, an_list_cb, (void *)2); } }
static void an_find_cb(int st, const unsigned char *b, size_t len, void *ud) { cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *m = cJSON_GetArrayItem(cJSON_GetObjectItem(d, "movie_results"), 0);
  A.tmdb = m ? (int)js_num(m, "id", 0) : 0; cJSON_Delete(d); if (!A.tmdb) return; char p[160]; snprintf(p, sizeof p, "/movie/%d?language=%s&append_to_response=credits", A.tmdb, app_rtl() ? "ar" : "en-US"); tmdb_request(p, an_detail_cb, NULL); }
static void an_fact_cb(int st, const unsigned char *b, size_t len, void *ud) { /* the AI's fact: shown only when it gave one and was sure of it (it says NONE otherwise) */
  cJSON *d = st == 200 && b ? cJSON_ParseWithLength((const char *)b, len) : NULL; const cJSON *p = cJSON_GetArrayItem(cJSON_GetObjectItem(cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(d, "candidates"), 0), "content"), "parts"), 0);
  const char *t = cJSON_GetStringValue(cJSON_GetObjectItem(p, "text")); A.fact[0] = 0;
  if (t && !strstr(t, "NONE") && strlen(t) > 20 && strlen(t) < sizeof A.fact) { snprintf(A.fact, sizeof A.fact, "%s", t); size_t l = strlen(A.fact); while (l && (A.fact[l - 1] == '\n' || A.fact[l - 1] == ' ')) A.fact[--l] = 0; }
  cJSON *facts = store_node("cineFacts") ? cJSON_Duplicate(store_node("cineFacts"), 1) : cJSON_CreateObject(); cJSON_DeleteItemFromObject(facts, A.id); cJSON_AddStringToObject(facts, A.id, A.fact); store_set_node("cineFacts", facts);
  A.factSt = 2; cJSON_Delete(d); fprintf(stderr, "[cinema] after: the fact %s\n", A.fact[0] ? "shown" : "left out (none sure)"); }
static void an_fact_ask(const cJSON *e) {
  const cJSON *kept = cJSON_GetObjectItem(store_node("cineFacts"), A.id); if (cJSON_IsString(kept)) { snprintf(A.fact, sizeof A.fact, "%s", kept->valuestring); A.factSt = 2; return; }
  char prompt[900]; snprintf(prompt, sizeof prompt, "%s \u00ab%s\u00bb (%s). %s", ar_ui() ? "\u0627\u0643\u062a\u0628 \u0645\u0639\u0644\u0648\u0645\u0629 \u0648\u0627\u062d\u062f\u0629 \u062d\u0642\u064a\u0642\u064a\u0629 \u0648\u0645\u0624\u0643\u062f\u0629 \u0639\u0646 \u0643\u0648\u0627\u0644\u064a\u0633 \u0641\u064a\u0644\u0645" : "Write one true, certain behind-the-scenes fact about the film", js_str(e, "name", ""), A.id,
    ar_ui() ? "\u0628\u062c\u0645\u0644\u0629 \u0623\u0648 \u062c\u0645\u0644\u062a\u064a\u0646 \u0628\u0627\u0644\u0639\u0631\u0628\u064a\u060c \u0628\u062f\u0648\u0646 \u0623\u064a \u062d\u0631\u0642 \u0644\u0644\u0623\u062d\u062f\u0627\u062b \u0623\u0648 \u0627\u0644\u0646\u0647\u0627\u064a\u0629. \u0625\u0630\u0627 \u0645\u0627 \u0643\u0646\u062a \u0645\u062a\u0623\u0643\u062f \u062a\u0645\u0627\u0645\u0627\u064b \u0627\u0643\u062a\u0628 NONE \u0641\u0642\u0637." : "In one or two sentences, with no spoiler of its story or ending. If you are not fully sure, write NONE only.");
  cJSON *body = cJSON_CreateObject(), *cs = cJSON_AddArrayToObject(body, "contents"), *c0 = cJSON_CreateObject(), *ps = cJSON_AddArrayToObject(c0, "parts"), *p0 = cJSON_CreateObject(); cJSON_AddStringToObject(p0, "text", prompt); cJSON_AddItemToArray(ps, p0); cJSON_AddItemToArray(cs, c0);
  cJSON *gc = cJSON_AddObjectToObject(body, "generationConfig"); cJSON_AddNumberToObject(gc, "temperature", 0.2); char *bs = cJSON_PrintUnformatted(body); cJSON_Delete(body); if (!bs) return;
  char key[128], url[300] = "", hd[220] = ""; int hasG = mtrans_key_get(key, sizeof key); if (hasG) mtrans_gemini_req(key, "gemini-2.5-flash-lite", url, sizeof url, hd, sizeof hd); memset(key, 0, sizeof key);
  A.factSt = 1; if (!ai_post("cinema", hasG ? url : NULL, hasG ? hd : NULL, bs, 30000, an_fact_cb, NULL)) A.factSt = 2; memset(hd, 0, sizeof hd); free(bs); }
static void after_open(void) {
  const cJSON *e = after_film(); if (!e) { toast(T("Your last film shows here after you watch one"), 2600, NULL); return; }
  if (strcmp(A.id, e->string)) { memset(&A, 0, sizeof A); snprintf(A.id, sizeof A.id, "%s", e->string); char p[96]; snprintf(p, sizeof p, "/find/%s?external_source=imdb_id", A.id); tmdb_request(p, an_find_cb, NULL); an_fact_ask(e); }
  A.when = lib_when(e); A.zone = 0; A.btn = 0; A.openAt = app_now(); A.cdOn = 1; C.mode = M_AFTER; fprintf(stderr, "[cinema] now: after (%s)\n", A.id); }
static void after_draw(void) {
  cJSON *e = lib_get(A.id); if (!e) { C.mode = M_LOBBY; return; } A.land = land_of(A.id);
  { offset_off(); gfx_rrect_h(0, 0, SB_W, SB_H, 0, BLACK_A(R ? 40 : 230), BLACK_A(R ? 230 : 40)); gfx_rrect_v(0, SB_H * 0.4f, SB_W, SB_H * 0.6f, 0, BLACK_A(0), BLACK_A(220)); offset_on(); } /* (the film's own picture behind, dark at the seal's side) */
  beam(R ? 350 : SB_W - 350, 60, 440, 620, 70); page_ground(); /* (the design's own beam over the seal) */
  Item it; memset(&it, 0, sizeof it); sb_fill_item(&it, e, "movie");
  /* the seal: the design's ornate rim over velvet with the real country and the day it was watched */
  { float cx = R ? 350 : SB_W - 350, cy = 380; glow_at(cx, cy, 260, 260, RGBA(240, 200, 120, 90));
    pic("seal-raw.png", cx - 200, cy - 0.437f * 454 - 0, 400, 454, 0, 0, 1, 1); /* (his seal: 400 wide, its middle at 0.437 of its height) */
    gfx_circle(cx, cy, 124, RGB(120, 96, 50)); gfx_circle(cx, cy, 119, RGB(106, 20, 36)); glow_at(cx - 30, cy - 40, 110, 110, RGBA(170, 50, 70, 130)); gfx_ring(cx - 119, cy - 119, 238, 238, 119, 3, GOLD_A(230)); /* (velvet over its plain middle) */
    char d[64] = ""; if (A.when > 0) { time_t t = (time_t)A.when; struct tm lt; localtime_r(&t, &lt); snprintf(d, sizeof d, "%d %s %d", lt.tm_mday, T(MONTHS[lt.tm_mon]), lt.tm_year + 1900); }
    text_draw(T("New stamp"), cx, cy - 92, 30, 800, GOLDL, 0, 0, ALIGN_CENTER); gfx_rrect_h(cx - 85, cy - 48, 170, 2, 1, GOLD_A(0), GOLDL_A(200)); 
    { const char *cn = A.land ? T(A.land->name) : "\u2026"; int px = 60; while (px > 36 && text_width(cn, px, 900, 0) > 236) px--; /* (the whole name: smaller, then on two lines) */
      if (text_width(cn, px, 900, 0) <= 236) text_draw(cn, cx, cy - 44 + (60 - px) / 2, px, 900, RGB(247, 223, 166), 0, 0, ALIGN_CENTER); else text_draw_wrapped(cn, cx, cy - 58, 236, 2, 36, 900, RGB(247, 223, 166), 0, ALIGN_CENTER, 42); } gfx_rrect_h(cx - 85, cy + 36, 170, 2, 1, GOLDL_A(200), GOLD_A(0)); text_draw(d, cx, cy + 46, 26, 700, GOLDL, 0, 250, ALIGN_CENTER);
    const char *pb = T("Added to your cinema passport"); float w = text_width(pb, 24, 800, 0) + 80, x = cx - w / 2; gfx_shadow(x, 646, w, 66, 33, 14, GOLD_A(40)); gfx_rrect_v(x, 640, w, 66, 33, RGB(240, 214, 152), RGB(206, 168, 96)); /* (Majid 386: a deeper gold under black words) */ gfx_ring(x, 640, w, 66, 33, 1.5f, GOLD_A(220));
    pic("ticket-raw.png", R ? x + w - 66 : x + 16, 652, 48, 42, 0, 0, 1, 1); text_draw(pb, R ? x + w / 2 - 14 : x + w / 2 + 14, 640 + (66 - text_line_height(24)) / 2, 24, 900, RGB(0, 0, 0), 0, 0, ALIGN_CENTER);
    if (A.zone == 0 && A.btn == 3) focus_at(x, 640, w, 66, 33); }
  /* the countdown to the first of Watch next */
  if (A.nNext && A.next[0].it.id[0]) { float x = X(56, 520), y = 826, left = 10 - (float)(app_now() - A.openAt); if (!A.cdOn) left = 10;
    if (A.cdOn && left <= 0) { A.cdOn = 0; fprintf(stderr, "[cinema] after: the next one plays\n"); act_play(&A.next[0].it); return; }
    card_box(x, y, 520, 162, 0); char t[260], n[16]; snprintf(n, sizeof n, "%d", (int)ceilf(left)); snprintf(t, sizeof t, "%s", T1("\u00ab{name}\u00bb starts in", "name", A.next[0].it.name));
    text_draw(t, R ? x + 520 - 30 : x + 30, y + 24, 26, 600, WHITE_A(235), 0, 330, AL()); snprintf(t, sizeof t, "%s", count_words((int)ceilf(left), "second", "seconds", "\u062b\u0627\u0646\u064a\u0629", "\u062b\u0627\u0646\u064a\u062a\u064a\u0646", "\u062b\u0648\u0627\u0646\u064a", "\u062b\u0627\u0646\u064a\u0629")); (void)n; text_draw(t, R ? x + 30 : x + 490, y + 18, 36, 900, GOLDL, 0, 0, R ? ALIGN_LEFT : ALIGN_RIGHT);
    float pw = 460 * fmaxf(0, fminf(1, (10 - left) / 10)); gfx_rrect(x + 30, y + 92, 460, 10, 5, WHITE_A(30)); gfx_rrect_h(R ? x + 490 - pw : x + 30, y + 92, pw, 10, 5, GOLD, CREAM_HI);
    text_draw(T(A.cdOn ? "Any key stops the count" : "The count stopped"), R ? x + 520 - 30 : x + 30, y + 116, 18, 500, WHITE_A(170), 0, 400, AL()); }
  /* the film */
  float xr = 1864; { const char *ch = T("Finished watching"); float w = text_width(ch, 22, 600, 0) + 60, x = R ? xr - w : SB_W - xr; gfx_rrect(x, 134, w, 42, 21, INK_A(200)); gfx_ring(x, 134, w, 42, 21, 1.2f, GOLD_A(170)); icon_draw("check", R ? x + w - 38 : x + 14, 143, 24, GOLD); text_draw(ch, R ? x + w - 44 : x + 44, 134 + (42 - text_line_height(22)) / 2, 22, 600, WHITE_A(235), 0, 0, AL()); }
  text_draw(pick_name(&it), XT(xr), 180, 84, 900, GOLDL, -0.5f, 1060, AL());
  { const char *pt[6]; int np = pick_parts(&it, pt); char rt[40] = "", yr[12] = ""; /* (its length and year from TMDB when the library has none: Majid 381) */
    if (A.runtime > 0) { if (ar_ui()) snprintf(rt, sizeof rt, "%d \u0633 %02d \u062f", A.runtime / 60, A.runtime % 60); else snprintf(rt, sizeof rt, "%dh %02dm", A.runtime / 60, A.runtime % 60); }
    if (A.year > 0) snprintf(yr, sizeof yr, "%d", A.year);
    { int hasY = 0, hasR = 0; for (int k = 1; k < np; k++) { hasY |= yr[0] && !strcmp(pt[k], yr); hasR |= strchr(pt[k], ':') != NULL || strstr(pt[k], "min") || strstr(pt[k], "\u062f") ; } if (yr[0] && !hasY && np < 6) pt[np++] = yr; if (rt[0] && !hasR && np < 6) pt[np++] = rt; }
    float x0 = xr; for (int k = 1; k < np && k < 6; k++) { float w = text_width(pt[k], 21, 600, 0) + 32, x = R ? x0 - w : SB_W - x0; gfx_rrect(x, 298, w, 40, 20, INK_A(180)); gfx_ring(x, 298, w, 40, 20, 1.2f, GOLD_A(140)); text_draw(pt[k], x + w / 2, 298 + (40 - text_line_height(21)) / 2, 21, 600, WHITE_A(235), 0, 0, ALIGN_CENTER); x0 -= w + 10; } }
  /* Did you know: the design's framed box, the fact the AI was sure of (none: no box) */
  if (A.fact[0]) { float x = X(788, 1076), y = 364, h = 222; gfx_rrect_v(x, y, 1076, h, 14, RGBA(40, 30, 20, 225), RGBA(16, 11, 8, 235)); gfx_ring(x, y, 1076, h, 14, 1.5f, GOLD_A(150));
    ornate_corners(x, y, 1076, h, 120); pic("qemblem-raw.png", x + 538 - 60, y - 34, 120, 70, 0, 0, 1, 1); /* (his frame's corners and its emblem) */
    text_draw(T("Did you know?"), R ? x + 1076 - 140 : x + 140, y + 44, 32, 900, WHITE_A(250), 0, 0, AL()); text_draw_wrapped(A.fact, R ? x + 1076 - 140 : x + 140, y + 92, 1076 - 280, 3, 23, 500, WHITE_A(225), 0, AL(), 34); } /* (Majid 386: the words well inside his corners) */
  /* Liked it? */
  { int mk = taste_mark(A.id); const char *lb[3] = { "Loved it", "It was OK", "Didn't like it" }; int mm[3] = { TASTE_LOVE, TASTE_LIKE, TASTE_NO };
    float tw = text_width(T("Liked it?"), 34, 800, 0); text_draw(T("Liked it?"), XT(xr), 626, 34, 800, WHITE_A(250), 0, 0, AL()); float x0 = xr - tw - 24;
    for (int i = 0; i < 3; i++) { const char *t = T(lb[i]); int on = mk == mm[i]; float w = text_width(t, 27, 800, 0) + (on ? 90 : 64), x = R ? x0 - w : SB_W - x0; uint32_t ink = on ? INK_BTN : WHITE_A(240);
      if (on) { gfx_shadow(x, 626, w, 72, 36, 24, GOLD_A(110)); gfx_rrect_v(x, 620, w, 72, 36, CREAM_HI, CREAM_LO); gfx_ring(x, 620, w, 72, 36, 3, RGB(158, 36, 51)); icon_draw("check", R ? x + w - 52 : x + 22, 642, 28, RGB(158, 36, 51)); }
      else { gfx_rrect_v(x, 620, w, 72, 36, RGBA(44, 34, 20, 230), RGBA(14, 10, 7, 240)); gfx_ring(x, 620, w, 72, 36, 1.5f, GOLD_A(150)); }
      text_draw(t, on ? (R ? x + (w - 36) / 2 : x + 36 + (w - 36) / 2) : x + w / 2, 620 + (72 - text_line_height(27)) / 2, 27, on ? 900 : 800, ink, 0, 0, ALIGN_CENTER); if (A.zone == 0 && A.btn == i) focus_at(x, 620, w, 72, 36); x0 -= w + 16; } }
  /* the film's people (TMDB's): its director, cast and music, under their own name (Majid 379) */
  { text_draw(T("Behind the film"), XT(xr), 700, 26, 800, GOLDL, 0, 0, AL()); const char *lab[3] = { "Director", "Starring", "Music" }, *val[3] = { A.dirName, A.castNames, A.music }, *ic[3] = { "wn_cast", "wn_people", "xt_music" }; float x0 = xr;
    for (int i = 0; i < 3; i++) { if (!val[i][0]) continue; float vw = text_width(val[i], 21, 600, 0), w = fmaxf(vw, text_width(T(lab[i]), 16, 600, 0)) + 84, x = R ? x0 - w : SB_W - x0; if (w > 520) w = 520;
      gfx_rrect(x, 738, w, 66, 14, INK_A(190)); gfx_ring(x, 738, w, 66, 14, 1.5f, GOLD_A(130)); icon_draw(ic[i], R ? x + w - 46 : x + 16, 756, 30, GOLD);
      text_draw(T(lab[i]), R ? x + w - 56 : x + 56, 744, 16, 600, GOLD, 0, 0, AL()); text_draw(val[i], R ? x + w - 56 : x + 56, 768, 21, 600, WHITE_A(240), 0, w - 70, AL()); x0 -= w + 14; } }
  /* Watch next: three real ones, each why, its own glass colour */
  { text_draw(T("Watch next"), XT(xr), 818, 30, 800, WHITE_A(250), 0, 0, AL()); static const uint32_t gc[3] = { RGB(240, 212, 156), RGB(200, 70, 70), RGB(60, 170, 140) }, gb[3] = { RGBA(10, 20, 48, 160), RGBA(48, 10, 12, 160), RGBA(8, 40, 34, 160) };
    for (int i = 0; i < A.nNext; i++) { ANext *n = &A.next[i]; if (!n->it.name[0]) continue; float y = 856, w = 330, h = 110, /* (it ends above the keys' hint) */ x = R ? 1864 - 330 - i * 358 : SB_W - 1864 + i * 358;
      GLuint t = img_get_shaped(n->art, (int)w, (int)h, 16, 1); if (t) gfx_image(t, x, y, w, h, 0, WHITE_A(255), 0, 0, 1, 1); else gfx_rrect(x, y, w, h, 16, gb[i]);
      gfx_rrect_v(x, y + h * 0.4f, w, h * 0.6f, 16, INK_A(0), INK_A(230)); int foc = A.zone == 1 && A.btn == i; gfx_ring(x, y, w, h, 16, foc ? 3 : 2, foc ? GOLDL : gc[i]);
      float tg = text_width(n->tag, 14, 700, 0) + 22, tx = R ? x + w - 12 - tg : x + 12; gfx_rrect(tx, y + 12, tg, 26, 13, gb[i]); gfx_ring(tx, y + 12, tg, 26, 13, 1, GOLD_A(170)); text_draw(n->tag, tx + tg / 2, y + 12 + (26 - text_line_height(14)) / 2, 14, 700, WHITE_A(245), 0, 0, ALIGN_CENTER); /* (Majid 386: smaller tags) */
      text_fit(title_ar(n->it.name), R ? x + w - 18 : x + 18, y + h - 46, w - 36, 27, 20, 900, WHITE_A(250), AL(), 1); /* (Majid 384: room round the tag and the name) */ if (foc) focus_at(x, y, w, h, 16); } }
  { float dyk = g_dy; offset_off(); g_dy = 0; static const char *ki[3] = { "i-ok.png", "i-arrows.png", "i-back.png" }, *kw[3] = { "Choose", "Move", "Close" }; float tot = 0, iz = 34; /* (his keys' icons, Majid 382) */
    for (int i = 0; i < 3; i++) tot += iz + 8 + text_width(T(kw[i]), 20, 500, 0) + (i < 2 ? 30 : 0); float x = R ? (SB_W + tot) / 2 : (SB_W - tot) / 2, y = SB_H - 46;
    for (int i = 0; i < 3; i++) { float tw = text_width(T(kw[i]), 20, 500, 0); pic(ki[i], R ? x - iz : x, y, iz, iz, 0, 0, 1, 1); x += R ? -(iz + 8) : iz + 8; text_draw(T(kw[i]), R ? x : x, y + 5, 20, 500, WHITE_A(220), 0, 0, AL()); x += R ? -(tw + 30) : tw + 30;
      if (i < 2) text_draw("\u00b7", R ? x + 15 : x - 15, y + 5, 20, 700, GOLD_A(200), 0, 0, ALIGN_CENTER); }
    g_dy = dyk; offset_on(); }
}
static int after_key(int k) {
  if (A.cdOn) { A.cdOn = 0; fprintf(stderr, "[cinema] after: the count stopped\n"); if (k != K_BACK) return 1; }
  if (k == K_BACK) { C.mode = M_LOBBY; C.zone = 1; fprintf(stderr, "[cinema] now: lobby\n"); return 1; }
  if (A.zone == 0) { if (k == K_RIGHT && A.btn < 3) A.btn++; else if (k == K_LEFT && A.btn > 0) A.btn--; else if (k == K_DOWN && A.nNext) { A.zone = 1; A.btn = 0; } else if (k == K_UP) { C.sub = 1; C.subIdx = sub_current(); sound_focus(); return 1; }
    else if (k == K_OK) { sound_play(SND_TAB);
      if (A.btn == 3) { cJSON *pp = store_node("cinePassport") ? cJSON_Duplicate(store_node("cinePassport"), 1) : cJSON_CreateObject(), *st = cJSON_CreateObject(); cJSON_AddStringToObject(st, "c", A.land ? A.land->cc : ""); cJSON_AddNumberToObject(st, "t", A.when);
        cJSON_DeleteItemFromObject(pp, A.id); cJSON_AddItemToObject(pp, A.id, st); store_set_node("cinePassport", pp); toast(T("The stamp is kept in your passport"), 2400, NULL); fprintf(stderr, "[cinema] after: the stamp kept\n"); }
      else { int mm[3] = { TASTE_LOVE, TASTE_LIKE, TASTE_NO }; taste_set_mark(A.id, "movie", taste_mark(A.id) == mm[A.btn] ? TASTE_NONE : mm[A.btn]); fprintf(stderr, "[cinema] after: liked it? %d\n", A.btn); } return 1; }
    else return 1; sound_focus(); return 1; }
  if (k == K_UP) { A.zone = 0; A.btn = 0; sound_focus(); return 1; }
  if (k == K_RIGHT && A.btn + 1 < A.nNext) { A.btn++; sound_focus(); return 1; } if (k == K_LEFT && A.btn > 0) { A.btn--; sound_focus(); return 1; }
  if (k == K_OK && A.btn < A.nNext && A.next[A.btn].it.id[0]) { sound_play(SND_TAB); DetailParams p; memset(&p, 0, sizeof p); p.it = A.next[A.btn].it; app_go(SCR_DETAIL, &p, 0); }
  return 1; }

/* ======================= the cinema's own sub-navigation (Majid 382) ======================= */
/* under the app's bar (never touched), in his bar's look: the cinema's sections, the one open lit; Up from a page's
   top comes here, Up again the app's bar; Down the page; OK opens the section */
static const char *const SUBN[6] = { "Watch mood", "Star journey", "Guess the scene", "Your harvest", "Last film you watched", "Lobby" }; /* (Majid's design, from the right: the Lobby the last, on the left) */
static int sub_current(void) { return C.mode == M_MOOD ? 0 : C.mode == M_GUESS ? 2 : C.mode == M_HARVEST ? 3 : C.mode == M_AFTER ? 4 : (C.zone == 1 && C.idx < line_n() - 4) ? 1 : 5; }
static void subnav_draw(void) {
  float y = 112, h = 62; pic("subnav-bar.png", 0, y, SB_W, h, 0, 0, 1, 1); /* (Majid 384: a gap under the app's bar) */ int cur = sub_current(); float tot = 0;
  for (int i = 0; i < 6; i++) tot += text_width(T(SUBN[i]), 23, i == cur ? 900 : 700, 0) + (i == cur ? 70 : 64) + (i < 5 ? 16 : 0);
  float xr = (SB_W + tot) / 2; /* (the row in the middle, as his design) */
  for (int i = 0; i < 6; i++) { const char *t = T(SUBN[i]); int on = i == cur; float tw = text_width(t, 23, on ? 900 : 700, 0), w = tw + (on ? 70 : 64), x = R ? xr - w : SB_W - xr, iy = y + (h - 46) / 2;
    if (on) { gfx_shadow(x, iy + 4, w, 46, 23, 16, GOLD_A(80)); gfx_rrect_v(x, iy, w, 46, 23, RGB(240, 214, 152), RGB(206, 168, 96)); gfx_ring(x, iy, w, 46, 23, 1.5f, GOLD_A(240)); } /* (Majid 386: a deeper gold, the words black) */
    else pic("subnav-slot.png", x - 6, iy - 2, w + 12, 50, 0, 0, 1, 1);
    text_draw(t, x + w / 2, iy + (46 - text_line_height(23)) / 2, 23, on ? 900 : 700, on ? RGB(0, 0, 0) : WHITE_A(235), 0, 0, ALIGN_CENTER);
    if (C.sub && C.subIdx == i && !topNav.active) focus_at(x, iy, w, 46, 23); xr -= w + 16; } }
static void subnav_open(int i) {
  fprintf(stderr, "[cinema] sub: %s\n", SUBN[i]); C.sub = 0;
  if (i == 0) { C.mode = M_MOOD; C.zone = 0; C.tile = C.held >= 0 ? C.held : 0; C.btn = 0; picks_load(C.tile); fprintf(stderr, "[cinema] now: watch mood\n"); }
  else if (i == 1) { C.mode = M_LOBBY; if (nstars()) { C.zone = 1; C.idx = 0; } else { C.zone = 0; C.idx = 0; } fprintf(stderr, "[cinema] now: lobby\n"); }
  else if (i == 2) guess_open(); else if (i == 3) harvest_open(); else if (i == 4) after_open();
  else { C.mode = M_LOBBY; C.zone = 0; C.idx = 0; fprintf(stderr, "[cinema] now: lobby\n"); } }
static int subnav_key(int k) {
  if (k == K_RIGHT && C.subIdx < 5) { C.subIdx++; sound_focus(); return 1; } if (k == K_LEFT && C.subIdx > 0) { C.subIdx--; sound_focus(); return 1; }
  if (k == K_UP) { C.sub = 0; topnav_focus(); return 1; } if (k == K_DOWN || k == K_BACK) { C.sub = 0; sound_focus(); return 1; }
  if (k == K_OK) { sound_play(SND_TAB); subnav_open(C.subIdx); return 1; } return 1; }
