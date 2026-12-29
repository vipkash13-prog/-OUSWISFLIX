/* OUSWISFLIX: the Series / Movies page's Genres menu, as a streaming service's: a list over the page, the genre shown
   ticked; OK shows that genre's rows on the page ("All" the page again), and its last entry opens every installed
   catalog to browse (Discover, as it was). Up / Down move, Back closes. */
#include "core/app.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/sound.h"
#include "ui/icon.h"
#include <string.h>
#include <stdio.h>
#include "ui/img.h"
#include "ui/gfx.h"
#include "screens/cinema.h"

extern const char *board_home_genre(void); extern void board_home_set_genre(const char *g); extern void board_disc_set_type(const char *t);
static const char *const GM[] = { "Action", "Adventure", "Animation", "Comedy", "Crime", "Documentary", "Drama", "Family", "Fantasy", "History", "Horror", "Mystery", "Romance", "Sci-Fi", "Thriller", "War", "Western" };
static const char *const GS[] = { "Action", "Adventure", "Animation", "Comedy", "Crime", "Documentary", "Drama", "Family", "Fantasy", "History", "Mystery", "Reality-TV", "Sci-Fi", "Thriller", "War", "Western" };
static struct { int open, sel, n, top; char type[16]; const char *it[24]; Tween a; char art[512]; } G; /* sel -1: Private Cinema's card, above the genres (OUSWISFLIX) */
#define ROWH 64.0f
#define SHOWN 12
#define SHOWN_C 9      /* (with Private Cinema's card above them: the rows the panel still holds on the screen) */
#define CARD_PH 168.0f /* the card's height; the genres start under it and its line */
static void close_menu(void) { G.open = 0; tween_to(&G.a, 0, 0.16f, EASE_CSS_EASE); app_overlay = NULL; }
static void take(void) {
  int i = G.sel; close_menu();
  if (i < 0) { cinema_open(G.type); return; } /* OUSWISFLIX: Private Cinema */
  if (i == 0) board_home_set_genre("");
  else if (i == G.n - 1) { board_disc_set_type(G.type); app_go(SCR_DISC, NULL, 0); } /* every installed catalog, to browse */
  else board_home_set_genre(G.it[i]);
}
static int key(int k) {
  if (k == K_UP || k == K_DOWN) { int s = G.sel + (k == K_DOWN ? 1 : -1); if (s >= -1 && s < G.n) { G.sel = s; sound_focus(); if (G.sel >= 0 && G.sel < G.top) G.top = G.sel; if (G.sel < 0) G.top = 0; if (G.sel >= G.top + SHOWN_C) G.top = G.sel - SHOWN_C + 1; } return 1; } /* (Up from All genres: Private Cinema's card) */
  if (k == K_OK) { take(); return 1; }
  if (k == K_BACK || k == K_LEFT || k == K_RIGHT) { close_menu(); return 1; }
  return 1;
}
static void tick(float dt) { tween_tick(&G.a, dt); }
/* OUSWISFLIX: Private Cinema's card, first in the menu: a wide picture (For you's first pick), its emblem and name in
   gold, what is inside; lit white as the menu's rows are (with a faint gold glow) */
static void card_draw_cinema(float x, float y, float W, int rtl) {
  float cx = x + 16, cy = y + 82, cw = W - 32, ch = CARD_PH; int f = G.sel < 0;
  if (f) { gfx_shadow(cx - 4, cy - 4, cw + 8, ch + 8, 18, 22, RGBA(214, 178, 110, 90)); }
  GLuint t = G.art[0] ? img_get_shaped(G.art, (int)cw, (int)ch, 14, 1) : 0;
  if (t) gfx_image(t, cx, cy, cw, ch, 0, RGBA(190, 190, 190, 255), 0, 0, 1, 1); else gfx_rrect_h(cx, cy, cw, ch, 14, RGB(46, 36, 22), RGB(14, 11, 8));
  gfx_rrect_h(cx, cy, cw, ch, 14, rtl ? RGBA(12, 9, 6, 245) : RGBA(12, 9, 6, 70), rtl ? RGBA(12, 9, 6, 70) : RGBA(12, 9, 6, 245)); /* (dark under the words, the picture seen at the far end) */
  if (rtl) gfx_rrect_h(cx + cw * 0.45f, cy, cw * 0.55f, ch, 14, RGBA(12, 9, 6, 120), RGBA(12, 9, 6, 245)); else gfx_rrect_h(cx, cy, cw * 0.55f, ch, 14, RGBA(12, 9, 6, 245), RGBA(12, 9, 6, 120));
  if (f) gfx_ring(cx, cy, cw, ch, 14, 3, WHITE_A(255)); else gfx_ring(cx, cy, cw, ch, 14, 1.5f, RGBA(214, 178, 110, 150));
  float tx = rtl ? cx + cw - 26 : cx + 26; int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  text_draw("OUSWIS PRIVATE CINEMA", tx, cy + 20, 15, 700, RGB(214, 178, 110), 0.6f, cw - 140, al);
  text_draw(T("Private Cinema"), tx, cy + 44, 42, 900, RGB(240, 212, 156), 0, cw - 140, al);
  text_draw(T("Star journey · Watch mood · The premiere"), tx, cy + 112, 20, 500, WHITE_A(215), 0, cw - 140, al);
  float pc = rtl ? cx + 62 : cx + cw - 62, py = cy + ch / 2; gfx_ring(pc - 30, py - 30, 60, 60, 30, 3, RGB(240, 212, 156)); icon_draw("play", pc - 15, py - 15, 30, RGB(240, 212, 156));
  gfx_rect(x + 40, cy + ch + 13, W - 80, 1, WHITE_A(40)); /* (the line between the card and the genres) */ }
static void draw(void) {
  float a = G.a.v; if (a <= 0.003f) return; gfx_opacity_push(a);
  gfx_rect(0, 0, SB_W, SB_H, BLACK_A(170));
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT; int shown = G.n < SHOWN_C ? G.n : SHOWN_C;
  float W = 560, H = 120 + CARD_PH + 26 + shown * ROWH + 30, x = rtl ? SB_W - 120 - W : 120, y = 140 + 10 * (1 - a), L0 = CARD_PH + 26; /* (L0: the genres moved down under the card) */
  gfx_rrect(x, y, W, H, 10, RGBA(20, 20, 20, 245)); gfx_ring(x, y, W, H, 10, 1, WHITE_A(30));
  float tx = rtl ? x + W - 40 : x + 40; text_draw(T("Genres"), tx, y + 34, 36, 800, WHITE_A(255), 0, W - 80, al);
  const char *cur = board_home_genre();
  card_draw_cinema(x, y, W, rtl);
  for (int r = 0; r < shown; r++) { int i = G.top + r; if (i >= G.n) break; float ry = y + 100 + L0 + r * ROWH; int f = i == G.sel;
    int on = i == 0 ? !*cur : (i < G.n - 1 && !strcmp(cur, G.it[i]));
    if (f) gfx_rrect(x + 16, ry, W - 32, ROWH - 6, 6, WHITE_A(255));
    char lb[96]; if (i == 0) snprintf(lb, sizeof lb, "%s", T("All genres")); else if (i == G.n - 1) snprintf(lb, sizeof lb, "%s", T("Browse all catalogs")); else snprintf(lb, sizeof lb, "%s", T(G.it[i]));
    uint32_t c = f ? RGB(20, 20, 20) : on ? WHITE_A(255) : WHITE_A(190);
    text_draw(lb, tx, ry + (ROWH - 6 - text_line_height(30)) / 2, 30, on || f ? 700 : 500, c, 0, W - 140, al);
    if (on) { float cx = rtl ? x + 40 : x + W - 40 - 28; icon_draw("check", cx, ry + (ROWH - 6 - 28) / 2, 28, f ? RGB(229, 9, 20) : RGB(229, 9, 20)); } }
  if (G.top > 0) gfx_rrect_v(x, y + 96 + L0, W, 30, 0, RGBA(20, 20, 20, 245), RGBA(20, 20, 20, 0));
  gfx_opacity_pop();
}
static Screen card = { NULL, NULL, key, tick, draw, NULL, NULL, NULL };
void genremenu_open(const char *type) {
  if (G.open && app_overlay == &card) return;
  snprintf(G.type, sizeof G.type, "%s", type && *type ? type : "movie"); int sr = !strcmp(G.type, "series");
  G.n = 0; G.it[G.n++] = "";
  const char *const *L = sr ? GS : GM; int ln = sr ? (int)(sizeof GS / sizeof GS[0]) : (int)(sizeof GM / sizeof GM[0]);
  for (int i = 0; i < ln; i++) G.it[G.n++] = L[i];
  G.it[G.n++] = "";
  G.sel = 0; const char *cur = board_home_genre(); for (int i = 1; i < G.n - 1; i++) if (!strcmp(cur, G.it[i])) G.sel = i;
  G.top = G.sel >= SHOWN_C ? G.sel - SHOWN_C + 1 : 0; cinema_art(G.art, sizeof G.art); /* (Private Cinema's card: its picture) */
  G.open = 1; tween_to(&G.a, 1, 0.2f, EASE_CSS_EASE); app_overlay_keep(&card); app_overlay = &card; sound_play(SND_TAB);
}
