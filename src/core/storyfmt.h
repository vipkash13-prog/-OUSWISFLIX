#ifndef SB_STORYFMT_H
#define SB_STORYFMT_H
/* OUSWISFLIX: the plain parts of the Story World (core/storyw.c, screens/storyw.c), kept apart so they are tested on
   their own (tests/storyw): a title's characters picked from TMDB's credits, the request that asks Gemini (the free
   key the app already has) for their names in Arabic letters and a short spoiler-free introduction, its answer read
   back, the places on the map, the remote's move from one face to the next, and an actor's other works. */
#include <stddef.h>

#define STORY_MAXC 17   /* the faces on the map: one in the middle, six round it, ten on the outer ring */
#define STORY_MAXW 8    /* an actor's other works on the character's card */
typedef struct {
  int tid, eps, order, tier;   /* tid: TMDB's person; eps: the episodes the part is in (a series; 0 a film); tier: 1 the hero, 2 main, 3 the rest (0 not known yet) */
  char ch[128], actor[128], img[300];      /* the part and the actor as TMDB writes them (not shown in Arabic), the photo's address ("" none) */
  char arName[160], arActor[160], bio[1200]; /* Gemini's: in Arabic letters (each "" until it answers, or when it does not know) */
} StoryChar;
typedef struct { int id, tv; double votes; char title[200], poster[300]; } StoryWork; /* a work of the actor's: TMDB's id, a series or not, its votes (the order), its name (TMDB's in Arabic when it has one), its poster */

int   storyfmt_has_arabic(const char *s);
/* the characters of a credits answer (a film's /credits, a series' /aggregate_credits): parts with a name only (no
   "Himself"), each once, a series' by the episodes they are in, a film's in billing order; at most max. Their count */
int   storyfmt_cast(const char *json, size_t len, int series, StoryChar *out, int max);
/* the request's JSON body (Gemini generateContent) for the n characters: malloc'd, NULL when it can't be made */
char *storyfmt_request(const char *title, const char *year, int series, const StoryChar *c, int n);
/* Gemini's answer into the characters (arName, arActor, bio, tier): how many came back with a name in Arabic, -1 when
   the answer can't be read. A name or a word without Arabic letters is left out, never kept in English */
int   storyfmt_answer(const char *body, size_t len, StoryChar *c, int n);
/* the answer as kept on the device (the "characters" list alone) and read back: the same as storyfmt_answer */
char *storyfmt_keep(const StoryChar *c, int n);
int   storyfmt_restore(const char *kept, size_t len, StoryChar *c, int n);
/* the map: where each face goes (its centre) and its size, on a 1920 x 1080 page; the first in the middle */
void  storyfmt_layout(int n, float cx, float cy, float *x, float *y, float *d);
/* the remote: from face cur in direction (dx, dy) (screen units: right +x, down +y), the next face, or cur when none */
int   storyfmt_nav(const float *x, const float *y, int n, int cur, int dx, int dy);
/* an actor's other works from /person/{id}/combined_credits: with a poster, not the title itself (skipId), by votes */
int   storyfmt_works(const char *json, size_t len, int skipId, int skipTv, StoryWork *out, int max);
#endif
