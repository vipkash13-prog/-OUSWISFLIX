/* OUSWISFLIX for phones: what a finger means. The finger's downs, moves and ups go in (layout units, seconds), and what
   it did comes out: a tap, a double tap, a long press, a drag along one axis with its start, steps and end (and the speed
   it was let go at). No drawing and no app state here, so it is tested on its own (tests/touch). Phones only (SB_MOBILE):
   the TV app's build has none of it. */
#ifndef SB_TOUCH_H
#define SB_TOUCH_H
typedef enum { TG_NONE = 0, TG_TAP, TG_DOUBLE, TG_LONG, TG_DRAG_START, TG_DRAG, TG_DRAG_END, TG_CANCEL } TouchKind;
typedef struct { TouchKind kind; int horiz; float x, y; /* where the finger is */ float x0, y0; /* where it went down */
  float dx, dy; /* a drag: since its last step */ float vx, vy; /* its end: units a second */ } TouchEvent;
#define TOUCH_SLOP 28.0f       /* a finger's tremble: under this it is still a tap (layout units, the short side is 1080) */
#define TOUCH_LONG 0.5         /* held still this long: a long press */
#define TOUCH_DOUBLE 0.28      /* a second tap this soon ... */
#define TOUCH_DOUBLE_DIST 140.0f /* ... and this near: a double tap */
/* wantDouble: this place tells one tap from two (the player): a tap there is told only once no second one can come */
void touch_reset(void);
int  touch_down(int id, float x, float y, double now, int wantDouble, TouchEvent *out, int max);
int  touch_move(int id, float x, float y, double now, TouchEvent *out, int max);
int  touch_up(int id, float x, float y, double now, TouchEvent *out, int max);
int  touch_tick(double now, TouchEvent *out, int max);   /* each frame: a long press, a single tap whose wait is over */
int  touch_active(void);
#endif
