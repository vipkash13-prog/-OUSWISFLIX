/* OUSWISFLIX: one change to the account's addon list, worked out from the list just read (core/acctaddons.c): the
   others left exactly as they are */
#ifndef OX_ACCTLIST_H
#define OX_ACCTLIST_H
#include "cJSON.h"
enum { ACCT_ADD = 1, ACCT_REMOVE = 2 };
enum { ACCT_OK = 0, ACCT_ALREADY = 1, ACCT_NOT_THERE = 2, ACCT_KEPT_BY_STREMIO = 3, ACCT_BAD = 4 };
/* fresh: the account's list as read now. ADD: entry ({transportUrl, manifest, ...}) put last, unless its address is there.
   REMOVE: the one at url taken out (every copy of it), unless Stremio keeps it (flags.protected). A new list (the
   caller's), or NULL with *why */
cJSON *acct_list_change(const cJSON *fresh, int op, const cJSON *entry, const char *url, int *why);
/* how many of a's entries are in b exactly as they are (the check that the others were left alone) */
int acct_list_same(const cJSON *a, const cJSON *b);
#endif
