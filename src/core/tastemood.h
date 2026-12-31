/* core/tastemood.h: a title's moods from its genres (TMDB's films' and series' ids, in TMDB's order: the leading ones
   first), its keywords, length and rating. OUSWISFLIX: a mood the Private Cinema and Discover's pills show is a title's
   own, never one a side genre gave it: a cartoon or a children's title never Romantic, Action, Thrill, Mystery, Scary,
   Epic or True story, and no action, crime, horror or mystery title Romantic, no comedy Scary or Thrill (Majid, 365: Romantic brought animated comedies).
   Header only, so tests/tastemood reads the very rule. The awards' mark is core/taste.c's (it needs its lists). */
#pragma once
#include "core/taste.h"

static inline int tm_has(const unsigned short *g, int n, int x) { for (int i = 0; i < n; i++) if (g[i] == x) return 1; return 0; }
static inline int tm_lead(const unsigned short *g, int n, int x) { for (int i = 0; i < n && i < 2; i++) if (g[i] == x) return 1; return 0; } /* (one of the two leading genres) */
static inline int tm_kidsish(const unsigned short *g, int n) { return tm_has(g, n, 16) || tm_has(g, n, 10751) || tm_has(g, n, 10762); } /* (a cartoon, a family or a children's title) */

static inline unsigned tm_mood_bits(char ty, const unsigned short *gen, int ng, int runtime, float vote, const int *kw, int nkw) {
  #define G(x) tm_has(gen, ng, x)
  #define L(x) tm_lead(gen, ng, x)
  int series = ty == 's', kids = G(10751) || G(10762), anim = G(16), kidsish = tm_kidsish(gen, ng), first = ng > 0 ? gen[0] : 0;
  int funny = G(35), horror = G(27), thr = G(53), crime = G(80), myst = G(9648), war = G(10752) || G(10768), drama = G(18), doc = G(99);
  int sci = G(878) || G(10765), act = G(28) || G(10759), rom = G(10749);
  int truek = 0; for (int k = 0; k < nkw; k++) truek |= kw[k] == 9672 || kw[k] == 5565; /* (based on a true story, biography) */
  unsigned m = 1u << TMD_SURPRISE;
  /* the Private Cinema's moods: no cartoon or children's title in the grown-up ones, no side genre bringing a title of
     another kind (TMDB's order is not always the leading genre first: La La Land is Comedy, Drama, Romance, Music) */
  int hard = first == 28 || first == 12 || first == 14 || first == 878 || first == 80 || first == 27 || first == 53 || first == 10752 || first == 10759 || first == 10765 || first == 9648 || first == 99;
  if (funny && !horror && !doc && !thr && first != 80) m |= 1u << TMD_FUNNY;
  if (act && !kidsish && first != 35 && first != 10749) m |= 1u << TMD_ACTION;
  if ((thr || myst || (crime && act)) && !funny && !kidsish && !horror && !rom) m |= 1u << TMD_THRILL; /* (a horror title is Scary's alone) */
  if (myst && !funny && !kidsish && !horror) m |= 1u << TMD_MIND;
  if (rom && ((first == 10749 && !funny) || drama) && !kidsish && !hard && !horror && !thr && !crime && !war) m |= 1u << TMD_ROMANCE; /* (OUSWISFLIX, Majid 372: romance its leading genre, or romance with drama; a romantic comedy without drama is Funny's) */ /* (a comedy first with only a love story: Funny's; a comedy with drama and love, such as La La Land, Romantic too) */ /* (a series: TMDB gives series no Romance, its love story comes from its keywords, after its genres) */
  if (horror && !kidsish && !funny) m |= 1u << TMD_SCARY;
  if ((L(12) || L(14) || L(10765) || L(36) || L(10752) || L(10768)) && !horror && !thr && !crime && !myst && !kidsish && first != 35 && vote >= 7 && (series || runtime >= 125)) m |= 1u << TMD_EPIC; /* (OUSWISFLIX, Majid 372: epic, history, fantasy and war, in films and series; no crime, police or investigation (Mystery)) */ /* (grand adventure, fantasy or history leading; no thriller, horror or crime: a police series is no epic, and a series' «Action & Adventure» alone, most of them procedurals, makes none) */
  if ((truek || doc || G(36)) && !kidsish) m |= 1u << TMD_TRUE;
  if ((funny || G(10402) || kids || anim) && !hard && !horror && !thr && !crime && !war && !doc && vote >= 6.5f) m |= 1u << TMD_FEELGOOD; /* (light: a comedy, a musical, a family film; no epic or tragedy) */
  /* the other pills (Discover), as they were */
  if ((crime || horror || war || (thr && drama)) && !funny && !kids && !anim) m |= 1u << TMD_DARK;
  if (drama && !horror && !thr && !crime && !myst && !war && vote >= 7) m |= 1u << TMD_HEART;
  if (crime) m |= 1u << TMD_CRIME;
  if (sci) m |= 1u << TMD_SCIFI;
  if (anim) m |= 1u << TMD_ANIM;
  if (kids && !horror) m |= 1u << TMD_FAMILY;
  #undef G
  #undef L
  return m; }

/* OUSWISFLIX (Majid 376: «غيره» silent on Romantic, one pick): the Private Cinema fills a mood that has under ten picks
   of its own with titles of the same kind, after its own: this rule, looser (no rating, length or keyword), with the
   lines Majid drew kept (a romantic comedy without drama Funny's, no crime or investigation Epic, no cartoon in the
   grown-up moods). Discover's pills and For you keep tm_mood_bits alone */
static inline int tm_mood_loose(int mood, char ty, const unsigned short *gen, int ng) {
  #define G(x) tm_has(gen, ng, x)
  #define L(x) tm_lead(gen, ng, x)
  (void)ty; int kidsish = tm_kidsish(gen, ng), first = ng > 0 ? gen[0] : 0;
  int funny = G(35), horror = G(27), thr = G(53), crime = G(80), myst = G(9648), war = G(10752) || G(10768), drama = G(18), doc = G(99);
  int act = G(28) || G(10759), rom = G(10749), r = 0;
  switch (mood) {
    case TMD_ROMANCE: r = rom && (drama || !funny) && !kidsish && !horror && !thr && !crime && !war; break;
    case TMD_EPIC: r = (L(12) || L(14) || L(10765) || L(36) || L(10752) || L(10768)) && !horror && !thr && !crime && !myst && !kidsish && first != 35; break;
    case TMD_TRUE: r = (doc || G(36) || (drama && war)) && !kidsish; break;   /* (a documentary, history, a war drama) */
    case TMD_MIND: r = (myst || (crime && drama)) && !funny && !kidsish && !horror; break;
    case TMD_ACTION: r = (act || L(12)) && !kidsish && first != 35 && first != 10749; break;
    case TMD_THRILL: r = (thr || myst || crime) && !funny && !kidsish && !horror; break;
    case TMD_FUNNY: r = funny && !horror; break;
    case TMD_SCARY: r = (horror || (thr && myst)) && !kidsish && !funny; break;
    case TMD_FEELGOOD: r = (funny || G(10402) || G(10751) || G(10762) || G(16) || (rom && !drama)) && !horror && !thr && !crime && !war && !doc; break;
    case TMD_SURPRISE: r = 1; break; }
  #undef G
  #undef L
  return r; }
