/* OUSWISFLIX: the welcome for a new user (the first start, or the app's data cleared), once: four short steps over a
   frosted Home, in the look of the app's cards (the crash card, the support card): Welcome, Add your addons (a button
   straight to Settings › Addons), Live TV (optional: Add account from the phone, or Later), the features, then Start.
   Skip on every step. Seen once (oxWelcomeSeen); again from Settings › About › Getting started guide.
   And Home with no addon of the person's own: a small card saying so, once a launch, with Add an addon (Settings ›
   Addons) and Later.
   Left / Right go along the buttons (as the screen shows them: mirrored in Arabic), OK presses, Back skips.
   Development and the emulator's test: SB_WELCOME=1 shows it at a test start (SB_SKIP_LOGIN, where it never opens by
   itself), SB_WELCOME_EMPTY=1 the card for no addons, SB_WELCOME=2 the welcome even when seen. */
#include "screens/settings.h"
#include "screens/crashcard.h"
#include "screens/welcome.h"
#include "screens/player.h"
#include "core/app.h"
#include "core/keys.h"
#include "core/hit.h"
#include "core/i18n.h"
#include "core/store.h"
#include "core/json.h"
#include "core/stremio.h"
#include "core/localaddons.h"
#include "core/anim.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/glass.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#include "ui/orbs.h"
#include "ui/sound.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CW 1440.0f
#define CH 760.0f
#define TW 1160.0f
#define NSTEP 4
#define BH 72.0f
enum { B_NEXT, B_ADDONS, B_LIVE, B_LATER, B_START, B_SKIP, B_ADD };
static struct { int open, closing, mode, step, btn, auto_, done; double openAt, closeAt, stepAt; int stepDir; Tween in; Nudge nudge; Orbs co; int act; } W; /* mode 0 the steps, 1 no addons; act: what to do once it has closed */
static SGlass glass; static Screen card;

static const char *SI[NSTEP] = { "g_spark", "set_addon", "xt_tv", "g_star" };
static const char *ST[NSTEP] = { "Welcome to OUSWISFLIX", "Add your addons", "Live TV (optional)", "What it can do" };
static int step_btns(int s, int *b) { int n = 0;
  if (W.mode == 1) { b[n++] = B_ADD; b[n++] = B_LATER; return n; }
  if (s == 0) { b[n++] = B_NEXT; b[n++] = B_SKIP; }
  else if (s == 1) { b[n++] = B_ADDONS; b[n++] = B_NEXT; b[n++] = B_SKIP; }
  else if (s == 2) { b[n++] = B_LIVE; b[n++] = B_LATER; b[n++] = B_SKIP; }
  else { b[n++] = B_START; b[n++] = B_SKIP; }
  return n; }
static const char *btn_t(int b) { static const char *const L[] = { "Next step", "Open the addons page", "Add account", "Later", "Start", "Skip the guide", "Add an addon" }; return T(L[b]); }
static int lines(int s, const char **l) { int n = 0;
  if (W.mode == 1) { l[n++] = T("Add one to find something to watch."); return n; }
  if (s == 0) { l[n++] = T("OUSWISFLIX plays films, series and live TV on your TV, in Arabic."); l[n++] = T("It has no content of its own: everyone adds their own addons and subscriptions."); }
  else if (s == 1) { l[n++] = T("From a link: install the addon in your Stremio account from your phone or computer, then on the TV: Settings › Addons › Sync addons now."); l[n++] = T("From a Stremio account: sign in with it and your addons come with it."); }
  else if (s == 2) { l[n++] = T("Have an Xtream subscription? Add its account: the server address, user name and password, typed from your phone."); l[n++] = T("The account stays on this TV only."); }
  else { l[n++] = T("Arabic dub: the Arabic subtitles read aloud by the TV's voice"); l[n++] = T("Smart translation: subtitles turned into Arabic while you watch"); l[n++] = T("Story World: a title's characters and their bonds, without spoilers"); l[n++] = T("The sources page: every addon's streams in one place, the best first"); }
  return n; }
static const char *FI[4] = { "set_aud", "p_subs", "g_star", "set_play" };

/* the person's own addons (the account's list: Cinemeta and the local files' addon are there for everyone) */
static int own_addons(void) { cJSON *a = store_node("addons"); const cJSON *e; int n = 0; if (!cJSON_IsArray(a)) return 0;
  cJSON_ArrayForEach(e, a) { const char *id = js_str(js_obj(e, "manifest"), "id", ""); if (!strcmp(id, "com.linvo.cinemeta") || !strcmp(id, "org.stremio.local")) continue; n++; } return n; }
static int guest_addons(void) { const cJSON *l = localaddons_list(); return l ? cJSON_GetArraySize(l) : 0; } /* (a guest's, kept on the TV: core/localaddons.c) */

static void open_it(int mode, int byHand) {
  if (W.open) return; memset(&W.nudge, 0, sizeof W.nudge); W.open = 1; W.closing = 0; W.mode = mode; W.step = 0; W.btn = 0; W.act = -1; W.auto_ = !byHand; W.openAt = W.stepAt = app_now(); W.stepDir = 1;
  tween_set(&W.in, 0); tween_to(&W.in, 1, 0.5f, EASE_OUT); orbs_place(&W.co, 0, 1.8f); sglass_bake(&glass, 0, 0, SB_W, SB_H); app_overlay = &card; sound_play(SND_TAB);
  fprintf(stderr, mode ? "[welcome] Home with no addons: the card shown\n" : "[welcome] the welcome steps open%s: step 1 of %d\n", byHand ? " (from Settings)" : "", NSTEP); }
static void close_it(int act) { if (!W.open || W.closing) return; W.closing = 1; W.closeAt = app_now(); W.act = act; tween_to(&W.in, 0, 0.32f, EASE_CSS_EASE); orbs_push(&W.co, ORB_BACK, 0.6f);
  if (!W.mode) store_set("oxWelcomeSeen", "1"); fprintf(stderr, "[welcome] closed (%s)\n", act == B_ADDONS || act == B_ADD ? "to the addons page" : act == B_LIVE ? "to add a Live TV account" : act == B_START ? "start" : act == B_LATER ? "later" : "skip"); }
static void finish(void) { int act = W.act; W.open = W.closing = 0; if (app_overlay == &card) app_overlay = NULL; sglass_free(&glass);
  if (act == B_ADDONS || act == B_ADD) settings_open_addons(); else if (act == B_LIVE) settings_open_live_add(); }
void oxwelcome_open(void) { open_it(0, 1); }
int  oxwelcome_is_open(void) { return W.open; }
void oxwelcome_tick(void) {
  static int checked, emptyShown; if (W.open) return;
  if (!app_splash_done || SCR != SCR_HOME || app_overlay || welcome_is_open() || crashcard_open() || player_open() || app_idle() < 1.0f) return;
  int test = getenv("SB_SKIP_LOGIN") != NULL; /* (a test start: never by itself, unless asked) */
  if (!checked) { checked = 1; const char *w = getenv("SB_WELCOME"); int seen = store_get("oxWelcomeSeen", NULL) != NULL;
    if ((w && !strcmp(w, "2")) || (!seen && (!test || w))) { emptyShown = 1; open_it(0, 0); return; } /* (SB_WELCOME=2, the test: open even when seen) */
    if (seen && w) fprintf(stderr, "[welcome] seen before: not shown again\n"); }
  if (!emptyShown && (test ? getenv("SB_WELCOME_EMPTY") != NULL : 1) && !own_addons() && !guest_addons()) { emptyShown = 1; open_it(1, 0); } }

static void go_step(int s) { if (s < 0 || s >= NSTEP || s == W.step) return; W.stepDir = s > W.step ? 1 : -1; W.step = s; W.btn = 0; W.stepAt = app_now(); orbs_push(&W.co, W.stepDir > 0 ? ORB_DOWN : ORB_UP, 0.4f); sound_play(SND_FOCUS);
  fprintf(stderr, "[welcome] step %d of %d: %s\n", s + 1, NSTEP, ST[s]); }
static void press(int b) { orbs_push(&W.co, ORB_OK, 0.6f); sound_play(SND_TOGGLE);
  if (b == B_NEXT) go_step(W.step + 1); else if (b == B_LATER && !W.mode) go_step(W.step + 1); else close_it(b); }
static int key(int k) {
  if (W.closing) return 1; int b[4], n = step_btns(W.step, b);
  if (k == K_BACK) close_it(W.mode ? B_LATER : B_SKIP);
  else if (k == K_OK) press(b[W.btn < n ? W.btn : 0]);
  else if (k == K_RIGHT || k == K_LEFT) { int j = W.btn + (k == K_RIGHT ? 1 : -1); if (j >= 0 && j < n) { W.btn = j; sound_play(SND_FOCUS); } else nudge_start(&W.nudge, k); } /* (the keys come mirrored in Arabic: along the row as it is seen) */
  else nudge_start(&W.nudge, k);
  return 1; }
static void tick(float dt) { tween_tick(&W.in, dt); nudge_tick(&W.nudge, dt); sglass_tick(&glass, dt);
  orbs_step(&W.co, dt, 0, W.closing ? 1.6f : 1 + (1 - W.in.v) * 0.8f, 2.6f); if (W.closing && app_now() - W.closeAt > 0.34) finish(); }
static void hit_btn(int i, int bb) { (void)bb; int b[4], n = step_btns(W.step, b); if (i >= 0 && i < n) { W.btn = i; press(b[i]); } }
static float stag(double t, int k) { float e = (float)((t - 0.04 - 0.06 * k) / 0.34); e = e < 0 ? 0 : e > 1 ? 1 : e; return ease_apply(EASE_OUT, e); }
static void draw(void) {
  if (!W.open) return;
  float a = ease_apply(EASE_OUT, W.in.v); int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT; double t = W.closing ? 9 : app_now() - W.stepAt;
  gfx_opacity_push(a); sglass_draw(&glass, 0, 0, SB_W, SB_H, 0); gfx_rect(0, 0, SB_W, SB_H, col_alpha(PAGE, 0.86f)); orbs_draw(&W.co, 0.9f); gfx_opacity_pop();
  float ch = W.mode ? 520 : CH, x = SB_W / 2 - CW / 2, y = SB_H / 2 - ch / 2, sc = 0.965f + 0.035f * a;
  gfx_opacity_push(a); gfx_scale_push(sc, sc, SB_W / 2, SB_H / 2);
  gfx_shadow(x, y + 24, CW, ch, 44, 60, BLACK_A(120)); gfx_rrect(x, y, CW, ch, 44, RGBA(30, 26, 44, 225)); orbs_draw_in(&W.co, 0.35f, x, y, CW, ch, 44); gfx_rrect_v(x, y, CW, ch, 44, WHITE_A(22), WHITE_A(4)); gfx_ring(x, y, CW, ch, 44, 1.2f, WHITE_A(40));
  float pad = 120, tx = rtl ? x + CW - pad : x + pad, ty = y + 84, sl = 26 * (1 - stag(t, 0)) * W.stepDir * (rtl ? -1 : 1);
  if (!W.mode) { /* the steps: where this one is */
    char sa[8], sb[8], sn[96]; snprintf(sa, sizeof sa, "%d", W.step + 1); snprintf(sb, sizeof sb, "%d", NSTEP); snprintf(sn, sizeof sn, "%s", T2("Step {a} of {b}", "a", sa, "b", sb));
    float tot = 34 + (NSTEP - 1) * 12 + (NSTEP - 1) * 10, dx = rtl ? x + pad : x + CW - pad - tot; /* (the dots on the far side, in reading order) */
    for (int v = 0; v < NSTEP; v++) { int i = rtl ? NSTEP - 1 - v : v, me = i == W.step; float w = me ? 34 : 12;
      gfx_rrect(dx, y + 70, w, 12, 6, me ? (ACC2 | 0xff000000u) : WHITE_A(i < W.step ? 150 : 60)); dx += w + 10; }
    text_draw(sn, tx, ty - 10, 24, 700, WHITE_A(150), 0.4f, 0, al); ty += 40; }
  float e0 = stag(t, 0), e1 = stag(t, 1), e2 = stag(t, 2), e3 = stag(t, 3);
  gfx_offset_push(sl, 0);
  { const char *ic = W.mode ? "set_addon" : SI[W.step]; gfx_opacity_push(e0); icon_draw(ic, rtl ? tx - 60 : tx, ty, 60, ACC2 | 0xff000000u); gfx_opacity_pop(); } ty += 60 + 24;
  { const char *tt = W.mode ? T("You haven't added any addons yet") : T(ST[W.step]); gfx_opacity_push(e1); text_draw_wrapped(tt, tx, ty, TW, 2, 52, 800, WHITE_A(255), -0.5f, al, 62); gfx_opacity_pop(); ty += 62 * (float)(text_wrap_count(tt, TW, 2, 52, 800, -0.5f) > 1 ? 2 : 1) + 22; }
  { const char *l[6]; int n = lines(W.step, l); int feat = !W.mode && W.step == NSTEP - 1; gfx_opacity_push(e2);
    for (int i = 0; i < n; i++) { float lx = tx, lw = TW; if (feat) { icon_draw(FI[i], rtl ? tx - 36 : tx, ty + 5, 36, WHITE_A(220)); lx = rtl ? tx - 56 : tx + 56; lw = TW - 56; }
      int c = text_wrap_count(l[i], lw, 3, 30, 500, 0); if (c < 1) c = 1; text_draw_wrapped(l[i], lx, ty, lw, 3, 30, 500, WHITE_A(232), 0, al, 44); ty += c * 44 + (feat ? 14 : 10); }
    gfx_opacity_pop(); }
  gfx_offset_pop();
  /* the buttons, on the card's foot: the focused one lit in the app's colour */
  { int b[4], n = step_btns(W.step, b); float by = y + ch - 84 - BH, bx = tx, nx = nudge_x(&W.nudge); gfx_opacity_push(e3);
    for (int i = 0; i < n; i++) { const char *lb = btn_t(b[i]); float bw = text_width(lb, 30, 700, 0) + 80, px = rtl ? bx - bw : bx; int f = i == W.btn; float ox = f ? nx : 0;
      if (f) { gfx_rrect(px + ox, by, bw, BH, BH / 2, acc_a(0.30f)); gfx_ring(px + ox, by, bw, BH, BH / 2, 2.5f, ACC2 | 0xff000000u); }
      else { gfx_rrect(px, by, bw, BH, BH / 2, WHITE_A(16)); gfx_ring(px, by, bw, BH, BH / 2, 1.2f, WHITE_A(46)); }
      text_draw(lb, px + ox + bw / 2, by + BH / 2 - text_line_height(30) / 2.0f, 30, 700, f ? WHITE_A(255) : WHITE_A(200), 0, 0, ALIGN_CENTER);
      hit_add(px, by, bw, BH, hit_btn, NULL, i, 0); bx += rtl ? -(bw + 24) : bw + 24; }
    gfx_opacity_pop(); }
  gfx_scale_pop(); gfx_opacity_pop(); }
static Screen card = { NULL, NULL, key, tick, draw, NULL, NULL, NULL, NULL, NULL };
