#include "core/acctlist.h"
#include <string.h>
#include <stdlib.h>
static const char *url_of(const cJSON *e) { const cJSON *u = cJSON_GetObjectItemCaseSensitive(e, "transportUrl"); return cJSON_IsString(u) ? u->valuestring : ""; }
static int kept_by_stremio(const cJSON *e) { return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(e, "flags"), "protected")); }
cJSON *acct_list_change(const cJSON *fresh, int op, const cJSON *entry, const char *url, int *why) {
  int w = ACCT_BAD; cJSON *out = NULL; const cJSON *e;
  if (!cJSON_IsArray(fresh) || !cJSON_GetArraySize(fresh)) goto done; /* (a list that can't be read, or empty: never written over) */
  if (op == ACCT_ADD) { const char *u = url_of(entry); if (!*u || !cJSON_IsObject(cJSON_GetObjectItemCaseSensitive(entry, "manifest"))) goto done;
    cJSON_ArrayForEach(e, fresh) if (!strcmp(url_of(e), u)) { w = ACCT_ALREADY; goto done; }
    out = cJSON_Duplicate(fresh, 1); if (out) cJSON_AddItemToArray(out, cJSON_Duplicate(entry, 1)); w = out ? ACCT_OK : ACCT_BAD; goto done; }
  if (op == ACCT_REMOVE) { if (!url || !*url) goto done; int found = 0;
    cJSON_ArrayForEach(e, fresh) if (!strcmp(url_of(e), url)) { found = 1; if (kept_by_stremio(e)) { w = ACCT_KEPT_BY_STREMIO; goto done; } }
    if (!found) { w = ACCT_NOT_THERE; goto done; }
    out = cJSON_CreateArray(); if (!out) goto done; cJSON_ArrayForEach(e, fresh) if (strcmp(url_of(e), url)) cJSON_AddItemToArray(out, cJSON_Duplicate(e, 1));
    w = ACCT_OK; goto done; }
done:
  if (why) *why = w; return w == ACCT_OK ? out : (cJSON_Delete(out), NULL); }
int acct_list_same(const cJSON *a, const cJSON *b) { int n = 0; const cJSON *x, *y;
  cJSON_ArrayForEach(x, a) { cJSON_ArrayForEach(y, b) if (cJSON_Compare(x, y, 1)) { n++; break; } } return n; }
cJSON *acct_list_remove_many(const cJSON *fresh, const cJSON *urls, int *why) {
  int w = ACCT_BAD; cJSON *out = NULL; const cJSON *u, *e;
  if (!cJSON_IsArray(fresh) || !cJSON_GetArraySize(fresh) || !cJSON_IsArray(urls) || !cJSON_GetArraySize(urls)) goto done;
  cJSON_ArrayForEach(u, urls) { if (!cJSON_IsString(u) || !u->valuestring[0]) goto done; int found = 0;
    cJSON_ArrayForEach(e, fresh) if (!strcmp(url_of(e), u->valuestring)) { found = 1; if (kept_by_stremio(e)) { w = ACCT_KEPT_BY_STREMIO; goto done; } }
    if (!found) { w = ACCT_NOT_THERE; goto done; } }
  out = cJSON_CreateArray(); if (!out) goto done;
  cJSON_ArrayForEach(e, fresh) { int gone = 0; cJSON_ArrayForEach(u, urls) if (!strcmp(url_of(e), u->valuestring)) { gone = 1; break; } if (!gone) cJSON_AddItemToArray(out, cJSON_Duplicate(e, 1)); }
  w = ACCT_OK;
done:
  if (why) *why = w; return w == ACCT_OK ? out : (cJSON_Delete(out), NULL); }
