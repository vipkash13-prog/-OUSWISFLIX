/* OUSWISFLIX: the daily check of the app's own server (.github/workflows/build.yml, job "server-check"): the requests
   as the app makes them (core/storyfmt.c, core/subtrfmt.c: the same code), and the answers read as the app reads them.
     probe req names|bonds|subs        the request's body on stdout
     probe check names|bonds|subs FILE the answer read: one line saying what came; exit 1 when it is not what the app needs
   The work asked about: Breaking Bad, eight of its characters (well known: every service knows its people and bonds). */
#include "core/storyfmt.h"
#include "core/subtrfmt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static StoryChar C[8]; static int NC;
static void cast(void) {
  static const char *const P[8][2] = { { "Walter White", "Bryan Cranston" }, { "Jesse Pinkman", "Aaron Paul" }, { "Skyler White", "Anna Gunn" },
    { "Hank Schrader", "Dean Norris" }, { "Marie Schrader", "Betsy Brandt" }, { "Walter White Jr.", "RJ Mitte" }, { "Saul Goodman", "Bob Odenkirk" }, { "Gus Fring", "Giancarlo Esposito" } };
  memset(C, 0, sizeof C); NC = 8;
  for (int i = 0; i < NC; i++) { snprintf(C[i].ch, sizeof C[i].ch, "%s", P[i][0]); snprintf(C[i].actor, sizeof C[i].actor, "%s", P[i][1]); C[i].order = i; C[i].eps = 62 - i * 5; } }
static const char *const LINES[5] = { "Where are you going?", "I'll be back before dinner.", "We need to talk about the money.", "Don't tell anyone, okay?", "Say my name." };
static char *slurp(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long z = ftell(f); fseek(f, 0, SEEK_SET); if (z < 0) { fclose(f); return NULL; }
  char *b = malloc((size_t)z + 1); if (!b) { fclose(f); return NULL; } *n = fread(b, 1, (size_t)z, f); b[*n] = 0; fclose(f); return b; }
int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "usage: probe req|check names|bonds|subs [file]\n"); return 2; }
  cast(); const char *what = argv[2];
  if (!strcmp(argv[1], "req")) { char *b = !strcmp(what, "names") ? storyfmt_request("Breaking Bad", "2008", 1, C, NC) : !strcmp(what, "bonds") ? storyfmt_rel_request("Breaking Bad", "2008", 1, C, NC, NULL) : subtrfmt_request(LINES, 5);
    if (!b) return 2; fputs(b, stdout); free(b); return 0; }
  if (argc < 4) return 2; size_t n = 0; char *body = slurp(argv[3], &n); if (!body) { printf("no answer\n"); return 1; }
  int ok = 0;
  if (!strcmp(what, "names")) { int got = storyfmt_answer(body, n, C, NC); printf("%d of %d names in Arabic", got, NC); if (got > 0) printf(" (%s: %s)", C[0].ch, C[0].arName); ok = got >= 7; }
  else if (!strcmp(what, "bonds")) { StoryLink l[STORY_MAXL]; int fs[STORY_MAXC], fe[STORY_MAXC]; int got = storyfmt_rel_answer(body, n, NC, l, STORY_MAXL, fs, fe); printf("%d bonds between the %d characters", got, NC); ok = got >= 5; }
  else { char *out[5] = { 0 }; int got = subtrfmt_answer(body, n, LINES, 5, out), ar = 0; for (int i = 0; i < 5; i++) if (out[i] && subtrfmt_has_arabic(out[i])) ar++;
    printf("%d of 5 subtitle lines in Arabic", ar); if (out[4]) printf(" (\"%s\")", out[4]); for (int i = 0; i < 5; i++) free(out[i]); ok = got == 5 && ar == 5; }
  printf("\n"); free(body); return ok ? 0 : 1; }
