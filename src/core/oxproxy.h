/* OUSWISFLIX: the app's own server (tools/ouswisflix/proxy, on Cloudflare Workers): Gemini, Groq, OpenRouter, SubDL and
   Subsource are asked through it, with their keys kept there and never in the app. A service with the user's own key
   (from the phone's keys page) is asked straight, without the server. The server's address comes from the build
   (tools/build.sh SB_PROXY_URL; the emulator's build: the test's stand-in); none: the services have no key of the app's.
   Every request carries this TV's own id (made once, kept in the app's data): the server counts a day's requests per TV. */
#ifndef SB_OXPROXY_H
#define SB_OXPROXY_H
#include <stddef.h>
#define OXP_KEY "@ouswisflix-server" /* the "key" in use when the user has none of their own: the request goes to the server */
int  oxp_on(void);                    /* the build has the server's address */
int  oxp_is(const char *key);         /* this key is the server's mark */
const char *oxp_base(void);           /* the server's address, no slash at its end ("" when none) */
int  oxp_url(const char *url);        /* this address is the server's */
void oxp_hdr(char *out, size_t cap);  /* "X-OX-Device: <this TV's id>" (any thread) */
void oxp_seen(int status);            /* any thread: a request to the server ended with this status */
void oxp_pump(void);                  /* main thread, every frame: the Arabic message when the server doesn't answer */
#endif
