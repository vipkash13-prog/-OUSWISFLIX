/* OUSWISFLIX: Private Cinema's own choices (screens/cinema.c is their user; tests/cinepick drives them): pure work on
   data handed in, no store, no network, no screen.
   - The stars of a person's taste: the cast of the titles they watched (TMDB's billing order, the first few of each),
     counted across those titles; the most frequent first, then the one met first.
   - The moods the cinema shows, in its own words, each one of Taste's moods (core/taste.h): no second engine.
   - Why a pick was chosen, from what Taste says of it (its source, a cold start). */
#ifndef SB_CINEPICK_H
#define SB_CINEPICK_H
#include "core/credits.h"
#define CP_MAXSTARS 24
typedef struct { int tid, n, first; char name[128], img[300]; } CpStar;
typedef struct { CpStar s[CP_MAXSTARS]; int n, titles; } CpStars;
void cp_stars_clear(CpStars *t);
/* one watched title's people (order: when it was watched, newest 0): its first `top` billed actors counted once each */
void cp_stars_add(CpStars *t, const Credit *c, int n, int top, int order);
/* the stars worth showing: met in two titles or more first, the most frequent first, then the newest met; how many */
int  cp_stars_rank(CpStars *t);

#define CP_NMOODS 10
int  cp_mood_engine(int i);            /* Taste's mood (TMD_*) at the cinema's place i, -1 outside */
const char *cp_mood_words(int i);      /* its words in English (the i18n key), NULL outside */
int  cp_mood_place(int engineMood);    /* the place of a Taste mood in the cinema, -1 none */

/* the reason line's words (an i18n key) for a pick: src as core/taste.c keeps it (0 For you, 1-2 near what was
   watched, 3 a hidden gem, 4 new), cold: the profile's taste not known yet */
const char *cp_reason_key(int src, int cold);
#endif
