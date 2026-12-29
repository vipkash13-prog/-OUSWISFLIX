/* tests/cinepick: Private Cinema's choices (src/core/cinepick.c) on fixed data */
#include "core/cinepick.h"
#include "core/taste.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static Credit mk(int tid, const char *name, int kind, const char *img) { Credit c; memset(&c, 0, sizeof c); c.tid = tid; c.kind = kind; snprintf(c.name, sizeof c.name, "%s", name); snprintf(c.img, sizeof c.img, "%s", img); return c; }
int main(void) {
  CpStars t; cp_stars_clear(&t);
  /* three titles watched, newest first: Hall in two of them, a director never counted, a crew line without a name skipped */
  Credit a[] = { mk(10, "Michael C. Hall", CRED_CAST, "/h.jpg"), mk(11, "Jennifer Carpenter", CRED_CAST, "/c.jpg"), mk(90, "A Director", CRED_DIRECTOR, "/d.jpg"), mk(12, "", CRED_CAST, "") };
  Credit b[] = { mk(20, "Someone Else", CRED_CAST, ""), mk(10, "Michael C. Hall", CRED_CAST, "") };
  Credit c[] = { mk(30, "Third Lead", CRED_CAST, "/t.jpg"), mk(31, "Fourth", CRED_CAST, "/f.jpg"), mk(10, "Michael C. Hall", CRED_CAST, "/h.jpg") };
  cp_stars_add(&t, a, 4, 6, 0); cp_stars_add(&t, b, 2, 6, 1); cp_stars_add(&t, c, 3, 2, 2); /* (the third: only its first two billed) */
  int n = cp_stars_rank(&t);
  CHECK(t.titles == 3, "three titles counted, got %d", t.titles);
  CHECK(n == 5, "five stars (no director, no nameless line, the third title's third actor left out), got %d", n);
  CHECK(t.s[0].tid == 10 && t.s[0].n == 2, "the star met twice comes first, got %d (%d)", t.s[0].tid, t.s[0].n);
  CHECK(t.s[1].tid == 11, "then the newest met with a face, got %d", t.s[1].tid);
  int dir = 0; for (int i = 0; i < n; i++) if (t.s[i].tid == 90) dir = 1; CHECK(!dir, "a director is not one of the stars");
  int blank = -1, face3 = -1; for (int i = 0; i < n; i++) { if (t.s[i].tid == 20) blank = i; if (t.s[i].tid == 30) face3 = i; }
  CHECK(face3 >= 0 && blank > face3, "a face before a blank one among those met once (%d, %d)", face3, blank);
  /* full: the oldest met once makes room for a newer one, the ones met twice stay */
  CpStars f; cp_stars_clear(&f); for (int i = 0; i < CP_MAXSTARS; i++) { Credit x = mk(100 + i, "Actor", CRED_CAST, ""); cp_stars_add(&f, &x, 1, 6, i); }
  Credit again = mk(100, "Actor", CRED_CAST, ""); cp_stars_add(&f, &again, 1, 6, 30); Credit late = mk(999, "Late", CRED_CAST, ""); cp_stars_add(&f, &late, 1, 6, 0);
  int has999 = 0, has100 = 0; for (int i = 0; i < f.n; i++) { if (f.s[i].tid == 999) has999 = 1; if (f.s[i].tid == 100) has100 = 1; }
  CHECK(f.n == CP_MAXSTARS && has999 && has100, "full list: room made for the newer one, the twice-met kept (%d %d %d)", f.n, has999, has100);
  /* the moods: Taste's own, each once, in the approved order */
  CHECK(cp_mood_engine(0) == TMD_MIND && cp_mood_engine(1) == TMD_ACTION && cp_mood_engine(9) == TMD_SURPRISE, "the approved order");
  CHECK(cp_mood_engine(10) == -1 && cp_mood_words(-1) == NULL, "outside the list");
  for (int i = 0; i < CP_NMOODS; i++) { CHECK(cp_mood_place(cp_mood_engine(i)) == i, "mood %d found at its place", i); for (int j = i + 1; j < CP_NMOODS; j++) CHECK(cp_mood_engine(i) != cp_mood_engine(j), "moods %d and %d differ", i, j); }
  CHECK(cp_mood_place(TMD_FORYOU) == -1 && cp_mood_place(TMD_MORE) == -1, "For you and More are not moods of the cinema");
  /* the reasons */
  CHECK(strstr(cp_reason_key(0, 1), "until we learn"), "a cold start says so");
  CHECK(strstr(cp_reason_key(3, 0), "hidden gem") && strstr(cp_reason_key(4, 0), "new") && strstr(cp_reason_key(1, 0), "close to") && strstr(cp_reason_key(0, 0), "your taste"), "each source its words");
  printf("%s: %d failed\n", fails ? "cinepick FAILED" : "cinepick ok", fails); return fails ? 1 : 0;
}
