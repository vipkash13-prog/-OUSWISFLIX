/* OUSWISFLIX: Settings > Addons > Type an addon's link with the remote (a guest): one field, the TV's keyboard under it
   (or the system's, where there is one), then Add: the link checked and the addon kept on this TV (core/localaddons.c).
   Up / Down between the field and Add, OK types or adds, Back deletes a letter while typing, else closes. */
#include "core/app.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/localaddons.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/osk.h"
#include "ui/widgets.h"
#include "ui/sound.h"
#include "platform/plat.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

static struct { int open, zone, editing; char link[1100]; Osk osk; Nudge nudge; double at; } A;
static Screen card;
static void stop_typing(void) { if (!A.editing) return; A.editing = 0; SDL_StopTextInput(); osk_close(&A.osk); }
static void close_card(void) { stop_typing(); A.open = 0; if (app_overlay == &card) app_overlay = NULL; sound_play(SND_TAB); }
void addaddon_open(void) { memset(&A, 0, sizeof A); A.open = 1; A.at = app_now(); app_overlay = &card; sound_play(SND_TAB); fprintf(stderr, "[addons] typing an addon's link with the remote\n"); }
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
static void tick(float dt) { osk_tick(&A.osk, dt); nudge_tick(&A.nudge, dt); }
static void draw(void) {
  if (!A.open) return; int rtl = app_rtl(); float W = 1100, H = 420, x = SB_W / 2 - W / 2, y = 150 - A.osk.a.v * 40;
  gfx_rect(0, 0, SB_W, SB_H, BLACK_A(170));
  gfx_shadow(x, y + 24, W, H, 32, 60, BLACK_A(140)); gfx_rrect(x, y, W, H, 32, RGBA(30, 26, 44, 245)); gfx_ring(x, y, W, H, 32, 1.2f, WHITE_A(40));
  float P = 64, tx = rtl ? x + W - P : x + P; int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  text_draw(T("Type the addon\xe2\x80\x99s link"), tx, y + P, 44, 800, WHITE_A(255), -0.4f, W - 2 * P, al);
  float fy = y + P + text_line_height(44) + 28, fw = W - 2 * P, fh = 18 * 2 + text_line_height(28); int f0 = A.zone == 0; float nx = f0 ? nudge_x(&A.nudge) : 0;
  gfx_rrect(x + P + nx, fy, fw, fh, 6, f0 ? RGB(69, 69, 69) : RGB(51, 51, 51)); gfx_ring(x + P + nx, fy, fw, fh, 6, f0 ? 2 : 1, f0 ? WHITE_A(255) : RGB(128, 128, 128));
  { const char *v = A.link[0] ? A.link : "https://\xe2\x80\xa6/manifest.json"; float vw = text_width(v, 28, 400, 0), room = fw - 52; float sx = x + P + 26 + nx - (vw > room && A.link[0] ? vw - room : 0); /* (the link's end in view while it is typed) */
    gfx_clip_push(x + P + 20, fy, fw - 40, fh); text_draw(v, sx, fy + 18, 28, 400, A.link[0] ? WHITE_A(255) : WHITE_A(120), 0, 0, ALIGN_LEFT);
    if (A.editing && ((int)(app_now() * 2) & 1)) gfx_rect(sx + (A.link[0] ? vw : 0) + 2, fy + 20, 3, text_line_height(28) - 4, WHITE_A(255)); gfx_clip_pop(); }
  { int f1 = A.zone == 1; const char *lbl = T("Add"); float bw = text_width(lbl, 29, 700, 0) + 92, bh = 16 * 2 + text_line_height(29), bx = rtl ? x + P : x + W - P - bw, by = fy + fh + 30, n1 = f1 ? nudge_x(&A.nudge) : 0;
    gfx_rrect(bx + n1, by, bw, bh, 4, f1 ? RGB(0xf4, 0x1f, 0x29) : RGB(0xe3, 0x12, 0x1b)); if (f1) gfx_ring(bx + n1 - 4, by - 4, bw + 8, bh + 8, 7, 3, WHITE_A(255));
    text_draw(lbl, bx + n1 + bw / 2, by + 16, 29, 700, WHITE_A(255), 0, 0, ALIGN_CENTER);
    key_hint(rtl ? x + W - P : x + P, by + bh / 2, K_BACK, T("Close"), WHITE_A(190), rtl); }
  if (A.osk.a.v > 0.001f) { float kw = 10 * 76 + 9 * 8; osk_draw(&A.osk, SB_W / 2 - kw / 2, y + H + 24, kw); } }
static Screen card = { NULL, NULL, key, tick, draw, NULL, NULL, text, NULL, NULL };
void addaddon_dev(const char *link) { snprintf(A.link, sizeof A.link, "%s", link ? link : ""); A.zone = 1; add_now(); } /* (the emulator's test: the link as if typed, then Add) */
