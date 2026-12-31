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
  /* OUSWISFLIX: saved previews (2026-12-31): a TV never reads for the scrub, stops its background for the film at the
     first refusal, or when the film waits just after a background read, and reads slower than the film */
  { Ctx f; memset(&f, 0, sizeof f); int nk = 720; f.nk = nk; f.kt = calloc(nk, sizeof *f.kt); f.e = calloc(nk, sizeof *f.e); for (int i = 0; i < nk; i++) f.kt[i] = i * 10.0;
    f.dur = 7200; f.slot = 10; f.pos = 1000; f.ahead = 40; f.focusOn = 1; f.focusT = 5000; f.dir = 1;
    int fo = 1, k = pick(&f, &fo); ck(fo, 0, "a TV scrubbing: no read is for the remote's place");
    ck(k >= 0 && fabs(f.kt[k] - 5000) > 60, 1, "a TV scrubbing: nothing picked around the remote's place");
    f.focusOn = 0; k = pick(&f, &fo); ck(k >= 0 && fabs(f.kt[k] - f.pos) <= 40, 1, "the background starts from where it plays");
    f.paused = 1; k = pick(&f, &fo); ck(fo, 0, "paused: what's around it is read as background"); f.paused = 0;
    free(f.kt); free(f.e); }
  { Ctx f; memset(&f, 0, sizeof f); pthread_cond_init(&f.cv, NULL); f.got = 26; f.okReads = 26;
    went_busy(&f, "test refusal"); ck(f.bgOff, 1, "a refusal (HTTP 509) beside the film: the background stops for it");
    ck(f.backUntil > 0, 0, "a refusal: no retry planned"); ck(f.failRow, 0, "a refusal: no retries counted");
    Ctx t; memset(&t, 0, sizeof t); pthread_cond_init(&t.cv, NULL); t.tor = 1; went_busy(&t, "test torrent"); ck(t.bgOff, 0, "a torrent: as before (waits, not stopped)"); }
  { Ctx f; memset(&f, 0, sizeof f); snprintf(f.key, sizeof f.key, "tt1|ep|3600000000|7200"); /* (4 Mbit/s) */
    pace_after(&f, 250000); double w = f.nextBgAt - f.lastReadAt; ck(w > 1.9 && w < 2.1, 1, "250 KB beside a 4 Mbit/s film: the next read waits 2 s (a quarter of its rate)");
    f.paused = 1; f.nextBgAt = 0; pace_after(&f, 250000); ck(f.nextBgAt > 0, 0, "paused: no wait");
    f.paused = 0; snprintf(f.key, sizeof f.key, "tt1|ep|0|0"); pace_after(&f, 125000); w = f.nextBgAt - f.lastReadAt; ck(w > 0.9 && w < 1.1, 1, "an unknown rate: 1 Mbit/s at most"); }
  { Ctx f; memset(&f, 0, sizeof f); pthread_mutex_init(&f.mu, NULL); pthread_cond_init(&f.cv, NULL); f.slot = 10; double t0 = mono();
    f.lastReadAt = t0 - 2; f.lastTick = t0 - 1; f.pos = 100; ctx_state(&f, 100, 7200, 5, 1, 0); f.bufSince = t0 - 5; ctx_state(&f, 100, 7200, 5, 1, 0);
    ck(f.bgOff, 2, "the film waits 4 s or more just after a background read: the background stops for it");
    Ctx g; memset(&g, 0, sizeof g); pthread_mutex_init(&g.mu, NULL); pthread_cond_init(&g.cv, NULL); g.slot = 10; g.lastReadAt = t0 - 60; g.lastTick = t0 - 1; g.pos = 100;
    ctx_state(&g, 100, 7200, 5, 1, 0); g.bufSince = t0 - 5; ctx_state(&g, 100, 7200, 5, 1, 0); ck(g.bgOff, 0, "the film waits with no background read near it: not stopped");
    Ctx p; memset(&p, 0, sizeof p); p.prep = 1; p.ahead = -1; p.playSince = -100; p.seekAt = -100; cur = &f; ck(may_fill(&p, t0 + 100), 0, "the film's background stopped: the next episode's stops too");
    f.bgOff = 0; f.buffering = 0; f.ahead = 40; ck(may_fill(&p, t0 + 100), 1, "the film's background on and its buffer good: the next episode's may read");
    f.bgOff = 1; ck(sp_done(), 1, "stopped: nothing more will be made"); cur = NULL; }
  if (bad) { printf("seekprev: %d of %d failed\n", bad, n); return 1; } printf("seekprev: %d cases passed\n", n); return 0; }
