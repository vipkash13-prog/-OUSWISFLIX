/* OUSWISFLIX: core/homeroom.c, which catalogs get a place on Home */
#include "core/homeroom.h"
#include <stdio.h>
#include <string.h>
static int fails, cases;
#define CHECK(c, m) do { cases++; if (c) printf("ok: %s\n", m); else { printf("FAIL: %s\n", m); fails++; } } while (0)
static int A[2000], H[2000]; static char P[2000];
static int add(int n, int addon, int cnt, int hid) { for (int i = 0; i < cnt; i++) { A[n] = addon; H[n] = hid; n++; } return n; }
static int picked(int n, int addon) { int k = 0; for (int i = 0; i < n; i++) k += P[i] && A[i] == addon; return k; }
static int total(int n) { int k = 0; for (int i = 0; i < n; i++) k += P[i]; return k; }
int main(void) {
  int n = 0; n = add(n, 0, 10, 0); n = add(n, 1, 5, 0);
  CHECK(home_room(A, H, n, 100, P) == 0 && total(n) == 15, "room for all: all of them");
  /* Majid's: 338 shown, 176 hidden, then the late addon's 40 */
  n = 0; for (int a = 0; a < 20; a++) n = add(n, a, 17, 0); n = add(n, 20, 176, 1); n = add(n, 21, 40, 0);
  int none = home_room(A, H, n, 511, P);
  CHECK(picked(n, 21) == 40, "the last addon's 40 shown ones all on Home, ahead of the hidden ones");
  CHECK(total(n) == 511 && none == n - 511, "the places filled, the hidden ones in what is left");
  { int hp = picked(n, 20); CHECK(hp == 511 - 340 - 40, "the hidden ones: only the places left"); }
  /* more shown than places */
  n = 0; n = add(n, 0, 400, 0); n = add(n, 1, 200, 0); n = add(n, 2, 40, 0);
  home_room(A, H, n, 511, P);
  CHECK(picked(n, 2) == 40 && total(n) == 511, "too many shown: the small late addon keeps all of its 40");
  CHECK(picked(n, 1) == 200 && picked(n, 0) == 271, "the cut from the addon with the most only (400 to 271), the 200 kept whole");
  { int ok = 1, seen = 0; for (int i = 0; i < n; i++) if (A[i] == 0) { if (!P[i]) seen = 1; else if (seen) ok = 0; } CHECK(ok, "an addon cut keeps its first catalogs, its last ones go"); }
  n = 0; n = add(n, 0, 3, 0); n = add(n, 1, 3, 0); home_room(A, H, n, 4, P);
  CHECK(picked(n, 0) == 2 && picked(n, 1) == 2, "four places, two addons of three: two each");
  n = 0; n = add(n, 0, 3, 0); n = add(n, 1, 3, 0); home_room(A, H, n, 5, P);
  CHECK(picked(n, 0) == 3 && picked(n, 1) == 2 && total(n) == 5, "the one place over: the first addon in order");
  n = 0; n = add(n, 0, 5, 1); CHECK(home_room(A, H, n, 0, P) == 5 && total(n) == 0, "no places: none");
  printf("%s: %d cases\n", fails ? "homeroom: FAILED" : "homeroom: all passed", cases); return fails != 0; }
