#include "mobile/touch.h"
#include <math.h>
#include <stdio.h>
static int bad, checks; static TouchEvent e[8];
#define OK(c, what) do { checks++; if (!(c)) { bad++; printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)
int main(void) {
  int n;
  touch_reset(); touch_down(1, 500, 500, 0, 0, e, 8); touch_move(1, 510, 508, 0.05, e, 8); n = touch_up(1, 510, 508, 0.1, e, 8); OK(n == 1 && e[0].kind == TG_TAP, "a tap, the finger trembling");
  n = touch_tick(1, e, 8); OK(n == 0, "nothing after it");
  touch_reset(); touch_down(1, 500, 500, 0, 0, e, 8); n = touch_tick(0.4, e, 8); OK(n == 0, "not long yet"); n = touch_tick(0.51, e, 8); OK(n == 1 && e[0].kind == TG_LONG, "a long press"); n = touch_up(1, 500, 500, 0.8, e, 8); OK(n == 0, "a long press is no tap as well");
  touch_reset(); touch_down(1, 500, 500, 0, 0, e, 8); n = touch_move(1, 500, 440, 0.05, e, 8); OK(n == 2 && e[0].kind == TG_DRAG_START && !e[0].horiz && fabsf(e[1].dy + 60) < .01f, "a drag up, none of it lost");
  n = touch_move(1, 700, 400, 0.08, e, 8); OK(n == 1 && !e[0].horiz && fabsf(e[0].dy + 40) < .01f, "its axis kept"); OK(touch_tick(2, e, 8) == 0, "a held drag is no long press");
  touch_reset(); touch_down(1, 0, 0, 0, 0, e, 8); for (int i = 1; i <= 10; i++) touch_move(1, i * 20.f, 0, i * .01, e, 8); n = touch_up(1, 200, 0, .101, e, 8); OK(n == 1 && e[0].kind == TG_DRAG_END && e[0].horiz && e[0].vx > 1500 && e[0].vx < 2500, "a fling's speed");
  touch_reset(); touch_down(1, 0, 0, 0, 0, e, 8); touch_move(1, 200, 0, .1, e, 8); n = touch_up(1, 200, 0, .9, e, 8); OK(n == 1 && fabsf(e[0].vx) < 1, "stopped first: no fling");
  touch_reset(); touch_down(1, 500, 500, 0, 1, e, 8); n = touch_up(1, 500, 500, .08, e, 8); OK(n == 0, "the player's tap waits"); touch_down(1, 520, 510, .2, 1, e, 8); n = touch_up(1, 520, 510, .28, e, 8); OK(n == 1 && e[0].kind == TG_DOUBLE, "a double tap, no single one"); OK(touch_tick(2, e, 8) == 0, "and nothing more");
  touch_reset(); touch_down(1, 500, 500, 0, 1, e, 8); touch_up(1, 500, 500, .08, e, 8); n = touch_tick(.5, e, 8); OK(n == 1 && e[0].kind == TG_TAP && e[0].x == 500, "one tap, told once its wait is over");
  touch_reset(); touch_down(1, 100, 500, 0, 1, e, 8); touch_up(1, 100, 500, .08, e, 8); n = touch_down(1, 900, 500, .2, 1, e, 8); OK(n == 1 && e[0].kind == TG_TAP && e[0].x == 100, "two taps far apart are two taps"); touch_up(1, 900, 500, .25, e, 8); n = touch_tick(.6, e, 8); OK(n == 1 && e[0].kind == TG_TAP && e[0].x == 900, "the second of them");
  touch_reset(); touch_down(1, 500, 500, 0, 0, e, 8); n = touch_down(2, 700, 500, .05, 0, e, 8); OK(n == 1 && e[0].kind == TG_CANCEL, "a second finger drops the press"); OK(touch_move(1, 500, 100, .1, e, 8) == 0, "no drag with two"); OK(touch_up(2, 700, 500, .2, e, 8) == 0 && touch_up(1, 500, 100, .3, e, 8) == 0, "no tap from two"); touch_down(1, 5, 5, 1, 0, e, 8); n = touch_up(1, 5, 5, 1.1, e, 8); OK(n == 1 && e[0].kind == TG_TAP, "the next tap is a tap");
  printf("touch: %d checks, %d failed\n", checks, bad); return bad != 0; }
