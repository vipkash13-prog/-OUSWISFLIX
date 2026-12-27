#ifdef SB_MOBILE
#include "mobile/touch.h"
#include <math.h>
#include <string.h>
#define NTRAIL 8
static struct { int on, id, drag, horiz, lng, wantDouble, second; float x0, y0, x, y; double t0; struct { float x, y; double t; } tr[NTRAIL]; int ntr;
  int pend; float px, py; double pt; } G; /* pend: a tap waiting to see whether a second one comes */
void touch_reset(void) { memset(&G, 0, sizeof G); }
int touch_active(void) { return G.on; }
static TouchEvent ev(TouchKind k) { TouchEvent e; memset(&e, 0, sizeof e); e.kind = k; e.horiz = G.horiz; e.x = G.x; e.y = G.y; e.x0 = G.x0; e.y0 = G.y0; return e; }
static void trail(float x, float y, double t) { if (G.ntr == NTRAIL) { memmove(G.tr, G.tr + 1, sizeof G.tr[0] * (NTRAIL - 1)); G.ntr--; } G.tr[G.ntr].x = x; G.tr[G.ntr].y = y; G.tr[G.ntr++].t = t; }
int touch_down(int id, float x, float y, double now, int wantDouble, TouchEvent *out, int max) {
  int n = 0;
  if (G.on) { /* a second finger: what the first began is dropped, and nothing starts until every finger is up */
    if (id != G.id && !G.lng) { if (n < max) { out[n++] = ev(TG_CANCEL); } G.lng = 1; G.drag = 0; } return n; }
  int second = 0;
  if (G.pend) { float ex = x - G.px, ey = y - G.py;
    if (wantDouble && now - G.pt <= TOUCH_DOUBLE && ex * ex + ey * ey <= TOUCH_DOUBLE_DIST * TOUCH_DOUBLE_DIST) second = 1;
    else if (n < max) { TouchEvent e; memset(&e, 0, sizeof e); e.kind = TG_TAP; e.x = e.x0 = G.px; e.y = e.y0 = G.py; out[n++] = e; }
    G.pend = 0; }
  G.on = 1; G.id = id; G.drag = G.horiz = G.lng = 0; G.second = second; G.wantDouble = wantDouble; G.x0 = G.x = x; G.y0 = G.y = y; G.t0 = now; G.ntr = 0; trail(x, y, now);
  return n; }
int touch_move(int id, float x, float y, double now, TouchEvent *out, int max) {
  if (!G.on || id != G.id || G.lng) return 0;
  int n = 0; float px = G.x, py = G.y; trail(x, y, now);
  if (!G.drag) { float ex = x - G.x0, ey = y - G.y0; G.x = x; G.y = y; if (ex * ex + ey * ey < TOUCH_SLOP * TOUCH_SLOP) return 0;
    G.drag = 1; G.horiz = fabsf(ex) > fabsf(ey); if (n < max) { TouchEvent e = ev(TG_DRAG_START); out[n++] = e; }
    if (n < max) { TouchEvent e = ev(TG_DRAG); e.dx = ex; e.dy = ey; out[n++] = e; } return n; }
  G.x = x; G.y = y; if (x == px && y == py) return 0;
  if (n < max) { TouchEvent e = ev(TG_DRAG); e.dx = x - px; e.dy = y - py; out[n++] = e; } return n; }
int touch_up(int id, float x, float y, double now, TouchEvent *out, int max) {
  if (!G.on || id != G.id) return 0;
  int n = touch_move(id, x, y, now, out, max); int drag = G.drag, lng = G.lng; G.on = 0;
  if (lng) return n; /* the press was already told (or dropped): its end says nothing */
  if (drag) { if (n < max) { TouchEvent e = ev(TG_DRAG_END); int i = 0; while (i < G.ntr - 1 && now - G.tr[i].t > 0.1) i++; /* the last tenth of a second's speed: a finger that stopped first lets go still */
      double dt = now - G.tr[i].t; if (dt > 0.004 && G.ntr - i > 1) { e.vx = (float)((x - G.tr[i].x) / dt); e.vy = (float)((y - G.tr[i].y) / dt); } out[n++] = e; } return n; }
  if (G.second) { if (n < max) out[n++] = ev(TG_DOUBLE); return n; }
  if (G.wantDouble) { G.pend = 1; G.px = G.x0; G.py = G.y0; G.pt = now; return n; }
  if (n < max) out[n++] = ev(TG_TAP);
  return n; }
int touch_tick(double now, TouchEvent *out, int max) {
  int n = 0; if (G.pend && now - G.pt > TOUCH_DOUBLE && n < max) { G.pend = 0; TouchEvent e; memset(&e, 0, sizeof e); e.kind = TG_TAP; e.x = e.x0 = G.px; e.y = e.y0 = G.py; out[n++] = e; }
  if (G.on && !G.drag && !G.lng && now - G.t0 >= TOUCH_LONG && n < max) { out[n++] = ev(TG_LONG); G.lng = 1; }
  return n; }
#else
typedef int touch_only_on_phones;
#endif
