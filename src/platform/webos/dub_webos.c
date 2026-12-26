/* OUSWISFLIX: the Arabic auto-dub's voice: no speech engine on this platform (Android TV only) */
#include "core/dubtts.h"
void plat_dub_start(void) {}
int plat_dub_state(void) { return DUBTTS_NO_ENGINE; }
int plat_dub_voices(char *out, int cap) { if (cap > 0) out[0] = 0; return 0; }
void plat_dub_voice(const char *name) { (void)name; }
void plat_dub_speak(const char *text, float rate) { (void)text; (void)rate; }
void plat_dub_stop(void) {}
int plat_dub_speaking(void) { return 0; }
void plat_dub_settings(void) {}
