/* OUSWISFLIX: Settings > Addons > Add an addon: one window with both ways in. On the far side the code to scan with the
   phone (its page takes the addon's link); on the near side the link typed with the remote: one field, the TV's keyboard
   under it (or the system's, where there is one), then Add. The link is checked, then kept on this TV (a guest) or saved
   to the account (signed in: core/acctaddons.c). Up / Down between the field and Add, OK types or adds, Back deletes a
   letter while typing, else closes. While the TV's keyboard is up the code steps aside (the window as short as the
   field needs). The phone's link coming in closes the window (its outcome said in a notice). */
#include "core/app.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/localaddons.h"
#include "core/acctaddons.h"
#include "core/stremio.h"
#include "core/httpd.h"
#include "ui/qr.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/osk.h"
#include "ui/widgets.h"
#include "ui/sound.h"
#include "platform/plat.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

static struct { int open, zone, editing; char link[1100], url[600], shown[200]; Osk osk; Nudge nudge; double at; unsigned gen; int busy; } A;
static Screen card;
static void stop_typing(void) { if (!A.editing) return; A.editing = 0; SDL_StopTextInput(); osk_close(&A.osk); }
static void close_card(void) { stop_typing(); A.open = 0; if (app_overlay == &card) app_overlay = NULL; sound_play(SND_TAB); }
void addaddon_open(void) { memset(&A, 0, sizeof A); A.open = 1; A.at = app_now(); app_overlay = &card; sound_play(SND_TAB);
  localaddons_pump(); httpd_url("/addon", A.url, sizeof A.url); if (A.url[0]) httpd_url_shown(A.url, A.shown, sizeof A.shown); /* (the phone's page: the same one the code card showed) */
  A.gen = localaddons_gen(); A.busy = acct_addons_busy();
  fprintf(stderr, "[addons] add an addon: one window, the code for the phone and the link typed with the remote\n"); }
static void add_now(void) { if (!A.link[0]) { nudge_start(&A.nudge, K_OK); return; } fprintf(stderr, "[addons] a link typed on the TV: checked\n"); localaddons_add_async(A.link); close_card(); }
static void typing(void) { A.editing = 1; SDL_StartTextInput(); if (!plat_text_input()) osk_open(&A.osk); } /* (typed letters taken either way: the system's keyboard, or a phone's, or the TV's own) */
static int key(int k) {
  if (A.editing && A.osk.open) { int r = osk_key(&A.osk, k, A.link, sizeof A.link); if (r == 2) { stop_typing(); A.zone = 1; } else if (!r && k == K_BACK) stop_typing(); return 1; }
  if (A.editing) { if (k == K_BACK) { size_t n = strlen(A.link); if (n) { n--; while (n && (A.link[n] & 0xc0) == 0x80) n--; A.link[n] = 0; } else stop_typing(); return 1; }
    if (k == K_OK || k == K_DOWN) { stop_typing(); A.zone = 1; return 1; } return 1; }
  if (k == K_BACK) close_card();
  else if (k == K_DOWN && A.zone == 0) { A.zone = 1; sound_play(SND_FOCUS); }
  else if (k == K_UP && A.zone == 1) { A.zone = 0; sound_play(SND_FOCUS); }
  else if (k == K_OK) { if (A.zone == 0) typing(); else add_now(); }
  else nudge_start(&A.nudge, k);
  return 1; }
static void text(const char *s) { if (!A.editing || !s) return; if (!strcmp(s, "\b")) { size_t n = strlen(A.link); if (n) { n--; while (n && (A.link[n] & 0xc0) == 0x80) n--; A.link[n] = 0; } return; }
  if (!strcmp(s, "\n") || !strcmp(s, "\r")) { stop_typing(); add_now(); return; } size_t n = strlen(A.link); snprintf(A.link + n, sizeof A.link - n, "%s", s); }
static void tick(float dt) { osk_tick(&A.osk, dt); nudge_tick(&A.nudge, dt);
  if (A.open && !A.editing) { int b = acct_addons_busy(); if (localaddons_gen() != A.gen || (b && !A.busy)) { fprintf(stderr, "[addons] a link came from the phone: the window closed\n"); close_card(); return; } A.busy = b; } } /* (the phone's link in: added on the TV, or its save to the account begun) */
static void draw(void) {
  if (!A.open) return; int rtl = app_rtl(); float oa = A.osk.a.v, qa = 1 - oa; /* (the TV's keyboard up: the code steps aside) */
  float W = 1440, P = 64, QW = 340, H0 = 640, H1 = 420, H = H0 + (H1 - H0) * oa, x = SB_W / 2 - W / 2, y = (SB_H - H0) / 2 + ((150 - 40) - (SB_H - H0) / 2) * oa;
  gfx_rect(0, 0, SB_W, SB_H, BLACK_A((int)(170 + 70 * oa))); /* (darker under the TV's keyboard: the page doesn't show through its keys) */
  gfx_shadow(x, y + 24, W, H, 32, 60, BLACK_A(140)); gfx_rrect(x, y, W, H, 32, RGBA(30, 26, 44, 245)); gfx_ring(x, y, W, H, 32, 1.2f, WHITE_A(40));
  float tx = rtl ? x + W - P : x + P; int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  text_draw(T("Add an addon"), tx, y + P - 8, 44, 800, WHITE_A(255), -0.4f, W - 2 * P, al);
  float top = y + P - 8 + text_line_height(44) + 30, nw = W - 2 * P - (QW + 64) * qa; /* the near side: as wide as the code leaves it */
  if (qa > 0.003f) { /* the far side: the code, what it is for, the page's address under it */
    float cx0 = rtl ? x + P : x + W - P - QW, cx = cx0 + QW / 2, dx = rtl ? x + P + QW + 32 : x + W - P - QW - 32; gfx_opacity_push(qa);
    gfx_rect(dx, top, 1, H0 - (top - y) - P, WHITE_A(36)); /* (a thin line between the two ways) */
    const char *cap = T(sb_signed_in() ? "Scan with your phone and paste the addon\xe2\x80\x99s link. It is saved to your account" : "Scan with your phone and paste the addon\xe2\x80\x99s link");
    int nl = text_draw_wrapped(cap, cx, top, QW, 3, 24, 500, WHITE_A(214), 0, ALIGN_CENTER, 32); float qy = top + (nl > 0 ? nl : 1) * 32 + 20, qs = 300;
    if (!A.url[0] || !qr_draw(A.url, cx - qs / 2, qy, qs, 18, 12)) { gfx_rrect(cx - qs / 2, qy, qs, qs, 18, WHITE_A(255)); text_draw_wrapped(T("No internet connection"), cx, qy + qs / 2 - text_line_height(24), qs - 40, 2, 24, 600, RGB(0x16, 0x14, 0x1d), 0, ALIGN_CENTER, 32); }
    if (A.shown[0]) text_draw(A.shown, cx, qy + qs + 14, 22, 400, WHITE_A(170), 0, QW + 40, ALIGN_CENTER);
    gfx_opacity_pop(); }
  /* the near side: the link typed with the remote */
  float nx0 = rtl ? x + W - P - nw : x + P; /* (its left edge) */
  text_draw(T("Type an addon\xe2\x80\x99s link with the remote"), rtl ? nx0 + nw : nx0, top, 30, 700, WHITE_A(235), -0.2f, nw, al);
  float fy = top + text_line_height(30) + 22, fw = nw, fh = 18 * 2 + text_line_height(28); int f0 = A.zone == 0; float nx = f0 ? nudge_x(&A.nudge) : 0;
  gfx_rrect(nx0 + nx, fy, fw, fh, 6, f0 ? RGB(69, 69, 69) : RGB(51, 51, 51)); gfx_ring(nx0 + nx, fy, fw, fh, 6, f0 ? 2 : 1, f0 ? WHITE_A(255) : RGB(128, 128, 128));
  { const char *v = A.link[0] ? A.link : "https://\xe2\x80\xa6/manifest.json"; float vw = text_width(v, 28, 400, 0), room = fw - 52; float sx = nx0 + 26 + nx - (vw > room && A.link[0] ? vw - room : 0); /* (the link's end in view while it is typed) */
    gfx_clip_push(nx0 + 20, fy, fw - 40, fh); text_draw(v, sx, fy + 18, 28, 400, A.link[0] ? WHITE_A(255) : WHITE_A(120), 0, 0, ALIGN_LEFT);
    if (A.editing && ((int)(app_now() * 2) & 1)) gfx_rect(sx + (A.link[0] ? vw : 0) + 2, fy + 20, 3, text_line_height(28) - 4, WHITE_A(255)); gfx_clip_pop(); }
  { int f1 = A.zone == 1; const char *lbl = T("Add"); float bw = text_width(lbl, 29, 700, 0) + 92, bh = 16 * 2 + text_line_height(29), bx = rtl ? nx0 : nx0 + nw - bw, by = fy + fh + 30, n1 = f1 ? nudge_x(&A.nudge) : 0;
    gfx_rrect(bx + n1, by, bw, bh, 4, f1 ? RGB(0xf4, 0x1f, 0x29) : RGB(0xe3, 0x12, 0x1b)); if (f1) gfx_ring(bx + n1 - 4, by - 4, bw + 8, bh + 8, 7, 3, WHITE_A(255));
    text_draw(lbl, bx + n1 + bw / 2, by + 16, 29, 700, WHITE_A(255), 0, 0, ALIGN_CENTER);
    key_hint(rtl ? nx0 + nw : nx0, by + bh / 2, K_BACK, T("Close"), WHITE_A(190), rtl); }
  if (oa > 0.001f) { float kw = 10 * 76 + 9 * 8; osk_draw(&A.osk, SB_W / 2 - kw / 2, y + H + 24, kw); } }
static Screen card = { NULL, NULL, key, tick, draw, NULL, NULL, text, NULL, NULL };
void addaddon_dev(const char *link) { snprintf(A.link, sizeof A.link, "%s", link ? link : ""); A.zone = 1; add_now(); } /* (the emulator's test: the link as if typed, then Add) */
