/* OUSWISFLIX: the account's addons changed from the TV (Settings › Addons), signed in: one added (its link from the
   phone or typed), one removed (after "Are you sure?"), or the list as it was before the last change brought back.
   Safe by these steps, every time: the account's list read again first (no list read: nothing written); a copy of it
   kept on the TV (the one "Bring back the list" uses); only the one addon changed, every other left exactly as read;
   then written, and the TV's list read again from the account. One change at a time. */
#ifndef OX_ACCTADDONS_H
#define OX_ACCTADDONS_H
#include "cJSON.h"
void acct_addon_add(const cJSON *entry, const char *name);  /* entry: {transportUrl, transportName, manifest, flags} (copied) */
void acct_addon_remove(const char *url, const char *name);
/* several at once (Settings › Addons › Choose several): their addresses and names, n of each; the same safe steps, one
   write for all of them: every one still on the account's list as just read, or nothing written at all */
void acct_addons_remove_many(const char *const *urls, const char *const *names, int n);
void acct_addons_restore(void);
const char *acct_count_words(int n, int done_); /* "Are you sure? 5 addons will be removed" (done_ 1: "5 addons removed"), as the language says a count */
int  acct_addons_busy(void);
int  acct_backup_has(void);          /* a copy kept by the last change */
const char *acct_backup_when(void);  /* its time, "YYYY-MM-DD HH:MM" */
#endif
