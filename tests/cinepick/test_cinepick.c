#include <stdlib.h>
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
  /* films and series in turn: the page's own kind first, each kind in the engine's order, nothing added or dropped */
  { int ser[] = { 0, 0, 0, 1, 0, 1 }, o[6]; int n = cp_turns(ser, 6, 1, o);
    CHECK(n == 6 && o[0] == 3 && o[1] == 0 && o[2] == 5 && o[3] == 1 && o[4] == 2, "series page: a series first, then in turn (got %d: %d %d %d %d %d %d)", n, o[0], o[1], o[2], o[3], o[4], o[5]);
    n = cp_turns(ser, 6, 0, o); CHECK(n == 6 && o[0] == 0 && o[1] == 3 && o[2] == 1 && o[3] == 5 && o[4] == 2 && o[5] == 4, "films page: a film first, then in turn");
    int all[] = { 0, 0, 0 }; n = cp_turns(all, 3, 1, o); CHECK(n == 3 && o[0] == 0 && o[1] == 1 && o[2] == 2, "only films: their own order, none invented");
    n = cp_turns(all, 0, 1, o); CHECK(n == 0, "nothing in, nothing out");
    int seen[6] = { 0 }; n = cp_turns(ser, 6, 1, o); for (int i = 0; i < n; i++) seen[o[i]]++; int once = 1; for (int i = 0; i < 6; i++) once &= seen[i] == 1; CHECK(once, "each pick exactly once"); }
  /* the stars of the day: a history of 24 faces (the strongest met in 3 titles, three in 2, the rest once), days in a row
     the way screens/cinema.c keeps them: the five shown each day remembered with that day */
  { CpStars h; cp_stars_clear(&h);
    for (int i = 0; i < 24; i++) { CpStar *x = &h.s[h.n++]; x->tid = 500 + i; x->n = i == 0 ? 3 : i < 4 ? 2 : 1; x->first = i % 16; snprintf(x->name, sizeof x->name, "Star %d", i); snprintf(x->img, sizeof x->img, "/s%d.jpg", i); }
    cp_stars_rank(&h);
    int sT[64], sD[64], ns = 0, shown[40][5] = { { 0 } }, everShown[24] = { 0 }, ok = 1, stable = 1, anchor = 1, back = 0;
    for (int day = 100; day < 112; day++) { int o[CP_MAXSTARS], o2[CP_MAXSTARS];
      int n = cp_stars_day(&h, day, sT, sD, ns, 4, o); int n2 = cp_stars_day(&h, day, sT, sD, ns, 4, o2);
      stable &= n == n2 && !memcmp(o, o2, sizeof(int) * (size_t)n); anchor &= n == 24 && o[0] == 0;
      for (int p = 0; p < 5; p++) { int tid = h.s[o[p]].tid; shown[day - 100][p] = tid; everShown[tid - 500] = 1;
        if (p > 0) for (int back2 = 1; back2 <= 2 && day - back2 >= 100; back2++) for (int q = 1; q < 5; q++) if (shown[day - 100 - back2][q] == tid) ok = 0;
        int f = -1; for (int i = 0; i < ns; i++) if (sT[i] == tid) f = i; if (f < 0 && ns < 64) { f = ns++; sT[f] = tid; } if (f >= 0) sD[f] = day; }
      if (day >= 103) for (int q = 1; q < 5; q++) back |= shown[day - 100][q] >= 501 && shown[day - 100][q] <= 503; }
    int all = 1; for (int i = 0; i < 24; i++) all &= everShown[i];
    if (getenv("CP_DUMP")) for (int d = 0; d < 12; d++) { for (int p = 0; p < 5; p++) printf("%d ", shown[d][p] - 500); printf("\n"); }
    CHECK(anchor, "stars of the day: the highest-scored one first every day");
    CHECK(ok, "stars of the day: none of the four shown again within two days");
    CHECK(stable, "stars of the day: the same day, the same order (nothing at random)");
    CHECK(all, "stars of the day: twelve days go through the whole history");
    CHECK(back, "stars of the day: the strong ones (met in two titles) come back after their rest");
    /* the history changes: a new highest one takes the first place */
    CpStars h2 = h; for (int i = 0; i < h2.n; i++) if (h2.s[i].tid == 505) h2.s[i].n = 4; cp_stars_rank(&h2); int o[CP_MAXSTARS]; cp_stars_day(&h2, 112, sT, sD, ns, 4, o);
    CHECK(h2.s[o[0]].tid == 505 && h2.s[o[0]].n == 4, "stars of the day: the first place follows the history (%d)", h2.s[o[0]].tid);
    /* a short history: all of it shown, those shown longest ago first, none twice */
    CpStars sm; cp_stars_clear(&sm); for (int i = 0; i < 4; i++) { CpStar *x = &sm.s[sm.n++]; x->tid = 900 + i; x->n = 1; x->first = i; }
    int st2[2] = { 901, 902 }, sd2[2] = { 111, 110 }, o3[CP_MAXSTARS]; int n3 = cp_stars_day(&sm, 112, st2, sd2, 2, 4, o3);
    int seen4[4] = { 0 }; for (int i = 0; i < n3; i++) seen4[o3[i]]++;
    CHECK(n3 == 4 && o3[0] == 0 && o3[1] == 3 && o3[2] == 2 && o3[3] == 1 && seen4[0] == 1 && seen4[1] == 1 && seen4[2] == 1 && seen4[3] == 1, "stars of the day: a short history, rested first, then the one shown longest ago (%d %d %d %d)", o3[0], o3[1], o3[2], o3[3]);
    CpStars none; cp_stars_clear(&none); CHECK(cp_stars_day(&none, 112, NULL, NULL, 0, 4, o3) == 0, "stars of the day: no history, nothing"); }
  { /* OUSWISFLIX: a star's name in Arabic letters where no source has it in Arabic: only Arabic letters come out */
    static const char *const in[][2] = { { "Cillian Murphy", "كيليان مورفي" }, { "Bryan Cranston", "بريان كرانستون" }, { "Robert Downey Jr.", "روبرت داوني جونيور" },
      { "Christian Bale", "كريستيان بيل" }, { "Kate Winslet", "كيت وينسليت" }, { "Penélope Cruz", "بينيلوب كروز" }, { "Song Kang-ho", "سونغ كانغ هو" }, { "", "" } };
    for (int i = 0; in[i][0][0]; i++) { char o[160]; cp_ar_letters(in[i][0], o, sizeof o); CHECK(!strcmp(o, in[i][1]), "Arabic letters: %s -> %s (got %s)", in[i][0], in[i][1], o);
      int latin = 0; for (const char *q = o; *q; q++) if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z')) latin = 1; CHECK(!latin, "Arabic letters: no Latin letter left in %s", o); }
    char sm2[8]; int ln = cp_ar_letters("Benedict Cumberbatch", sm2, sizeof sm2); CHECK(ln < (int)sizeof sm2 && (int)strlen(sm2) == ln, "Arabic letters: a short buffer is never overrun (%d)", ln);
    char e2[16]; CHECK(cp_ar_letters(NULL, e2, sizeof e2) == 0 && !e2[0], "Arabic letters: no name, nothing"); }
  printf("%s: %d failed\n", fails ? "cinepick FAILED" : "cinepick ok", fails); return fails ? 1 : 0;
}
