/* OUSWISFLIX: the app's own server (see oxproxy.h). */
#include "sbkeys.h"
#include "core/oxproxy.h"
#include "core/store.h"
#include "core/sbrand.h"
#include "core/app.h"
#include "core/i18n.h"
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#ifndef SB_PROXY_BASE
#define SB_PROXY_BASE ""
#endif
static pthread_once_t once = PTHREAD_ONCE_INIT; static char dev[33];
static void make_id(void) {
  char path[600]; snprintf(path, sizeof path, "%s/oxdevice.id", store_data_dir());
  FILE *f = fopen(path, "rb"); if (f) { char t[40] = ""; size_t n = fread(t, 1, 32, f); fclose(f); t[n] = 0; int ok = n == 32; for (int i = 0; ok && i < 32; i++) ok = (t[i] >= '0' && t[i] <= '9') || (t[i] >= 'a' && t[i] <= 'f'); if (ok) { memcpy(dev, t, 33); return; } }
  unsigned char b[16]; if (!sb_random(b, sizeof b)) { snprintf(dev, sizeof dev, "%032d", 0); return; } /* (no random source: an id of zeros, the server counts it like any) */
  for (int i = 0; i < 16; i++) snprintf(dev + i * 2, 3, "%02x", b[i]);
  f = fopen(path, "wb"); if (f) { fwrite(dev, 1, 32, f); fclose(f); }
  fprintf(stderr, "[proxy] this TV's id made (%.6s...)\n", dev); }
int oxp_on(void) { return SB_PROXY_BASE[0] != 0; }
int oxp_is(const char *key) { return key && !strcmp(key, OXP_KEY); }
const char *oxp_base(void) { return SB_PROXY_BASE; }
int oxp_url(const char *url) { size_t n = strlen(SB_PROXY_BASE); return n && url && !strncmp(url, SB_PROXY_BASE, n); }
void oxp_hdr(char *out, size_t cap) { pthread_once(&once, make_id); snprintf(out, cap, "X-OX-Device: %s", dev); }

/* the server not answering (no connection, no answer in time, its own fault): said once, on the main thread, and again
   only after ten minutes; what the TV keeps (the Arabic store, TMDB, the translations kept) shows meanwhile.
   OUSWISFLIX: said only when two requests in a row got no answer: one slow request alone (a description's translation
   while Gemini was busy, its other service through the server late) showed it with the server well (1.5.13) */
static volatile int down, downSt, badRow;
void oxp_seen(int st) {
  int bad = st == 0 || st == 500 || st == 502 || st == 504 || st >= 520;
  if (bad && !badRow) fprintf(stderr, "[proxy] no answer from the server (%d)\n", st);
  if (bad) { downSt = st; if (++badRow >= 2 && !down) { down = 1; fprintf(stderr, "[proxy] %d requests in a row without an answer\n", badRow); } }
  else if (st > 0) { if (badRow == 1 && !down) fprintf(stderr, "[proxy] the server answered again: one request without an answer, no message\n"); down = 0; badRow = 0; } }
void oxp_pump(void) {
  static double next; if (!down) return; double now = app_now(); if (now < next) return;
  next = now + 600; fprintf(stderr, "[proxy] the server isn't answering (%d): the Arabic message shown\n", downSt);
  toast(T("The app's server isn't answering now: what is kept on the TV shows meanwhile"), 6000, NULL); }
