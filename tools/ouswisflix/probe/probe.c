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
/* a real work, as the TV asks about it (core/storyw.c): its cast from TMDB's credits answer, its Wikipedia text
     probe cast CREDITS SERIES                         how many characters the map has
     probe wreq names|bonds CREDITS SERIES TITLE YEAR [WIKI]   the request's body
     probe wcheck names|bonds CREDITS SERIES ANSWER    the answer read for that cast
     probe wiki qid|pick|site|text FILE [LANG]         Wikidata / Wikipedia, read as the TV reads them */
static StoryChar W[STORY_MAXC]; static int NW;
static int wcast(const char *f, int series) { size_t n = 0; char *b = slurp(f, &n); if (!b) return 0; NW = storyfmt_cast(b, n, series, W, STORY_MAXC); free(b); return NW; }
static int work(int argc, char **argv) {
  if (!strcmp(argv[1], "cast") && argc >= 4) { printf("%d\n", wcast(argv[2], atoi(argv[3]))); return 0; }
  if (!strcmp(argv[1], "wreq") && argc >= 7) { if (!wcast(argv[3], atoi(argv[4]))) return 2; size_t wl = 0; char *wk = argc >= 8 ? slurp(argv[7], &wl) : NULL; if (wk && !wl) { free(wk); wk = NULL; }
    char *b = !strcmp(argv[2], "names") ? storyfmt_request(argv[5], argv[6], atoi(argv[4]), W, NW) : storyfmt_rel_request(argv[5], argv[6], atoi(argv[4]), W, NW, wk); free(wk); if (!b) return 2; fputs(b, stdout); free(b); return 0; }
  if (!strcmp(argv[1], "wcheck") && argc >= 6) { if (!wcast(argv[3], atoi(argv[4]))) return 2; size_t n = 0; char *body = slurp(argv[5], &n); if (!body) { printf("no answer\n"); return 1; }
    int ok; if (!strcmp(argv[2], "names")) { int got = storyfmt_answer(body, n, W, NW); printf("%d of %d names in Arabic", got, NW); for (int i = 0; i < NW; i++) if (!W[i].arName[0]) printf("; no name: %s", W[i].ch); ok = got * 10 >= NW * 8; }
    else { StoryLink l[STORY_MAXL]; int fs[STORY_MAXC], fe[STORY_MAXC]; int got = storyfmt_rel_answer(body, n, NW, l, STORY_MAXL, fs, fe); printf("%d bonds between the %d characters", got, NW); ok = got >= (NW >= 6 ? NW / 2 : 2); }
    printf("\n"); free(body); return ok ? 0 : 1; }
  if (!strcmp(argv[1], "wiki") && argc >= 4) { size_t n = 0; char *b = slurp(argv[3], &n); if (!b) return 1; char a[400] = "", t[400] = ""; int ok = 0;
    if (!strcmp(argv[2], "qid")) { ok = storyfmt_wiki_qid(b, n, a, sizeof a); if (ok) printf("%s\n", a); }
    else if (!strcmp(argv[2], "pick")) { ok = storyfmt_wiki_pick(b, n, argc >= 5 ? argv[4] : "ar", a, sizeof a, t, sizeof t); if (ok) printf("%s\t%s\n", a, t); }
    else if (!strcmp(argv[2], "site")) { ok = argc >= 5 && storyfmt_wiki_site(b, n, argv[4], t, sizeof t); if (ok) printf("%s\n", t); }
    else { char *x = storyfmt_wiki_text(b, n, 12000); ok = x != NULL; if (x) { fputs(x, stdout); free(x); } }
    free(b); return ok ? 0 : 1; }
  return 2; }
int main(int argc, char **argv) {
  if (argc >= 3 && (!strcmp(argv[1], "cast") || !strcmp(argv[1], "wreq") || !strcmp(argv[1], "wcheck") || !strcmp(argv[1], "wiki"))) return work(argc, argv);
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
