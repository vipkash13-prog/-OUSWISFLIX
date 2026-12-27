#ifndef SB_MTRANS_H
#define SB_MTRANS_H
/* OUSWISFLIX: machine translation into Arabic of what no source has in Arabic (descriptions, episode names).
   mtrans_ar(text): in Arabic, the translation once it is in (kept on the device), else text itself, queued; the
   main thread only. Gemini first (the user's key from the phone, else the app's server: core/oxproxy.h), MyMemory (no key) after it. */
const char *mtrans_ar(const char *text);
void mtrans_init(void);
int  mtrans_has_key(void);
int  mtrans_builtin(void);
int  mtrans_own_key(void);
/* OUSWISFLIX: the user's own Gemini key refused by Google (not valid, expired, not allowed): from then on the app's
   server is used instead, and the Keys page says the key doesn't work (until another key is put or it is removed) */
void mtrans_own_refused(void);
int  mtrans_own_bad(void);
void mtrans_key_clear(void);
const char *mtrans_gemini_base(void); /* OUSWISFLIX: where Gemini is asked (Google; the emulator's build: the test's stand-in) */
#include <stddef.h>
void mtrans_gemini_req(const char *key, const char *model, char *url, size_t ucap, char *hd, size_t hcap); /* OUSWISFLIX: a Gemini request's address and header for this key (the user's own: Google; the server's mark: the app's server) */
int  mtrans_key_get(char *out, unsigned cap); /* OUSWISFLIX: the key in use (the user's, else the server's mark OXP_KEY) for the subtitles' translation (core/subtr.c): 1 when there is one */
unsigned mtrans_generation(void);
void mtrans_probe(void); /* OUSWISFLIX (tests: SB_MT_PROBE="an English text"): asked as a screen asks it, every frame; its Arabic told once, and whether it was kept on the device or came from a service */
unsigned mtrans_arrived(void); /* how many translations came in so far: a page that keeps its words made once makes them again when it moves */
#endif
