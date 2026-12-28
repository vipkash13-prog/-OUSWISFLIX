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

enum { OP_ADD = ACCT_ADD, OP_REMOVE = ACCT_REMOVE, OP_RESTORE = 3 };
static struct { int busy, op; cJSON *entry, *next; char url[1100], name[128]; int before; } J;
int acct_addons_busy(void) { return J.busy; }
int acct_backup_has(void) { return cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(store_node("oxAddonsBackup"), "addons")); }
const char *acct_backup_when(void) { const cJSON *w = cJSON_GetObjectItemCaseSensitive(store_node("oxAddonsBackup"), "at"); return cJSON_IsString(w) ? w->valuestring : ""; }
static void done(const char *msg) { cJSON_Delete(J.entry); cJSON_Delete(J.next); J.entry = J.next = NULL; J.busy = 0; if (msg) toast(msg, 3500, NULL); }
static void refreshed(int changed, void *ud) { (void)ud; (void)changed; extern void localaddons_urls_sync(void); localaddons_urls_sync(); extern void board_addons_changed(void), board_refresh_quiet(void), settings_addons_changed(void); board_addons_changed(); board_refresh_quiet(); settings_addons_changed(); }
static void on_set(int st, const unsigned char *b, size_t n, void *ud) { (void)n; (void)ud;
  cJSON *j = st == 200 ? net_json(b) : NULL; sb_session_check(j); const cJSON *r = cJSON_GetObjectItemCaseSensitive(j, "result");
  int ok = r && (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "success")) || cJSON_IsObject(r)) && !cJSON_GetObjectItemCaseSensitive(j, "error");
  int after = cJSON_GetArraySize(J.next);
  if (!ok) { fprintf(stderr, "[addons] account: not saved (%d): nothing changed on the account\n", st); net_json_free(j); done(T("It didn\xe2\x80\x99t save to your account: nothing changed. Try again")); return; }
  fprintf(stderr, "[addons] account: %s «%s» saved: %d addons, %d before%s\n", J.op == OP_ADD ? "added" : J.op == OP_REMOVE ? "removed" : "the list brought back:", J.name, after, J.before, J.op == OP_RESTORE ? "" : ", the others as they were");
  char m[300]; snprintf(m, sizeof m, "%s", J.op == OP_ADD ? T1("Added to your account: {name}", "name", J.name) : J.op == OP_REMOVE ? T1("Removed from your account: {name}", "name", J.name) : T("Your addon list is back as it was"));
  net_json_free(j); done(m); sb_sync_addons(refreshed, NULL); }
static void on_get(int st, const unsigned char *b, size_t n, void *ud) { (void)n; (void)ud;
  cJSON *j = st == 200 ? net_json(b) : NULL; sb_session_check(j); const cJSON *fresh = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(j, "result"), "addons");
  if (!cJSON_IsArray(fresh) || !cJSON_GetArraySize(fresh)) { fprintf(stderr, "[addons] account: the list couldn't be read (%d): nothing written\n", st); net_json_free(j); done(T("Your account\xe2\x80\x99s addon list couldn\xe2\x80\x99t be read: nothing changed")); return; }
  J.before = cJSON_GetArraySize(fresh); int why = ACCT_OK;
  if (J.op == OP_RESTORE) { const cJSON *bk = cJSON_GetObjectItemCaseSensitive(store_node("oxAddonsBackup"), "addons"); J.next = cJSON_IsArray(bk) && cJSON_GetArraySize(bk) ? cJSON_Duplicate(bk, 1) : NULL; if (!J.next) why = ACCT_BAD; }
  else J.next = acct_list_change(fresh, J.op, J.entry, J.url, &why);
  if (!J.next) { static const char *const W[] = { "", "already on your account", "not on your account", "kept by Stremio itself", "no list to change" };
    fprintf(stderr, "[addons] account: «%s» %s: nothing written\n", J.name, W[why >= 0 && why <= 4 ? why : 4]); net_json_free(j);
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
static void start(int op, const cJSON *entry, const char *url, const char *name) {
  if (!sb_signed_in()) return; if (J.busy) { toast(T("One change at a time: wait a moment"), 2500, NULL); return; }
  J.busy = 1; J.op = op; J.entry = entry ? cJSON_Duplicate(entry, 1) : NULL; J.next = NULL; snprintf(J.url, sizeof J.url, "%s", url ? url : ""); snprintf(J.name, sizeof J.name, "%s", name ? name : "");
  fprintf(stderr, "[addons] account: %s «%s»: its list read first\n", op == OP_ADD ? "adding" : op == OP_REMOVE ? "removing" : "bringing back the list kept", J.name);
  cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "authKey", sb_auth_key()); cJSON_AddBoolToObject(o, "update", 1); char *body = cJSON_PrintUnformatted(o); cJSON_Delete(o);
  net_post_json(STREMIO_API "/api/addonCollectionGet", body, on_get, NULL); free(body); toast(T("Saving to your account\xe2\x80\xa6"), 8000, NULL); }
void acct_addon_add(const cJSON *entry, const char *name) { const cJSON *u = cJSON_GetObjectItemCaseSensitive(entry, "transportUrl"); start(OP_ADD, entry, cJSON_IsString(u) ? u->valuestring : "", name); }
void acct_addon_remove(const char *url, const char *name) { start(OP_REMOVE, NULL, url, name); }
void acct_addons_restore(void) { start(OP_RESTORE, NULL, NULL, "-"); }
