/* OUSWISFLIX: the keys of the built-in subtitle sources SubDL and Subsource: the user's own (from the phone, checked
   with the source before it is kept, asked straight) first, else the app's own server's mark (OXP_KEY, core/oxproxy.h:
   the keys live on the server, never in the app). Never printed, never in an address that is logged. Any thread. */
#ifndef SB_SUBKEYS_H
#define SB_SUBKEYS_H
enum { SK_SUBDL = 0, SK_SUBSRC = 1 };
void subkeys_init(void);
int  subkeys_get(int which, char *out, unsigned cap); /* 1 when there is one */
int  subkeys_own(int which);                          /* the user's own is in use */
int  subkeys_builtin(int which);                      /* the build has one */
void subkeys_clear(int which);                        /* the user's own removed: the build's again */
unsigned subkeys_generation(void);
#endif
