/* OUSWISFLIX: the Arabic auto-dub's voice: the TV's own speech engine (Android's: free, on the TV, with no network).
   Started only once the dub is turned on. SB_TTS_FAKE (tests only): a stand-in engine that "reads" by the clock and logs
   what it read ("1": two Arabic voices, a man's and a woman's; "none": no Arabic voice on the TV). Main thread only. */
#ifndef SB_DUBTTS_H
#define SB_DUBTTS_H
enum { DUBTTS_STARTING = 0, DUBTTS_READY = 1, DUBTTS_NO_ARABIC = -1, DUBTTS_NO_ENGINE = -2 };
void dubtts_start(void);
int  dubtts_state(void);
int  dubtts_voices(char (*names)[96], char *gender, int max); /* the Arabic voices; gender 'm', 'f' or '?' */
void dubtts_voice(const char *name);
void dubtts_speak(const char *text, float rate);  /* now: what was being read stops (never a queue) */
void dubtts_stop(void);
int  dubtts_speaking(void);
void dubtts_settings(void);                       /* the TV's speech settings, to download the Arabic voice */
/* the platform's engine (src/platform/<tv>/dub_*.c) */
void plat_dub_start(void); int plat_dub_state(void); int plat_dub_voices(char *out, int cap); void plat_dub_voice(const char *name);
void plat_dub_speak(const char *text, float rate); void plat_dub_stop(void); int plat_dub_speaking(void); void plat_dub_settings(void);
#endif
