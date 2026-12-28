/* OUSWISFLIX: a yes / no question over any page, the exit question's look (screens/exitask.c): the question, Yes (in
   the accent's words given) and No, No focused first. Left / Right between them, OK takes the one focused, Back is No.
   Used before changing the account (Settings › Addons: remove one, bring the list back). */
#include "core/app.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/sound.h"
#include <stdio.h>
#include <string.h>

static struct { int open, sel; Tween a; char q[400], yes[80]; void (*cb)(void *); void *ud; } X; /* sel: 0 Yes, 1 No */
static void close_(void) { X.open = 0; tween_to(&X.a, 0, 0.16f, EASE_CSS_EASE); app_overlay = NULL; }
static int key(int k) { /* (the key comes as the reading order sees it: core/app.c mirrors it once in Arabic) */
  if (k == K_LEFT || k == K_RIGHT) { int s = k == K_RIGHT ? 1 : 0; if (s != X.sel) { X.sel = s; sound_focus(); fprintf(stderr, "[ask] focus: %s\n", s ? "no" : "yes"); } return 1; }
  if (k == K_OK) { if (X.sel == 0) { void (*cb)(void *) = X.cb; void *ud = X.ud; fprintf(stderr, "[ask] yes: %s\n", X.q); close_(); if (cb) cb(ud); return 1; } k = K_BACK; }
  if (k == K_BACK) { fprintf(stderr, "[ask] no\n"); close_(); return 1; }
  return 1; }
static void tick(float dt) { tween_tick(&X.a, dt); }
static void draw(void) {
  float a = X.a.v; if (a <= 0.003f) return; gfx_opacity_push(a);
  gfx_rect(0, 0, SB_W, SB_H, BLACK_A(190));
  int rtl = app_rtl(); const char *lb[2] = { X.yes, T("No") };
  float W = 900, H = 360, x = SB_W / 2 - W / 2, y = SB_H / 2 - H / 2 + 14 * (1 - a);
  gfx_rrect(x, y, W, H, 10, RGB(32, 32, 32)); gfx_ring(x, y, W, H, 10, 1, WHITE_A(28));
  text_draw(X.q, SB_W / 2, y + 66, 36, 700, WHITE_A(255), 0, W - 80, ALIGN_CENTER);
  float bw = 280, bh = 72, gap = 28, bx0 = SB_W / 2 - bw - gap / 2, by = y + H - 66 - bh;
  for (int i = 0; i < 2; i++) { int vis = rtl ? 1 - i : i; float bx = bx0 + vis * (bw + gap); int f = X.sel == i;
    gfx_rrect(bx, by, bw, bh, 8, f ? WHITE_A(255) : RGBA(109, 109, 110, 150));
    if (f) gfx_ring(bx - 5, by - 5, bw + 10, bh + 10, 12, 3, ACC | 0xff000000u);
    text_draw(lb[i], bx + bw / 2, by + bh / 2 - text_line_height(30) / 2.0f, 30, 700, f ? RGB(20, 20, 20) : WHITE_A(255), 0, bw - 20, ALIGN_CENTER); }
  gfx_opacity_pop(); }
static Screen card = { NULL, NULL, key, tick, draw, NULL, NULL, NULL };
void askcard_open(const char *question, const char *yes, void (*cb)(void *), void *ud) {
  snprintf(X.q, sizeof X.q, "%s", question ? question : ""); snprintf(X.yes, sizeof X.yes, "%s", yes ? yes : T("Yes")); X.cb = cb; X.ud = ud;
  X.open = 1; X.sel = 1; tween_to(&X.a, 1, 0.2f, EASE_CSS_EASE); app_overlay_keep(&card); app_overlay = &card; sound_play(SND_TAB);
  fprintf(stderr, "[ask] %s\n", X.q); }
int askcard_is_open(void) { return X.open; }
