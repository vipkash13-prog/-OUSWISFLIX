/* OUSWISFLIX: an episode "name" that is only its number ("Episode 10", "Ep. 10", "E10", "Episode #10", "الحلقة 10"):
   no name at all (the app's own "Episode {n}" in the viewer's language stands instead, never "Episode 10: Episode 10") */
#ifndef SB_EPNAME_H
#define SB_EPNAME_H
#include <ctype.h>
#include <string.h>
#include <strings.h>
static inline int ep_generic(const char *s) {
  if (!s) return 1; while (*s == ' ') s++; if (!*s) return 1;
  static const char *const P[] = { "\xd8\xa7\xd9\x84\xd8\xad\xd9\x84\xd9\x82\xd8\xa9", "\xd8\xad\xd9\x84\xd9\x82\xd8\xa9", "episode", "episodio", "\xc3\xa9pisode", "folge", "ep.", "ep", "e", NULL };
  for (int i = 0; P[i]; i++) { size_t n = strlen(P[i]); if (strncasecmp(s, P[i], n)) continue;
    const char *p = s + n; while (*p == ' ' || *p == '#' || *p == '.' || *p == '-' || *p == ':') p++;
    if (!isdigit((unsigned char)*p)) continue; while (isdigit((unsigned char)*p)) p++; while (*p == ' ') p++; if (!*p) return 1; }
  return 0; }
#endif
