/* The subtitle fonts the viewer picks (Settings > Audio and subtitles, the player's subtitle tray, the Player studio):
   Default (the app's own), ten for Latin script, twenty for Arabic (OUSWISFLIX: ten more, free), and the viewer's own
   font added from the phone (its value TEXT_SUB_OWN), drawn by the text engine where a line has every letter in them */
#ifndef SB_SUBFONTS_H
#define SB_SUBFONTS_H
#define SUBF_NLAT 11
#define SUBF_NAR 21
const char *subf_ar_name(int pos); /* OUSWISFLIX: an Arabic font's name in Arabic letters ("" for the default and the own one) */
#define SUBF_MAXN 22
extern const char *const SUBF_LAT[SUBF_NLAT], *const SUBF_AR[SUBF_NAR]; /* [0] "Default" (translated where shown) */
int subfont_lat(void);          /* the Latin choice: 0-10, or the own font's value (subsFont) */
int subfont_ar(void);           /* the Arabic choice: 0-20, or the own font's value (subsFontAr) */
int subfont_w(int weight);      /* that weight in the viewer's subtitle fonts */
/* the lists as shown: their length (the own font last, when there is one), a place's value and name, the place chosen */
int subf_count(int ar);
int subf_value(int ar, int pos);
const char *subf_label(int ar, int pos); /* [0] "Default", untranslated */
int subf_pos(int ar);
const char *subf_own_name(void);  /* the own font's name, "" when none was added (subsOwnFont) */
void subf_own_init(const char *dataDir); /* at start: the own font's file handed to the text engine */
void subf_own_added(const char *name); /* main thread: a new one in its file: its name kept, the text engine reads it again */
#endif
