/* OUSWISFLIX: the seek bar's previews beside a playing film (core/seekprev.c may_fill): a TV reads only once the film
   has 30 s buffered and holding, stops under 15 s, and while the buffer drains; one reader at a time (not a torrent) */
#include "../../src/core/seekprev.c"
#include <stdio.h>
static int bad, n;
static void ck(int got, int want, const char *what) { n++; if (got != want) { bad++; printf("FAIL: %s: %d, wanted %d\n", what, got, want); } }
int main(void) {
  Ctx c; memset(&c, 0, sizeof c); c.playSince = -100; c.seekAt = -100; c.got = 30;
  double now = 1000;
  c.ahead = 10; c.prevAhead = 10; ck(may_fill(&c, now), 0, "10 s buffered: no reading");
  c.ahead = 20; c.prevAhead = 20; may_fill(&c, now); ck(may_fill(&c, now + 4), 0, "20 s buffered and holding 4 s: no reading yet (30 first)");
  c.ahead = 32; c.prevAhead = 31; may_fill(&c, now); ck(may_fill(&c, now + 4), 1, "32 s buffered and holding: one reader may read");
  c.prevAhead = 32; c.ahead = 25; ck(may_fill(&c, now + 5), 0, "the buffer draining (32 to 25): it stops");
  c.backUntil = 0; c.steadySince = 0; c.prevAhead = 14; c.ahead = 14; may_fill(&c, now + 30); ck(may_fill(&c, now + 34), 0, "14 s buffered and holding: no reading (under 15)");
  c.buffering = 1; c.ahead = 40; c.prevAhead = 40; ck(may_fill(&c, now + 60), 0, "the film stalling: it stops");
  c.buffering = 0; c.paused = 1; ck(may_fill(&c, now + 61), 1, "paused: it reads");
  if (bad) { printf("seekprev: %d of %d failed\n", bad, n); return 1; } printf("seekprev: %d cases passed\n", n); return 0; }
