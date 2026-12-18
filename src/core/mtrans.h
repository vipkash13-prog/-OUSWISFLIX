#ifndef SB_MTRANS_H
#define SB_MTRANS_H
/* OUSWISFLIX: machine translation into Arabic of what no source has in Arabic (descriptions, episode names).
   mtrans_ar(text): in Arabic, the translation once it is in (kept on the device), else text itself, queued; the
   main thread only. Gemini first (the user's key from the phone, else the build's), MyMemory (no key) after it. */
const char *mtrans_ar(const char *text);
void mtrans_init(void);
int  mtrans_has_key(void);
int  mtrans_builtin(void);
int  mtrans_own_key(void);
void mtrans_key_clear(void);
unsigned mtrans_generation(void);
void mtrans_pump(void);     /* sends the next one queued when it may: for a page that asks once and keeps the answer */
unsigned mtrans_arrived(void); /* how many translations came in so far: a page that keeps its words made once makes them again when it moves */
#endif
