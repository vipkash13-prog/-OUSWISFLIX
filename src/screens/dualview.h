/* OUSWISFLIX: two Live TV channels at once (see dualview.c). The player calls these. */
#ifndef SB_DUALVIEW_H
#define SB_DUALVIEW_H
int  dual_on(void);
int  dual_split(void);
void dual_pick_open(const char *mainId);       /* the second channel's picker: every category, on the main one's own */
int  dual_picking(void);
void dual_pick_key(int k);
void dual_start(int sid, int mainSid);          /* the second channel picked (its stream id, the main one's) */
void dual_stop(const char *why);                /* back to one channel (the main one) */
int  dual_key(int k);                           /* the player's keys with its controls hidden: 1 taken */
void dual_tick(int playerOk, const char *mainId); /* every frame (playerOk 0: the player closed or not on a channel) */
void dual_draw(void);                           /* over the picture, under the controls */
int  dual_main_box(float *x, float *y, float *w, float *h); /* split: the main picture's half (1), else 0 */
#endif
