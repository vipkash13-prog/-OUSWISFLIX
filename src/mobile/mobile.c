/* OUSWISFLIX for phones (SB_MOBILE): the layout's size, which follows the phone's screen and turns with it, and the
   finger, told apart by mobile/touch.c and handed to the pages. A page not made for the phone yet is worked through what
   it already has: a tap is a click where the finger is, a drag moves the page as the arrows do. */
#ifdef SB_MOBILE
#include "mobile/touch.h"
#include "core/app.h"
#include "core/keys.h"
#include "ui/gfx.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
float sbW = 1080, sbH = 1920;
void mobile_size(int w, int h) { if (w < 1 || h < 1) return; float k = 1080.0f / (float)(w < h ? w : h); sbW = (float)w * k; sbH = (float)h * k; fprintf(stderr, "[mobile] screen %dx%d, layout %.0fx%.0f (%s)\n", w, h, sbW, sbH, w < h ? "upright" : "on its side"); }
static double now_s(void) { return SDL_GetTicks() / 1000.0; }
static float acc; /* a drag not yet turned into a step */
static void act(const TouchEvent *e) {
  static const char *const N[] = { "", "tap", "double tap", "long press", "drag", "", "drag ends", "dropped" };
  if (e->kind != TG_DRAG) fprintf(stderr, "[touch] %s at %.0f,%.0f%s\n", N[e->kind], e->x, e->y, e->kind == TG_DRAG_START ? e->horiz ? " (across)" : " (up or down)" : "");
  switch (e->kind) {
    case TG_TAP: app_pointer_button(1, e->x, e->y); app_pointer_button(0, e->x, e->y); break;
    case TG_DRAG_START: acc = 0; break;
    case TG_DRAG: { float step = e->horiz ? 260 : 300; acc += e->horiz ? e->dx : e->dy; while (fabsf(acc) >= step) { int fwd = acc < 0; acc += fwd ? step : -step; int k = e->horiz ? (fwd ? K_RIGHT : K_LEFT) : fwd ? K_DOWN : K_UP; app_key(k, 1, 0); app_key(k, 0, 0); } break; }
    default: break; } }
static void run(TouchEvent *e, int n) { for (int i = 0; i < n; i++) act(&e[i]); }
void mobile_finger(int what, int id, float x, float y) { TouchEvent e[4]; double t = now_s();
  run(e, what == 0 ? touch_down(id, x, y, t, 0, e, 4) : what == 1 ? touch_move(id, x, y, t, e, 4) : touch_up(id, x, y, t, e, 4)); }
void mobile_tick(void) { TouchEvent e[4]; run(e, touch_tick(now_s(), e, 4)); }
/* development: a script's finger, through SDL's own queue as a real one */
static void push(Uint32 type, float x, float y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = type; e.tfinger.fingerId = 1; e.tfinger.x = x / SB_W; e.tfinger.y = y / SB_H; SDL_PushEvent(&e); }
int mobile_script(const char *c, int at) { float x, y, u, v;
  if (!strncmp(c, "tap ", 4)) { if (sscanf(c + 4, "%f %f", &x, &y) == 2) { if (at == 0) push(SDL_FINGERDOWN, x, y); else if (at == 3) push(SDL_FINGERUP, x, y); } return 1; }
  if (!strncmp(c, "swipe ", 6)) { if (sscanf(c + 6, "%f %f %f %f", &x, &y, &u, &v) == 4 && at >= 0 && at <= 15) push(at == 0 ? SDL_FINGERDOWN : at == 15 ? SDL_FINGERUP : SDL_FINGERMOTION, x + (u - x) * (float)at / 15, y + (v - y) * (float)at / 15); return 1; }
  return 0; }
#else
typedef int mobile_only_on_phones;
#endif
