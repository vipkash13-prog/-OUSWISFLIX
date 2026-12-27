/* OUSWISFLIX: the viewer's own subtitle font, sent from the phone's page (core/httpd.c /font): checked (a font FreeType
   opens, with Latin or Arabic letters), kept in the app's folder (subfont.ttf), named in the font lists and chosen */
#ifndef OX_OWNFONT_H
#define OX_OWNFONT_H
void ownfont_init(void);   /* at start: its file to the text engine, the phone page's handler */
void ownfont_pump(void);   /* main thread, every tick: a font that came in is chosen */
int  ownfont_gen(void);    /* how many came in (the code card's tick) */
int  ownfont_take(const unsigned char *data, long n); /* any thread: 204 kept, 415 not a font (tests call it) */
#endif
