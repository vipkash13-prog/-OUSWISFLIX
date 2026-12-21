/* tests/subtr: the request, the answer read back and the device's file for the subtitles' Arabic (core/subtrfmt.c) */
#include "core/subtrfmt.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)
/* an answer as Gemini sends it: the list as text inside candidates[0].content.parts[0].text */
static char *wrap(const char *text) { cJSON *r = cJSON_CreateObject(), *cs = cJSON_AddArrayToObject(r, "candidates"), *c = cJSON_CreateObject(); cJSON_AddItemToArray(cs, c);
  cJSON *ct = cJSON_AddObjectToObject(c, "content"), *ps = cJSON_AddArrayToObject(ct, "parts"), *p = cJSON_CreateObject(); cJSON_AddItemToArray(ps, p); cJSON_AddStringToObject(p, "text", text);
  char *s = cJSON_PrintUnformatted(r); cJSON_Delete(r); return s; }
static char got[8][256]; static int ngot;
static void put(int idx, char *text, void *ud) { (void)ud; if (idx >= 0 && idx < 8) { snprintf(got[idx], 256, "%s", text); ngot++; } free(text); }
int main(void) {
  /* a cue made ready: tags and {..} gone, spaces tidied, the line break kept */
  char *c = subtrfmt_clean("<i>Where  are you</i>\n {\\an8}going?  "); CHECK(c && !strcmp(c, "Where are you\ngoing?"), "clean: [%s]", c); free(c);
  c = subtrfmt_clean("Line one\\Nline two"); CHECK(c && !strcmp(c, "Line one\nline two"), "SubStation break: [%s]", c); free(c);
  CHECK(!subtrfmt_worth("\xe2\x99\xaa ..."), "a music mark is not worth a request");
  CHECK(subtrfmt_worth("Hello"), "words are");
  CHECK(subtrfmt_has_arabic("\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7"), "Arabic is seen");
  /* the request: every line in it, in order, and a JSON list asked for */
  const char *lines[3] = { "Hello there.", "Where are you going?", "\xe2\x99\xaa" };
  char *rq = subtrfmt_request(lines, 3); CHECK(rq != NULL, "request made");
  cJSON *j = rq ? cJSON_Parse(rq) : NULL; const char *pr = cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(j, "contents"), 0), "parts"), 0), "text"));
  CHECK(pr && strstr(pr, "[\"Hello there.\",\"Where are you going?\",\"\xe2\x99\xaa\"]") && strstr(pr, "exactly 3 strings"), "the lines and their count in the prompt");
  CHECK(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetObjectItem(j, "generationConfig"), "responseMimeType")), "application/json"), "a JSON answer asked for");
  cJSON_Delete(j); free(rq);
  /* the answer: one Arabic line for each line sent */
  char *out[3];
  char *b = wrap("[\"\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\xd9\x8b.\",\"\xd8\xa5\xd9\x84\xd9\x89 \xd8\xa3\xd9\x8a\xd9\x86 \xd8\xaa\xd8\xb0\xd9\x87\xd8\xa8\xd8\x9f\",\"\xe2\x99\xaa\"]");
  int n = subtrfmt_answer(b, strlen(b), lines, 3, out); CHECK(n == 3, "a good answer read: %d", n);
  if (n == 3) { CHECK(subtrfmt_has_arabic(out[0]) && subtrfmt_has_arabic(out[1]) && !strcmp(out[2], "\xe2\x99\xaa"), "the lines in order"); for (int i = 0; i < 3; i++) free(out[i]); }
  free(b);
  b = wrap("```json\n[\"\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\",\"\xd8\xa3\xd9\x8a\xd9\x86\xd8\x9f\",\"\xe2\x99\xaa\"]\n```"); n = subtrfmt_answer(b, strlen(b), lines, 3, out); CHECK(n == 3, "a fenced answer read: %d", n); if (n == 3) for (int i = 0; i < 3; i++) free(out[i]); free(b);
  b = wrap("[\"\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\",\"\xd8\xa3\xd9\x8a\xd9\x86\xd8\x9f\"]"); CHECK(subtrfmt_answer(b, strlen(b), lines, 3, out) == -1, "two lines for three: refused"); free(b);
  b = wrap("[\"\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\",\"Where are you going?\",\"\xe2\x99\xaa\"]"); CHECK(subtrfmt_answer(b, strlen(b), lines, 3, out) == -1, "a line left in English: refused"); free(b);
  b = wrap("not a list"); CHECK(subtrfmt_answer(b, strlen(b), lines, 3, out) == -1, "no list: refused"); free(b);
  CHECK(subtrfmt_answer("{\"error\":{}}", 12, lines, 3, out) == -1, "an error answer: refused");
  /* the device's file: written and read back the same, line breaks and backslashes kept */
  char *w1 = subtrfmt_line(0, "\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\n\xd8\xa3\xd9\x8a\xd9\x86\xd8\x9f"), *w2 = subtrfmt_line(5, "a\\b");
  char file[512]; snprintf(file, sizeof file, "%sjunk line\n%s", w1, w2); free(w1); free(w2);
  int r = subtrfmt_parse(file, strlen(file), put, NULL);
  CHECK(r == 2 && ngot == 2, "two lines read back: %d", r);
  CHECK(!strcmp(got[0], "\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\n\xd8\xa3\xd9\x8a\xd9\x86\xd8\x9f"), "the line break kept: [%s]", got[0]);
  CHECK(!strcmp(got[5], "a\\b"), "the backslash kept: [%s]", got[5]);
  if (bad) { fprintf(stderr, "%d failed\n", bad); return 1; }
  printf("subtr: all passed\n"); return 0; }
