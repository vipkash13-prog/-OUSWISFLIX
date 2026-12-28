/* OUSWISFLIX: the account's addons changed from the TV (see acctaddons.h) */
#include "core/acctaddons.h"
#include "core/acctlist.h"
#include "core/stremio.h"
#include "core/store.h"
#include "core/net.h"
#include "core/json.h"
#include "core/app.h"
#include "core/i18n.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { OP_ADD = ACCT_ADD, OP_REMOVE = ACCT_REMOVE, OP_RESTORE = 3, OP_REMOVE_MANY = 4 };
static struct { int busy, op; cJSON *entry, *next, *urls; char url[1100], name[600]; int before, many; } J;
int acct_addons_busy(void) { return J.busy; }
int acct_backup_has(void) { return cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(store_node("oxAddonsBackup"), "addons")); }
const char *acct_backup_when(void) { const cJSON *w = cJSON_GetObjectItemCaseSensitive(store_node("oxAddonsBackup"), "at"); return cJSON_IsString(w) ? w->valuestring : ""; }
const char *acct_count_words(int n, int done_);
static cJSON *pendUrls; static int pendMany; /* (several to remove: given to the change before its list is asked for) */
static void done(const char *msg) { cJSON_Delete(J.entry); cJSON_Delete(J.next); cJSON_Delete(J.urls); J.entry = J.next = J.urls = NULL; J.busy = 0; if (msg) toast(msg, 3500, NULL); }
static void refreshed(int changed, void *ud) { (void)ud; (void)changed; extern void localaddons_urls_sync(void); localaddons_urls_sync(); extern void board_addons_changed(void), board_refresh_quiet(void), settings_addons_changed(void); board_addons_changed(); board_refresh_quiet(); settings_addons_changed(); }
static void on_set(int st, const unsigned char *b, size_t n, void *ud) { (void)n; (void)ud;
  cJSON *j = st == 200 ? net_json(b) : NULL; sb_session_check(j); const cJSON *r = cJSON_GetObjectItemCaseSensitive(j, "result");
  int ok = r && (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "success")) || cJSON_IsObject(r)) && !cJSON_GetObjectItemCaseSensitive(j, "error");
  int after = cJSON_GetArraySize(J.next);
  if (!ok) { fprintf(stderr, "[addons] account: not saved (%d): nothing changed on the account\n", st); net_json_free(j); done(T("It didn\xe2\x80\x99t save to your account: nothing changed. Try again")); return; }
  if (J.op == OP_REMOVE_MANY) fprintf(stderr, "[addons] account: removed together (%d) %s saved: %d addons, %d before, the others as they were\n", J.many, J.name, after, J.before);
  else fprintf(stderr, "[addons] account: %s «%s» saved: %d addons, %d before%s\n", J.op == OP_ADD ? "added" : J.op == OP_REMOVE ? "removed" : "the list brought back:", J.name, after, J.before, J.op == OP_RESTORE ? "" : ", the others as they were");
  char m[300]; if (J.op == OP_REMOVE_MANY) snprintf(m, sizeof m, "%s", acct_count_words(J.many, 1));
  else snprintf(m, sizeof m, "%s", J.op == OP_ADD ? T1("Added to your account: {name}", "name", J.name) : J.op == OP_REMOVE ? T1("Removed from your account: {name}", "name", J.name) : T("Your addon list is back as it was"));
  net_json_free(j); done(m); sb_sync_addons(refreshed, NULL); }
static void on_get(int st, const unsigned char *b, size_t n, void *ud) { (void)n; (void)ud;
  cJSON *j = st == 200 ? net_json(b) : NULL; sb_session_check(j); const cJSON *fresh = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(j, "result"), "addons");
  if (!cJSON_IsArray(fresh) || !cJSON_GetArraySize(fresh)) { fprintf(stderr, "[addons] account: the list couldn't be read (%d): nothing written\n", st); net_json_free(j); done(T("Your account\xe2\x80\x99s addon list couldn\xe2\x80\x99t be read: nothing changed")); return; }
  J.before = cJSON_GetArraySize(fresh); int why = ACCT_OK;
  if (J.op == OP_RESTORE) { const cJSON *bk = cJSON_GetObjectItemCaseSensitive(store_node("oxAddonsBackup"), "addons"); J.next = cJSON_IsArray(bk) && cJSON_GetArraySize(bk) ? cJSON_Duplicate(bk, 1) : NULL; if (!J.next) why = ACCT_BAD; }
  else if (J.op == OP_REMOVE_MANY) J.next = acct_list_remove_many(fresh, J.urls, &why);
  else J.next = acct_list_change(fresh, J.op, J.entry, J.url, &why);
  if (!J.next) { static const char *const W[] = { "", "already on your account", "not on your account", "kept by Stremio itself", "no list to change" };
    fprintf(stderr, "[addons] account: «%s» %s: nothing written\n", J.name, W[why >= 0 && why <= 4 ? why : 4]); net_json_free(j);
    if (J.op == OP_REMOVE_MANY) { done(T(why == ACCT_KEPT_BY_STREMIO ? "Stremio keeps one of them: nothing was removed" : why == ACCT_NOT_THERE ? "One of them isn\xe2\x80\x99t on your account any more: nothing was removed" : "It didn\xe2\x80\x99t save to your account: nothing changed. Try again")); return; }
    done(T(why == ACCT_ALREADY ? "This addon is already on your account" : why == ACCT_KEPT_BY_STREMIO ? "Stremio keeps this addon: it can\xe2\x80\x99t be removed" : why == ACCT_NOT_THERE ? "This addon isn\xe2\x80\x99t on your account any more" : "Nothing to bring back")); return; }
  if (J.op != OP_RESTORE) { int same = acct_list_same(fresh, J.next), want = J.op == OP_ADD ? J.before : J.before - (J.before - cJSON_GetArraySize(J.next));
    if (same != want) { fprintf(stderr, "[addons] account: the others wouldn't stay as they were (%d of %d): nothing written\n", same, want); net_json_free(j); done(T("It didn\xe2\x80\x99t save to your account: nothing changed. Try again")); return; } }
  /* the copy kept before anything is written: the list as read now (Bring back the list) */
  { char at[32]; time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); strftime(at, sizeof at, "%Y-%m-%d %H:%M", &tm);
    cJSON *bk = cJSON_CreateObject(); cJSON_AddStringToObject(bk, "at", at); cJSON_AddItemToObject(bk, "addons", cJSON_Duplicate(fresh, 1)); store_set_node("oxAddonsBackup", bk); store_flush();
    fprintf(stderr, "[addons] account: a copy of its %d addons kept on the TV (%s)\n", J.before, at); }
  net_json_free(j);
  cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "type", "AddonCollectionSet"); cJSON_AddStringToObject(o, "authKey", sb_auth_key()); cJSON_AddItemToObject(o, "addons", cJSON_Duplicate(J.next, 1));
  char *body = cJSON_PrintUnformatted(o); cJSON_Delete(o); net_post_json(STREMIO_API "/api/addonCollectionSet", body, on_set, NULL); free(body); }
static int start(int op, const cJSON *entry, const char *url, const char *name) {
  if (!sb_signed_in()) return 0; if (J.busy) { toast(T("One change at a time: wait a moment"), 2500, NULL); return 0; }
  J.busy = 1; J.op = op; J.entry = entry ? cJSON_Duplicate(entry, 1) : NULL; J.next = NULL; J.urls = NULL; if (op == OP_REMOVE_MANY) { J.urls = pendUrls; J.many = pendMany; pendUrls = NULL; } snprintf(J.url, sizeof J.url, "%s", url ? url : ""); snprintf(J.name, sizeof J.name, "%s", name ? name : "");
  if (op == OP_REMOVE_MANY) fprintf(stderr, "[addons] account: removing together %s: its list read first\n", J.name);
  else fprintf(stderr, "[addons] account: %s «%s»: its list read first\n", op == OP_ADD ? "adding" : op == OP_REMOVE ? "removing" : "bringing back the list kept", J.name);
  cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "authKey", sb_auth_key()); cJSON_AddBoolToObject(o, "update", 1); char *body = cJSON_PrintUnformatted(o); cJSON_Delete(o);
  net_post_json(STREMIO_API "/api/addonCollectionGet", body, on_get, NULL); free(body); toast(T("Saving to your account\xe2\x80\xa6"), 8000, NULL); return 1; }
void acct_addon_add(const cJSON *entry, const char *name) { const cJSON *u = cJSON_GetObjectItemCaseSensitive(entry, "transportUrl"); start(OP_ADD, entry, cJSON_IsString(u) ? u->valuestring : "", name); }
void acct_addon_remove(const char *url, const char *name) { start(OP_REMOVE, NULL, url, name); }
void acct_addons_restore(void) { start(OP_RESTORE, NULL, NULL, "-"); }
/* "Are you sure? 5 addons will be removed" (asked = 0: the question; 1: what was done), the count in the language's own
   words (Arabic: one, two, 3 to 10, 11 and more) and digits */
const char *acct_count_words(int n, int done_) { static char b[200]; char d[24], o[48]; snprintf(d, sizeof d, "%d", n); size_t k = 0;
  if (i18n_rtl()) { for (const char *c = d; *c && k + 3 < sizeof o; c++) { o[k++] = (char)0xd9; o[k++] = (char)(0xa0 + (*c - '0')); } o[k] = 0; } else snprintf(o, sizeof o, "%s", d);
  const char *t = n == 1 ? (done_ ? T("One addon removed from your account") : T("Are you sure? One addon will be removed"))
    : n == 2 ? (done_ ? T("Two addons removed from your account") : T("Are you sure? Two addons will be removed"))
    : n <= 10 ? (done_ ? T1("{n} addons removed from your account", "n", o) : T1("Are you sure? {n} addons will be removed", "n", o))
    : (done_ ? T1("{n} addons were removed from your account", "n", o) : T1("Are you sure? {n} addons are going to be removed", "n", o));
  snprintf(b, sizeof b, "%s", t); return b; }
void acct_addons_remove_many(const char *const *urls, const char *const *names, int n) { if (n <= 0 || !sb_signed_in() || J.busy) { if (J.busy) toast(T("One change at a time: wait a moment"), 2500, NULL); return; }
  char nm[600] = ""; for (int i = 0; i < n; i++) { size_t L = strlen(nm); snprintf(nm + L, sizeof nm - L, "%s«%s»", i ? " " : "", names && names[i] ? names[i] : ""); }
  pendUrls = cJSON_CreateArray(); pendMany = n; for (int i = 0; i < n; i++) cJSON_AddItemToArray(pendUrls, cJSON_CreateString(urls[i] ? urls[i] : ""));
  if (!start(OP_REMOVE_MANY, NULL, NULL, nm)) { cJSON_Delete(pendUrls); pendUrls = NULL; } }
