/* OUSWISFLIX: Settings › Live TV › «الفئات اللي تطلع», the channel categories shown, chosen on the TV: a list over the
   page. First "from your phone" (the same choice on the phone's page), then whole countries (every category whose
   name starts with that country, "NL | …", hidden or shown at once), then every channel category. OK shows or hides
   the one focused; a hidden one leaves the channels, the guide and search, and its guide is never read. Nothing is
   hidden by itself: every category shows until the user hides it. Up / Down move, Left / Right a page, Back closes. */
#include "core/app.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "core/xtream.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/sound.h"
#include "ui/icon.h"
#include "ui/qrcard.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define ROWH 62.0f
#define SHOWN 11
#define MAXR 2400
typedef struct { int kind, ci; char code[12]; } Row; /* kind 0 the phone, 1 a country, 2 a category */
static struct { int open, sel, top, n; Row r[MAXR]; Tween a; void (*onClose)(void); } P;
static void make(void) {
  int keepKind = P.n && P.sel < P.n ? P.r[P.sel].kind : 0, keepCi = P.n && P.sel < P.n ? P.r[P.sel].ci : -1; char keepCode[12] = ""; if (P.n && P.sel < P.n) snprintf(keepCode, sizeof keepCode, "%s", P.r[P.sel].code);
  P.n = 0; P.r[P.n].kind = 0; P.r[P.n].ci = -1; P.r[P.n].code[0] = 0; P.n++;
  int nc = xt_ncat_all(XT_LIVE); char g[12];
  for (int i = 0; i < nc && P.n < MAXR; i++) { const XtCat *c = xt_cat_all(XT_LIVE, i); if (!c || !xt_cat_group(c->name, g, sizeof g)) continue; int dup = 0; for (int k = 1; k < P.n; k++) if (P.r[k].kind == 1 && !strcmp(P.r[k].code, g)) dup = 1;
    if (!dup) { Row *r = &P.r[P.n++]; r->kind = 1; r->ci = -1; snprintf(r->code, sizeof r->code, "%s", g); } }
  for (int i = 0; i < nc && P.n < MAXR; i++) { Row *r = &P.r[P.n++]; r->kind = 2; r->ci = i; r->code[0] = 0; }
  for (int i = 0; i < P.n; i++) if (P.r[i].kind == keepKind && P.r[i].ci == keepCi && !strcmp(P.r[i].code, keepCode)) { P.sel = i; break; }
  if (P.sel >= P.n) P.sel = P.n - 1; }
static void group_count(const char *code, int *n, int *hid) { *n = *hid = 0; char g[12]; int nc = xt_ncat_all(XT_LIVE); for (int i = 0; i < nc; i++) { const XtCat *c = xt_cat_all(XT_LIVE, i); if (c && xt_cat_group(c->name, g, sizeof g) && !strcmp(g, code)) { (*n)++; if (c->hid) (*hid)++; } } }
static void close_it(void) { P.open = 0; tween_to(&P.a, 0, 0.16f, EASE_CSS_EASE); app_overlay = NULL; void (*cb)(void) = P.onClose; P.onClose = NULL; if (cb) cb(); }
static void on_phone(int ok, void *ud) { (void)ok; (void)ud; if (P.open) make(); }
static void take(void) {
  Row *r = &P.r[P.sel];
  if (r->kind == 0) { qrcard_show_xtream(3, on_phone, NULL); return; }
  if (r->kind == 1) { int n, h; group_count(r->code, &n, &h); xt_group_show(r->code, h > 0); fprintf(stderr, "[catpick] a whole country %s (%d categories)\n", h > 0 ? "shown" : "hidden", n); }
  else { const XtCat *c = xt_cat_all(XT_LIVE, r->ci); if (c) { int hid = c->hid; xt_cat_hide(XT_LIVE, c->id, !hid); fprintf(stderr, "[catpick] a category %s\n", hid ? "shown" : "hidden"); } }
  sound_play(SND_TOGGLE); make(); }
static void move(int d) { int s = P.sel + d; if (s < 0) s = 0; if (s >= P.n) s = P.n - 1; if (s == P.sel) return; P.sel = s; sound_focus(); if (P.sel < P.top) P.top = P.sel; if (P.sel >= P.top + SHOWN) P.top = P.sel - SHOWN + 1; }
static int key(int k) {
  if (k == K_UP || k == K_DOWN) { move(k == K_DOWN ? 1 : -1); return 1; }
  if (k == K_LEFT || k == K_RIGHT) { move(k == K_RIGHT ? SHOWN : -SHOWN); return 1; }
  if (k == K_OK) { take(); return 1; }
  if (k == K_BACK) { close_it(); return 1; }
  return 1; }
static void tick(float dt) { tween_tick(&P.a, dt); }
static void draw(void) {
  float a = P.a.v; if (a <= 0.003f) return; gfx_opacity_push(a); gfx_rect(0, 0, SB_W, SB_H, BLACK_A(190));
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT, shown = P.n < SHOWN ? P.n : SHOWN;
  float W = 1040, H = 168 + shown * ROWH + 40, x = (SB_W - W) / 2, y = (SB_H - H) / 2 + 10 * (1 - a);
  gfx_rrect(x, y, W, H, 18, RGBA(22, 22, 28, 248)); gfx_ring(x, y, W, H, 18, 1, WHITE_A(30));
  float tx = rtl ? x + W - 44 : x + 44; text_draw(T("Categories shown"), tx, y + 34, 38, 800, WHITE_A(255), 0, W - 88, al);
  text_draw(T("OK shows or hides it. A hidden one leaves the channels, the guide and search"), tx, y + 92, 22, 500, WHITE_A(160), 0, W - 88, al);
  char lb[220], st[64];
  for (int k = 0; k < shown; k++) { int i = P.top + k; if (i >= P.n) break; const Row *r = &P.r[i]; float ry = y + 150 + k * ROWH; int f = i == P.sel; int on = 1, mix = 0;
    if (r->kind == 0) { snprintf(lb, sizeof lb, "%s", T("Choose from your phone")); st[0] = 0; }
    else if (r->kind == 1) { int n, h; group_count(r->code, &n, &h); char nn[16]; snprintf(nn, sizeof nn, "%d", n); snprintf(lb, sizeof lb, "%s", T2("All of {c} ({n})", "c", xt_group_name(r->code), "n", nn)); on = h < n; mix = h > 0 && h < n; snprintf(st, sizeof st, "%s", !on ? T("Hidden") : mix ? T("Some hidden") : T("Shown")); }
    else { const XtCat *c = xt_cat_all(XT_LIVE, r->ci); snprintf(lb, sizeof lb, "%s", c ? c->name : ""); on = c && !c->hid; snprintf(st, sizeof st, "%s", on ? T("Shown") : T("Hidden")); }
    if (f) gfx_rrect(x + 18, ry, W - 36, ROWH - 8, 10, WHITE_A(255));
    else if (r->kind == 1) gfx_rrect(x + 18, ry, W - 36, ROWH - 8, 10, RGBA(255, 255, 255, 14));
    uint32_t c = f ? RGB(20, 20, 20) : on ? WHITE_A(240) : WHITE_A(120);
    float bx = rtl ? x + 44 : x + W - 44 - 30; /* the tick, at the far end */
    if (r->kind == 0) icon_draw("nav_search", bx, ry + (ROWH - 8 - 30) / 2, 30, c);
    else { gfx_rrect(bx, ry + (ROWH - 8 - 30) / 2, 30, 30, 7, on ? RGB(229, 9, 20) : 0); gfx_ring(bx, ry + (ROWH - 8 - 30) / 2, 30, 30, 7, 2, on ? RGB(229, 9, 20) : f ? RGB(120, 120, 120) : WHITE_A(90));
      if (on) icon_draw(mix ? "minus" : "check", bx + 4, ry + (ROWH - 8 - 30) / 2 + 4, 22, WHITE_A(255)); }
    float sw = st[0] ? text_width(st, 21, 600, 0) : 0, sx = rtl ? bx + 30 + 18 : bx - 18 - sw; if (st[0]) text_draw(st, sx, ry + (ROWH - 8 - text_line_height(21)) / 2, 21, 600, f ? RGB(90, 90, 90) : WHITE_A(140), 0, 0, ALIGN_LEFT);
    text_draw(lb, rtl ? x + W - 44 : x + 44, ry + (ROWH - 8 - text_line_height(27)) / 2, 27, f || r->kind == 1 ? 700 : 500, c, 0, W - 88 - 30 - sw - 60, al); }
  if (P.top > 0) gfx_rrect_v(x, y + 146, W, 26, 0, RGBA(22, 22, 28, 248), RGBA(22, 22, 28, 0));
  if (P.top + SHOWN < P.n) gfx_rrect_v(x, y + H - 66, W, 26, 0, RGBA(22, 22, 28, 0), RGBA(22, 22, 28, 248));
  gfx_opacity_pop(); }
static Screen card = { NULL, NULL, key, tick, draw, NULL, NULL, NULL };
void catpick_open(void (*onClose)(void)) {
  if (P.open && app_overlay == &card) return; P.n = 0; P.sel = 0; P.top = 0; make(); P.onClose = onClose;
  P.open = 1; tween_to(&P.a, 1, 0.2f, EASE_CSS_EASE); app_overlay_keep(&card); app_overlay = &card; sound_play(SND_TAB);
  int ng = 0; for (int i = 0; i < P.n; i++) if (P.r[i].kind == 1) ng++; fprintf(stderr, "[catpick] open: %d countries, %d channel categories (%d shown)\n", ng, xt_ncat_all(XT_LIVE), xt_ncat(XT_LIVE)); }
