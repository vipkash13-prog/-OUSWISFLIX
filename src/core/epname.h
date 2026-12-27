/* OUSWISFLIX: an episode "name" that is only its number, in any of the shapes the addons give it ("Episode 10", "Ep. 10",
   "E10", "Episode #10", "الحلقة 10", "S01E02", "S1 E2", "1x02", "Season 1 Episode 2", "2. Season 1 Episode 2",
   "الموسم 1 الحلقة 2", a bare "2"): no name at all (the app's own "Episode {n}" in the viewer's language stands
   instead: «الحلقة 2», never "Episode 10: Episode 10") */
#ifndef SB_EPNAME_H
#define SB_EPNAME_H
#include <ctype.h>
#include <string.h>
#include <strings.h>
static inline const char *ep__sp(const char *p) { while (*p == ' ' || *p == '#' || *p == '.' || *p == '-' || *p == ':' || *p == ',' || *p == '_' || *p == '|' || *p == '/') p++; return p; }
static inline const char *ep__num(const char *p) { if (!isdigit((unsigned char)*p)) return NULL; while (isdigit((unsigned char)*p)) p++; return p; }
/* one word from the list, then (spaces, signs) a number: the place after it, else NULL */
static inline const char *ep__word_num(const char *p, const char *const *W) {
  for (int i = 0; W[i]; i++) { size_t n = strlen(W[i]); if (strncasecmp(p, W[i], n)) continue;
    const char *q = ep__num(ep__sp(p + n)); if (q) return q; }
  return NULL; }
static inline int ep_generic(const char *s) {
  static const char *const SEASON[] = { "\xd8\xa7\xd9\x84\xd9\x85\xd9\x88\xd8\xb3\xd9\x85", "\xd9\x85\xd9\x88\xd8\xb3\xd9\x85", "season", "temporada", "saison", "staffel", "s", NULL };
  static const char *const EP[] = { "\xd8\xa7\xd9\x84\xd8\xad\xd9\x84\xd9\x82\xd8\xa9", "\xd8\xad\xd9\x84\xd9\x82\xd8\xa9", "episode", "episodio", "\xc3\xa9pisode", "folge", "ep", "e", NULL };
  if (!s) return 1; while (*s == ' ') s++; if (!*s) return 1;
  const char *p = s, *q;
  /* a number before it ("2. Season 1 Episode 2", "2 - S01E02"): kept only when something follows */
  if ((q = ep__num(p))) { const char *e = q; const char *r = ep__sp(q); if (!*r) { while (*q == ' ') q++; return !*q && e - p <= 3; } /* (a bare number: 3 digits at most, never a name like "1984") */ if (r != q) p = r; }
  /* "Season 1 Episode 2", "S01E02", "S1 E2", "الموسم 1 الحلقة 2"; "1x02"; or the episode alone */
  if ((q = ep__word_num(p, SEASON))) { q = ep__sp(q); const char *r = ep__word_num(q, EP); if (r) p = r; else return 0; }
  else if ((q = ep__num(p)) && (*q == 'x' || *q == 'X') && ep__num(q + 1)) p = ep__num(q + 1);
  else if ((q = ep__word_num(p, EP))) p = q;
  else return 0;
  while (*p == ' ' || *p == '.') p++;
  return !*p; }
#endif
