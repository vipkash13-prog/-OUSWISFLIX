/* OUSWISFLIX: an addon whose copy in the Stremio account has no name or is missing what it serves (its catalogs and
   the rest) is never left out: its manifest is read from its own address, and what the account's copy lacks is taken
   from it, on this TV only (the account untouched). One that can't be read is named by its site. */
#ifndef SB_ADFILL_H
#define SB_ADFILL_H
#include <stddef.h>
struct cJSON;
void        adfill_start(int again);                 /* read the manifests the account's copies lack (again: those that failed too) */
void        adfill_keep(struct cJSON *got, const struct cJSON *had); /* a list just synced: what was read before put back in it */
const char *adfill_name(const struct cJSON *addon, char *buf, size_t cap); /* its name, else its site's */
#endif
