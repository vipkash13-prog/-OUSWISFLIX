#include "screens/splash.h"
#include "screens/board.h"
#include "core/app.h"
#include "ui/gfx.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/text.h"
#include "ui/orbs.h"
#include "platform/plat.h"
#include "screens/login.h"
#include "screens/welcome.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* The start screen, quiet: on the page's own dark, the app's two glows drifting out from the middle to their corners
   as it fades in, and the mark: the circle settling from 0.96, then the play, then
   ORIGIN as its letters close up, still until Home is complete; leaving, it grows a touch and fades. Drawn, no
   picture to load. */
static int on, waitHome, gone; static float outS; static Orbs orbs; static double t0, cap, signedAt, shownAt; /* (shownAt: OUSWISFLIX: when its picture first showed: the two seconds count from there) */ static Timer1 out; 
#define MIN_UP 2.0  /* OUSWISFLIX: the brand shows two seconds at least, even with the app ready before (a key skips it) */
/* ready = the first two rows' visible posters are in, the hero text is set and the backdrop is up:
   Home is revealed complete, never with empty cards; 2.5 s at most (a slow network), 9 s right after signing in (nothing cached yet) */
void splash_start(int waitForHome, double signedInAt) {
  int justSignedIn = signedInAt > 0; signedAt = signedInAt;
  on = 1; gone = 0; shownAt = 0; waitHome = waitForHome; memset(&orbs, 0, sizeof orbs); orbs_place(&orbs, 0, 2.2f); /* (drawn in close, then let go) */ t0 = justSignedIn ? app_now() - 2 : app_now(); cap = justSignedIn ? 9.0 : 8.0; /* (OUSWISFLIX: a slow start keeps it up until Home is ready, 8 s at most) */ outS = 1; /* the restart after signing in: already up, no second entrance */
  }
static void splash_end(void) {
  if (gone) return; gone = 1; timer_start(&out, 0.6f); /* (OUSWISFLIX: a slower, soft fade out) */ app_splash_done = 1;
  fprintf(stderr, "[start] ready in %.0f ms\n", (app_now() - t0) * 1000);
  if (waitHome) app_reveal_start();
  if (signedAt > 0) welcome_open_now(); /* right after signing in: the guide comes straight from the loading (Home revealed under it) */
}
int splash_up(void) { return on; }
int splash_skip(void) { if (!on || gone || signedAt > 0) return 0; fprintf(stderr, "[start] splash skipped by a key\n"); splash_end(); return 1; } /* OUSWISFLIX: a key while it shows: straight on */
int splash_signed_in(void) { return on && signedAt > 0; }
void splash_tick(float dt) {
  if (!on) return;
  if (gone) { if (timer_tick(&out, dt) >= 1 && !out.on) on = 0; return; }
  double el = app_now() - t0;
  double sh = shownAt > 0 ? app_now() - shownAt : 0; if (signedAt <= 0 && sh < MIN_UP && el < cap) return; /* (OUSWISFLIX: its picture two seconds in view; a picture that never comes: at the cap) */
  if (el < MIN_UP || (waitHome && el < cap && (!board_home_ready() || (signedAt > 0 && !welcome_ready())))) return; /* (signed in: the guide's pictures in too) */
  splash_end();
}
/* OUSWISFLIX: the brand picture on the page, its red glows behind */
void splash_draw(void) {
  if (!on) return;
  float lv = gone ? ease_apply(EASE_CSS_EASE, timer_x(&out)) : 0, a = 1 - lv; gfx_opacity_push(a);
  float t = (float)(app_now() - t0), cx = SB_W / 2, cy = SB_H / 2 - 40, R = 118;
  gfx_rect(0, 0, SB_W, SB_H, PAGE);
  if (signedAt > 0) { login_backdrop_draw(); login_loading_draw(signedAt, 1); gfx_opacity_pop(); return; } /* right after signing in: the same loading carries on, no mark */
  /* OUSWISFLIX: the brand's picture (assets/splash.jpg, 1280x720: the red word and its line on its own dark ground) over
     the whole screen, settling from 1.04 as it fades in */
  static char bu[1100]; if (!bu[0]) snprintf(bu, sizeof bu, "file://%s/splash.jpg", plat_asset_dir());
  float asp = 0; GLuint tex = img_get(bu, 1280, 720, &asp); if (tex && !shownAt) { shownAt = app_now(); fprintf(stderr, "[start] the splash picture shows (%.0f ms after the splash began)\n", (shownAt - t0) * 1000); } /* (the emulator test checks it comes at once) */ if (signedAt <= 0) t = shownAt > 0 ? (float)(app_now() - shownAt) : 0; /* (its motion from when the picture is there) */
  float k = ease_apply(EASE_IN_OUT, t / 0.9f), s = 1.0f + 0.03f * ease_apply(EASE_OUT, t / 3.0f); (void)R; (void)cx; (void)cy; /* (fading in, then growing a very little while it stays) */
  if (gone) { s = outS + 0.015f * lv; } else outS = s;
  if (tex) { float u0, v0, u1, v1; img_cover_uv(asp > 0 ? asp : 16 / 9.0f, (float)SB_W / SB_H, 0, &u0, &v0, &u1, &v1);
    gfx_scale_push(s, s, SB_W / 2, SB_H / 2); gfx_opacity_push(k); gfx_image(tex, 0, 0, SB_W, SB_H, 0, WHITE_A(255), u0, v0, u1, v1); gfx_opacity_pop(); gfx_scale_pop(); }
  gfx_opacity_pop();
}
