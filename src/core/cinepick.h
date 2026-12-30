/* OUSWISFLIX: Private Cinema's own choices (screens/cinema.c is their user; tests/cinepick drives them): pure work on
   data handed in, no store, no network, no screen.
   - The stars of a person's taste: the cast of the titles they watched (TMDB's billing order, the first few of each),
     counted across those titles; the most frequent first, then the one met first.
   - The moods the cinema shows, in its own words, each one of Taste's moods (core/taste.h): no second engine.
   - Why a pick was chosen, from what Taste says of it (its source, a cold start). */
#ifndef SB_CINEPICK_H
#define SB_CINEPICK_H
#include "core/credits.h"
#define CP_MAXSTARS 32
typedef struct { int tid, n, first; char name[128], img[300]; } CpStar;
typedef struct { CpStar s[CP_MAXSTARS]; int n, titles; } CpStars;
void cp_stars_clear(CpStars *t);
/* one watched title's people (order: when it was watched, newest 0): its first `top` billed actors counted once each */
void cp_stars_add(CpStars *t, const Credit *c, int n, int top, int order);
/* the stars worth showing: met in two titles or more first, the most frequent first, then the newest met; how many */
int  cp_stars_rank(CpStars *t);

/* the day's order of the stars (t ranked by cp_stars_rank): the first is the highest-scored one of the history, whatever
   was shown before; the next `fresh` are those not shown on the two days before `today` (seenTid/seenDay: when each was
   last shown, a day number), the strongest first and the longer rested ahead of the lately shown; never one at random,
   so the same inputs give the same order. Short of rested ones, those shown longest ago fill the places. The rest
   after, in their ranked order. out gets indices into t->s; returns t->n */
int cp_stars_day(const CpStars *t, int today, const int *seenTid, const int *seenDay, int nseen, int fresh, int *out);

#define CP_NMOODS 10
int  cp_mood_engine(int i);            /* Taste's mood (TMD_*) at the cinema's place i, -1 outside */
const char *cp_mood_words(int i);      /* its words in English (the i18n key), NULL outside */
int  cp_mood_place(int engineMood);    /* the place of a Taste mood in the cinema, -1 none */

/* the reason line's words (an i18n key) for a pick: src as core/taste.c keeps it (0 For you, 1-2 near what was
   watched, 3 a hidden gem, 4 new), cold: the profile's taste not known yet */
const char *cp_reason_key(int src, int cold);
/* a mood's picks, films and series in turn (Watch mood shows one at a time: a row of the best scores is often all one
   kind): series[i] says whether pick i is a series; out gets the new order, the page's own kind first (seriesFirst), each
   kind kept in the engine's order, the rest of the longer kind after the shorter runs out. Only the mood's own picks: none
   added, none dropped. Returns n */
int cp_turns(const int *series, int n, int seriesFirst, int *out);
/* OUSWISFLIX: a name in Latin letters written in Arabic letters, as it sounds (the stars' names where no source has them
   in Arabic): the usual spelling of common first names, else letter by letter by English sounds. Only Arabic letters,
   spaces and digits come out. Returns the length written */
int cp_ar_letters(const char *latin, char *out, int cap);
#endif
