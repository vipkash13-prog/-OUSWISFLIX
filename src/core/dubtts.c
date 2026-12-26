#include "core/dubtts.h"
#include "core/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fake = -1; /* SB_TTS_FAKE: 0 the TV's engine, 1 the stand-in with two voices, 2 the stand-in with none */
static int fk(void) { if (fake < 0) { const char *e = getenv("SB_TTS_FAKE"); fake = !e || !*e ? 0 : !strcmp(e, "none") ? 2 : 1; } return fake; }
static double fakeUntil, fakeAt; static int fakeOn; static char fakeVoice[96] = "ar-fake-male";

void dubtts_start(void) { if (fk()) { if (!fakeOn) { fakeOn = 1; fakeAt = app_now(); fprintf(stderr, "[dub] the stand-in speech engine (%s)\n", fake == 2 ? "no Arabic voice" : "two Arabic voices"); } return; } plat_dub_start(); }
int dubtts_state(void) { if (fk()) return !fakeOn ? DUBTTS_STARTING : app_now() - fakeAt < 0.5 ? DUBTTS_STARTING : fake == 2 ? DUBTTS_NO_ARABIC : DUBTTS_READY; return plat_dub_state(); }
int dubtts_voices(char (*names)[96], char *gender, int max) {
  if (fk()) { if (fake == 2 || max < 2) return 0; snprintf(names[0], 96, "ar-fake-male"); gender[0] = 'm'; snprintf(names[1], 96, "ar-fake-female"); gender[1] = 'f'; return 2; }
  char buf[4096]; int n = 0; if (plat_dub_voices(buf, sizeof buf) <= 0) return 0;
  for (char *sv = NULL, *l = strtok_r(buf, "\n", &sv); l && n < max; l = strtok_r(NULL, "\n", &sv)) { char *t = strchr(l, '\t'); char g = '?'; if (t) { *t = 0; g = t[1] == 'm' || t[1] == 'f' ? t[1] : '?'; }
    snprintf(names[n], 96, "%s", l); gender[n] = g; n++; }
  return n; }
void dubtts_voice(const char *name) { if (!name || !*name) return; if (fk()) { snprintf(fakeVoice, sizeof fakeVoice, "%s", name); return; } plat_dub_voice(name); }
void dubtts_speak(const char *text, float rate) {
  if (!text || !*text) return;
  if (fk()) { if (fake == 2) return; size_t n = 0; for (const unsigned char *p = (const unsigned char *)text; *p; p++) if ((*p & 0xc0) != 0x80) n++; /* (letters, not bytes) */
    fakeUntil = app_now() + n * 0.07 / (rate > 0.1f ? rate : 1); fprintf(stderr, "[dub] the stand-in read (rate %.2f, %s): %s\n", rate, fakeVoice, text); return; }
  plat_dub_speak(text, rate); }
void dubtts_stop(void) { if (fk()) { fakeUntil = 0; return; } plat_dub_stop(); }
int dubtts_speaking(void) { if (fk()) return app_now() < fakeUntil; return plat_dub_speaking(); }
void dubtts_settings(void) { if (fk()) { fprintf(stderr, "[dub] the TV's speech settings opened (the stand-in)\n"); return; } plat_dub_settings(); }
