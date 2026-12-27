#include "core/homeroom.h"
#include <stdlib.h>
#include <string.h>

int home_room(const int *addon, const int *hidden, int n, int room, char *pick) {
  if (n <= 0) return 0; memset(pick, 0, (size_t)n); if (room < 0) room = 0;
  int vis = 0; for (int i = 0; i < n; i++) vis += !hidden[i];
  if (vis <= room) { int left = room - vis; for (int i = 0; i < n; i++) if (!hidden[i]) pick[i] = 1; else if (left > 0) { pick[i] = 1; left--; }
    int none = 0; for (int i = 0; i < n; i++) none += !pick[i]; return none; }
  /* more shown than places: a cap t on each addon's shown ones, the most that fits; what is left of the places one more
     each, to the addons in their order that have more than t */
  int na = 0; for (int i = 0; i < n; i++) if (addon[i] + 1 > na) na = addon[i] + 1;
  int *c = calloc((size_t)na, sizeof *c), *cap = calloc((size_t)na, sizeof *cap); if (!c || !cap) { free(c); free(cap); for (int i = 0, k = 0; i < n; i++) if (!hidden[i] && k < room) { pick[i] = 1; k++; } return n - room; }
  int mx = 0; for (int i = 0; i < n; i++) if (!hidden[i] && addon[i] >= 0) { c[addon[i]]++; if (c[addon[i]] > mx) mx = c[addon[i]]; }
  int t = 0; for (int tt = 1; tt <= mx; tt++) { long s = 0; for (int a = 0; a < na; a++) s += c[a] < tt ? c[a] : tt; if (s <= room) t = tt; else break; }
  long used = 0; for (int a = 0; a < na; a++) { cap[a] = c[a] < t ? c[a] : t; used += cap[a]; }
  for (int a = 0; a < na && used < room; a++) if (c[a] > t) { cap[a]++; used++; }
  for (int i = 0; i < n; i++) if (!hidden[i] && addon[i] >= 0 && cap[addon[i]] > 0) { pick[i] = 1; cap[addon[i]]--; }
  free(c); free(cap); int none = 0; for (int i = 0; i < n; i++) none += !pick[i]; return none; }
