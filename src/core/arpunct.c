/* OUSWISFLIX: an Arabic subtitle's punctuation (see arpunct.h) */
#include "core/arpunct.h"
#include <string.h>
#include <stdlib.h>
static int has_arabic(const char *s) { for (const unsigned char *p = (const unsigned char *)s; *p; p++) if ((*p == 0xd8 || *p == 0xd9 || *p == 0xda || *p == 0xdb) && (p[1] & 0xc0) == 0x80) return 1; return 0; }
/* the punctuation that leans on the word before it: its length in bytes at p (0: none) */
static int lean(const char *p) {
  if (!strncmp(p, "\xd8\x8c", 2) || !strncmp(p, "\xd8\x9b", 2) || !strncmp(p, "\xd8\x9f", 2)) return 2; /* ، ؛ ؟ */
  return *p == ',' || *p == '.' || *p == '?' || *p == '!' || *p == ':' || *p == ';' ? 1 : 0; }
static int comma(const char *p) { return !strncmp(p, "\xd8\x8c", 2) || !strncmp(p, "\xd8\x9b", 2) ? 2 : *p == ',' || *p == ';' ? 1 : 0; } /* ، ؛ , ; */
static int space(char c) { return c == ' ' || c == '\t'; }
static int digit(char c) { return c >= '0' && c <= '9'; }
int ar_punct_fix(char *s, size_t cap) {
  if (!s || !*s || !has_arabic(s)) return 0;
  size_t n = strlen(s); char *o = malloc(n * 2 + 8); if (!o) return 0; size_t k = 0; int changed = 0, first = 1;
  for (const char *p = s; ; ) {
    const char *e = strchr(p, '\n'), *end = e ? e : p + strlen(p), *q = p;
    while (q < end && space(*q)) q++;
    /* the line's leading punctuation: to the end of the line before (the cue's first line: a comma there dropped, it was the
       last cue's); an ellipsis opening a line is the speaker trailing on, kept */
    const char *r = q; while (r < end && lean(r) && strncmp(r, "...", 3)) r += lean(r);
    if (r > q) { changed = 1;
      if (!first) { size_t nl = k - 1; while (nl && space(o[nl - 1])) nl--; memcpy(o + nl, q, (size_t)(r - q)); nl += (size_t)(r - q); o[nl++] = '\n'; k = nl; }
      else for (const char *c = q; c < r; c += lean(c)) if (!comma(c)) { memcpy(o + k, c, (size_t)lean(c)); k += (size_t)lean(c); }
      q = r; while (q < end && space(*q)) q++; }
    /* within the line: no space before the punctuation (not before an ellipsis or a colon: "- ..."), a space after the
       Arabic comma when a word follows it (not inside a number: 1,000) */
    for (const char *c = q; c < end;) {
      if (space(*c)) { const char *d = c; while (d < end && space(*d)) d++; if (d < end && lean(d) && *d != ':' && strncmp(d, "...", 3)) { changed = 1; c = d; continue; } o[k++] = *c++; continue; }
      int cm = comma(c); if (cm && !(*c == ',' && c > q && digit(c[-1]) && digit(c[1]))) { memcpy(o + k, c, (size_t)cm); k += (size_t)cm; c += cm;
        if (c < end && !space(*c) && !lean(c) && *c != '"' && *c != ')' && *c != '\xc2') { o[k++] = ' '; changed = 1; } continue; }
      o[k++] = *c++; }
    while (k && space(o[k - 1])) { k--; }
    first = 0; if (!e) break; o[k++] = '\n'; p = e + 1; }
  o[k] = 0;
  if (changed && k < cap) memcpy(s, o, k + 1); else changed = 0;
  free(o); return changed; }
