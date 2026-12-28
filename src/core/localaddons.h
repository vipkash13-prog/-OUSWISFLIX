/* OUSWISFLIX: a guest's addons (no Stremio account): added on the TV by their link (from the phone's page or typed with
   the remote), checked (their manifest read), kept on this TV only. Never written to any Stremio account. They show
   with the account's addons only while no one is signed in; signing in leaves them kept on the TV, unshown. */
#ifndef SB_LOCALADDONS_H
#define SB_LOCALADDONS_H
#include "cJSON.h"

int  ox_guest(void);                  /* the app was entered as a guest (and no one has signed in since) */
void ox_guest_set(int on);
const cJSON *localaddons_list(void);  /* the guest's addons as the account keeps its own ({transportUrl, manifest, ...}), or NULL */
unsigned localaddons_gen(void);       /* changes when one is added */
/* add one by its link, on any thread (it reads the manifest: up to 15 s): 204 added, 400 not a link, 409 already
   there, 422 not an addon, 502 no answer. What was added is kept on the main thread (localaddons_pump) */
int  localaddons_add(const char *link);
void localaddons_add_async(const char *link); /* the same off the main thread; its outcome said in a notice */
void localaddons_pump(void);          /* main thread, every frame */
void localaddons_init(void);
void localaddons_urls_sync(void);     /* main thread: the links known again (the account's list changed) */          /* the phone page's handler */
#endif
