/* OUSWISFLIX: the Live TV section (screens/xlive.c): its page, the channels, the guide */
#ifndef SB_XLIVE_H
#define SB_XLIVE_H
#include "core/app.h"
extern Screen xliveScreen;
int  xlive_bar_hidden(void);         /* the channels or the guide on screen: their own header, no top bar */
void xlive_play_sid(int sid, int zap); /* a channel of the account full screen (zap: from the player, in its category's line-up) */
int  xlive_last_sid(void);           /* the channel watched before the one playing (0: none) */
void xlive_note_playing(int sid);    /* the player switched to this one */
int  xlive_key_digit(const char *t);
void xlive_digits_tick(void);
void xlive_ok_held(void);            /* OK held on a channel (its first repeat): a favourite */ /* a number key typed over the player */
#endif
