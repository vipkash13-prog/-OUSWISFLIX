/* OUSWISFLIX (Majid 378): Private Cinema's moods with under ten picks, filled after Taste's own (and the pool's titles of
   the same kind, core/taste.c taste_row_fill) with TMDB's best rated titles of the same kind: the films and series of
   the mood's genres, by rating, each with its IMDb id (the cards and the streams go by it). Taste's engine is never
   asked or changed: this is only the cinema's fill, asked once a session for each mood (and language), kept */
#ifndef SB_CINEFILL_H
#define SB_CINEFILL_H
#include "core/stremio.h"
void  cinefill_ask(int mood);                        /* TMDB asked for the mood (TMD_*), once; nothing without a key */
int   cinefill_ready(int mood);                      /* 1 the answer is kept (titles or none), 0 asked or never asked */
int   cinefill_add(int mood, ItemList *out, int max); /* the kept titles after out's, none twice, none watched, in the
                                                         list or Not for me; how many added */
float cinefill_vote(const char *id);                 /* TMDB's rating of a title the fill gave, 0 otherwise */
#endif
