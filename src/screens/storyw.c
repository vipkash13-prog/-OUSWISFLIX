/* OUSWISFLIX: the Story World (storyw.h): the characters' map over a title page, and each character's card */
#include "screens/storyw.h"
#include "core/storyw.h"
#include "core/app.h"
#include "core/keys.h"
#include "core/hit.h"
#include "core/i18n.h"
#include "core/mtrans.h"
#include "core/anim.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/sound.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define CX 960.0f
#define CY 610.0f
static struct { int open, sel, card, cardFor; Tween a, ca, fk[STORY_MAXC]; float x[STORY_MAXC], y[STORY_MAXC], d[STORY_MAXC]; int n; unsigned gen; char title[200]; } M;

static int ar(void) { return !strcmp(i18n_lang(), "ar"); }
/* a character's name or actor's in the app's language: in Arabic, Gemini's; when Gemini can't be had now, the app's
   own machine translation; never the English while it isn't there */
static const char *nm(const StoryChar *c, int actor) {
  if (!ar()) return actor ? c->actor : c->ch;
  const char *a = actor ? c->arActor : c->arName; if (*a) return a;
  if (storyw_ai() == SWA_FAILED) { const char *t = mtrans_ar(actor ? c->actor : c->ch); if (storyfmt_has_arabic(t)) return t; }
  return ""; }
static const char *work_title(const StoryWork *w) { if (!ar() || storyfmt_has_arabic(w->title)) return w->title; const char *t = mtrans_ar(w->title); return storyfmt_has_arabic(t) ? t : ""; }

static void relayout(void) { M.n = storyw_count(); if (M.n > STORY_MAXC) M.n = STORY_MAXC; storyfmt_layout(M.n, CX, CY, M.x, M.y, M.d); if (M.sel >= M.n) M.sel = 0; }
static void close_card(void) { if (!M.card) return; M.card = 0; tween_to(&M.ca, 0, 0.16f, EASE_CSS_EASE); }
static void open_card(int i) { StoryChar *c = storyw_char(i); if (!c) return; M.card = 1; M.cardFor = i; tween_to(&M.ca, 1, 0.2f, EASE_CSS_EASE); sound_play(SND_TAB); fprintf(stderr, "[storyw] card: %d\n", i); const StoryWork *w; storyw_works(c->tid, &w); }
static void focus_to(int i) { if (i == M.sel || i < 0 || i >= M.n) return; M.sel = i; sound_focus(); fprintf(stderr, "[storyw] focus: %d\n", i); }
static void close_all(void) { M.open = 0; M.card = 0; tween_to(&M.a, 0, 0.18f, EASE_CSS_EASE); tween_to(&M.ca, 0, 0.12f, EASE_CSS_EASE); app_overlay = NULL; fprintf(stderr, "[storyw] closed\n"); }

static int key(int k) {
  if (M.card) {
    if (k == K_BACK || k == K_OK) { close_card(); return 1; }
    if ((k == K_LEFT || k == K_RIGHT) && M.n > 1) { int fw = (k == K_LEFT) == (app_rtl() != 0); int i = (M.cardFor + (fw ? 1 : M.n - 1)) % M.n; M.sel = i; open_card(i); } /* (along the characters, in the reading direction) */
    return 1; }
  if (k == K_BACK) { close_all(); return 1; }
  if (!M.n) return 1;
  if (k == K_OK) { open_card(M.sel); return 1; }
  int dx = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0, dy = k == K_DOWN ? 1 : k == K_UP ? -1 : 0;
  if (dx || dy) focus_to(storyfmt_nav(M.x, M.y, M.n, M.sel, dx, dy));
  return 1; }
static void tick(float dt) {
  tween_tick(&M.a, dt); tween_tick(&M.ca, dt); if (!M.open && M.a.v <= 0.001f) return;
  storyw_tick(); if (M.gen != storyw_gen()) { M.gen = storyw_gen(); relayout(); }
  for (int i = 0; i < M.n; i++) { float want = i == M.sel && !M.card ? 1 : 0; if (M.fk[i].to != want) tween_to(&M.fk[i], want, 0.18f, EASE_CSS_EASE); tween_tick(&M.fk[i], dt); } }

static void hit_focus(int a, int b) { (void)b; if (!M.card) focus_to(a); }
static void hit_open(int a, int b) { (void)b; if (M.card) return; M.sel = a; open_card(a); }
static void hit_close_card(int a, int b) { (void)a; (void)b; close_card(); }

static void face(const char *url, float x, float y, float d, float alpha) {
  GLuint t = url && *url ? img_get_shaped(url, (int)d, (int)d, d / 2, 1) : 0;
  gfx_circle(x, y, d / 2, RGBA(58, 58, 58, (int)(255 * alpha)));
  if (t) gfx_image(t, x - d / 2, y - d / 2, d, d, 0, WHITE_A((int)(255 * alpha)), 0, 0, 1, 1);
  else icon_draw("wn_people", x - d * 0.25f, y - d * 0.25f, d * 0.5f, WHITE_A((int)(110 * alpha))); }
static void draw_map(void) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT; float hx = rtl ? SB_W - 90 : 90;
  text_draw(T("Story World"), hx, 46, 28, 800, ACC, 0, 900, al);
  text_draw(M.title, hx, 86, 46, 800, WHITE_A(250), 0, 1100, al);
  text_draw(T("Arrows move between characters · OK opens a card · Back closes"), rtl ? 90 : SB_W - 90, 58, 22, 500, WHITE_A(140), 0, 700, rtl ? ALIGN_LEFT : ALIGN_RIGHT);
  int st = storyw_state();
  if (st != SW_READY) { const char *m = st == SW_LOADING || st == SW_IDLE ? T("Gathering the characters…") : st == SW_NOKEY ? T("The characters need a TMDB key under Keys") : T("No characters for this title yet");
    text_draw(m, SB_W / 2, SB_H / 2 - 20, 32, 600, WHITE_A(200), 0, 1400, ALIGN_CENTER); return; }
  if (ar() && storyw_ai() == SWA_WAIT) text_draw(T("Writing the names in Arabic…"), hx, 150, 22, 500, WHITE_A(150), 0, 900, al);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < M.n; i++) { /* (the focused face last, over its neighbours) */
    if ((i == M.sel) != (pass == 1)) continue; StoryChar *c = storyw_char(i); if (!c) continue;
    float k = M.fk[i].v, s = 1 + 0.12f * k, x = M.x[i], y = M.y[i], d = M.d[i];
    gfx_scale_push(s, s, x, y);
    gfx_shadow(x - d / 2, y - d / 2, d, d, d / 2, 22, BLACK_A(150));
    face(c->img, x, y, d, 1);
    if (k > 0.01f) gfx_ring_out(x - d / 2, y - d / 2, d, d, d / 2, 5, col_alpha(ACC, k));
    else if (i == 0) gfx_ring_out(x - d / 2, y - d / 2, d, d, d / 2, 2, WHITE_A(120));
    const char *n1 = nm(c, 0), *n2 = nm(c, 1); float ly = y + d / 2 + 12; int px = i == 0 ? 28 : 23;
    if (*n1) text_draw(n1, x, ly, px, 800, i == 0 ? RGB(255, 214, 102) : WHITE_A(245), 0, 250, ALIGN_CENTER); else text_draw("…", x, ly, px, 800, WHITE_A(150), 0, 250, ALIGN_CENTER);
    if (*n2) text_draw(n2, x, ly + text_line_height(px) + 2, 19, 500, WHITE_A(160), 0, 250, ALIGN_CENTER);
    gfx_scale_pop();
    hit_add(x - d / 2, y - d / 2, d, d, hit_focus, hit_open, i, 0); } }
static void draw_card(float a) {
  StoryChar *c = storyw_char(M.cardFor); if (!c) return; int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  gfx_opacity_push(a); hit_act(0, 0, SB_W, SB_H, hit_close_card, 0, 0);
  gfx_rect(0, 0, SB_W, SB_H, BLACK_A(150));
  float W = 1320, H = 800, x0 = (SB_W - W) / 2, y0 = (SB_H - H) / 2 + 20 * (1 - a);
  gfx_shadow(x0, y0, W, H, 28, 40, BLACK_A(200)); gfx_rrect(x0, y0, W, H, 28, RGB(24, 24, 24)); gfx_ring(x0, y0, W, H, 28, 1.5f, WHITE_A(30)); hit_shield(x0, y0, W, H);
  float PW = 300, PH = 450, px = rtl ? x0 + W - 40 - PW : x0 + 40, py = y0 + 40;
  { char big[320]; snprintf(big, sizeof big, "%s", c->img); char *w = strstr(big, "/w185/"); if (w) memcpy(w, "/h632/", 6); GLuint t = big[0] ? img_get_shaped(big, (int)PW, (int)PH, 18, 1) : 0;
    gfx_rrect(px, py, PW, PH, 18, RGB(48, 48, 48)); if (t) gfx_image(t, px, py, PW, PH, 0, WHITE_A(255), 0, 0, 1, 1); else icon_draw("wn_people", px + PW / 2 - 60, py + PH / 2 - 60, 120, WHITE_A(90)); }
  float tw = W - 40 - PW - 40 - 40, tx = rtl ? px - 40 : px + PW + 40, y = y0 + 44;
  const char *n1 = nm(c, 0), *n2 = nm(c, 1);
  text_draw(*n1 ? n1 : "…", tx, y, 48, 800, WHITE_A(255), 0, tw, al); y += text_line_height(48) + 10;
  if (*n2) { text_draw(T1("Played by {name}", "name", n2), tx, y, 28, 600, WHITE_A(190), 0, tw, al); y += text_line_height(28) + 6; }
  if (c->eps > 0) { char nb[16]; snprintf(nb, sizeof nb, "%d", c->eps); text_draw(T1("In {n} episodes", "n", nb), tx, y, 24, 500, WHITE_A(150), 0, tw, al); y += text_line_height(24) + 6; }
  y += 18;
  if (ar()) { if (c->bio[0]) { int l = text_draw_wrapped(c->bio, tx, y, tw, 6, 28, 500, WHITE_A(230), 0, al, 44); y += (l > 0 ? l : 1) * 44 + 8; text_draw(T("Introduction written by machine, with nothing that comes later"), tx, y, 19, 500, WHITE_A(120), 0, tw, al); y += 34; }
    else if (storyw_ai() == SWA_WAIT) { text_draw(T("Writing the introduction…"), tx, y, 24, 500, WHITE_A(150), 0, tw, al); y += 40; } }
  float wy = y0 + H - 40 - 195 - 32 - 40; if (wy < y + 20) wy = y + 20;
  const StoryWork *w = NULL; int nw = storyw_works(c->tid, &w);
  if (nw != 0) { text_draw(T("The actor's other works"), tx, wy, 26, 700, WHITE_A(230), 0, tw, al); wy += 44;
    if (nw < 0) text_draw("…", tx, wy, 26, 700, WHITE_A(150), 0, tw, al);
    else { float pw = 130, ph = 195, gap = 22; int fit = (int)((tw + gap) / (pw + gap)); if (nw > fit) nw = fit;
      for (int i = 0; i < nw; i++) { float wx = rtl ? tx - (i + 1) * pw - i * gap : tx + i * (pw + gap); GLuint t = img_get_shaped(w[i].poster, (int)pw, (int)ph, 10, 1);
        gfx_rrect(wx, wy, pw, ph, 10, RGB(48, 48, 48)); if (t) gfx_image(t, wx, wy, pw, ph, 0, WHITE_A(255), 0, 0, 1, 1);
        const char *tt = work_title(&w[i]); if (*tt) text_draw(tt, wx + pw / 2, wy + ph + 6, 18, 500, WHITE_A(180), 0, pw + 10, ALIGN_CENTER); } } }
  gfx_opacity_pop(); }
static void draw(void) {
  float a = M.a.v; if (a <= 0.003f) return; gfx_opacity_push(a); hit_shield(0, 0, SB_W, SB_H);
  gfx_rect(0, 0, SB_W, SB_H, RGB(12, 12, 12));
  draw_map(); gfx_opacity_pop();
  if (M.ca.v > 0.003f) draw_card(M.ca.v * a); }
static Screen scr = { NULL, NULL, key, tick, draw, NULL, NULL, NULL, NULL, NULL };

int storyw_is_open(void) { return M.open; }
int storyw_covers(void) { return M.open && app_overlay == &scr && M.a.v >= 0.999f; } /* (the page under it is not drawn: core/app.c) */
void storyw_open(const char *type, const char *imdbId, const char *title, const char *origTitle, const char *year) {
  if (!imdbId || !*imdbId) return; snprintf(M.title, sizeof M.title, "%s", title ? title : "");
  storyw_load(type, imdbId, origTitle && *origTitle ? origTitle : title, year); M.sel = 0; M.card = 0; tween_set(&M.ca, 0); for (int i = 0; i < STORY_MAXC; i++) tween_set(&M.fk[i], 0);
  M.gen = storyw_gen() - 1; relayout(); M.open = 1; tween_to(&M.a, 1, 0.22f, EASE_CSS_EASE); app_overlay_keep(&scr); app_overlay = &scr; sound_play(SND_TAB);
  fprintf(stderr, "[storyw] open: %s (%s)\n", imdbId, type ? type : ""); }
