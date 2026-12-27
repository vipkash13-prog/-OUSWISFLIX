/* OUSWISFLIX: an Arabic subtitle's punctuation set where it reads right: no space before a comma, a full stop or a
   question mark; a space after the Arabic comma; a line that starts with one ("،عن اتخاذ") gives it back to the line
   before it, and a cue that starts with a comma loses it (it was the last cue's) */
#ifndef OX_ARPUNCT_H
#define OX_ARPUNCT_H
#include <stddef.h>
int ar_punct_fix(char *s, size_t cap); /* in place (it can grow by a few bytes, cap the buffer's size); 1 when it changed anything */
#endif
