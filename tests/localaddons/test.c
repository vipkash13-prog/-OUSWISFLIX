/* a guest's addons (core/localaddons.c): their links read as Stremio reads them, the manifest checked, each kept once,
   on this TV only (never an account): tests/localaddons/run.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
/* the store's root, stood in */
static cJSON *ROOT;
cJSON *store_root_node(const char *k) { return cJSON_GetObjectItemCaseSensitive(ROOT, k); }
const char *store_root_get(const char *k, const char *def) { cJSON *v = store_root_node(k); return cJSON_IsString(v) ? v->valuestring : def; }
void store_root_set(const char *k, const char *v) { cJSON_DeleteItemFromObjectCaseSensitive(ROOT, k); if (v) cJSON_AddStringToObject(ROOT, k, v); }
void store_root_set_node(const char *k, cJSON *n) { cJSON_DeleteItemFromObjectCaseSensitive(ROOT, k); cJSON_AddItemToObject(ROOT, k, n); }
static cJSON *ACCT; cJSON *store_node(const char *k) { return !strcmp(k, "addons") ? ACCT : NULL; }
/* the network, stood in: each address's answer */
static int asked;
unsigned char *net_fetch_sync(const char *url, size_t *len, int *st, int t) { (void)t; asked++; const char *b = NULL; *st = 200;
  if (!strcmp(url, "https://good.example/abc/manifest.json")) b = "{\"id\":\"x.good\",\"name\":\"بقالة تجريبية\",\"version\":\"1.0.0\",\"resources\":[\"catalog\"],\"catalogs\":[]}";
  else if (!strcmp(url, "https://good.example/plain/manifest.json")) b = "{\"id\":\"x.plain\",\"name\":\"Plain\",\"version\":\"1.0.0\",\"resources\":[\"stream\"]}";
  else if (!strcmp(url, "https://good.example/acct/manifest.json")) b = "{\"id\":\"x.acct\",\"name\":\"For the account\",\"version\":\"1.0.0\",\"resources\":[\"stream\"]}";
  else if (!strcmp(url, "https://page.example/manifest.json")) b = "<html>not an addon</html>";
  else if (!strcmp(url, "https://half.example/manifest.json")) b = "{\"id\":\"x.half\",\"name\":\"Half\"}";
  else if (!strcmp(url, "https://gone.example/manifest.json")) { *st = 404; b = "{}"; }
  else { *st = 0; return NULL; }
  *len = strlen(b); unsigned char *r = malloc(*len + 1); memcpy(r, b, *len + 1); return r; }
static int handlerSet; void httpd_set_addon_handler(int (*fn)(const char *)) { handlerSet = fn != NULL; }
/* OUSWISFLIX: signed in: the account's own way (core/acctaddons.c), stood in */
static int signedIn, phoneAcct = -1, acctAdds; static char acctUrl[300]; int sb_signed_in(void) { return signedIn; } void httpd_set_addon_account(int on) { phoneAcct = on; }
void acct_addon_add(const cJSON *e, const char *nm) { (void)nm; acctAdds++; snprintf(acctUrl, sizeof acctUrl, "%s", cJSON_GetObjectItem(e, "transportUrl")->valuestring); }
static char lastToast[400]; void toast(const char *m, int ms, const char *k) { (void)ms; (void)k; snprintf(lastToast, sizeof lastToast, "%s", m); }
const char *T(const char *s) { return s; }
const char *T1(const char *s, const char *k, const char *v) { (void)k; static char b[400]; snprintf(b, sizeof b, "%s %s", s, v); return b; }
static int invalidated, refreshed; void board_addons_changed(void) { invalidated++; } void board_refresh_quiet(void) { refreshed++; } void settings_addons_changed(void) {} /* (Home and Discover marked to be made again, and the one on screen made again now) */
#include "core/localaddons.c"
static int fails;
#define CHECK(c, w) do { if (!(c)) { printf("FAIL: %s\n", w); fails++; } else printf("ok: %s\n", w); } while (0)
int main(void) {
  ROOT = cJSON_CreateObject(); ACCT = cJSON_Parse("[{\"transportUrl\":\"https://acct.example/manifest.json\",\"manifest\":{\"id\":\"a\"}}]");
  localaddons_pump(); CHECK(handlerSet, "the phone page's handler set");
  CHECK(!ox_guest(), "not a guest at first"); ox_guest_set(1); CHECK(ox_guest(), "in as a guest: kept"); ox_guest_set(0); CHECK(!ox_guest(), "signed in: no longer a guest");
  CHECK(localaddons_add("not a link") == 400 && localaddons_add("ftp://x/manifest.json") == 400 && localaddons_add("https://a b/manifest.json") == 400, "not a link: 400 (nothing asked)");
  asked = 0; CHECK(localaddons_add("  stremio://good.example/abc/manifest.json ") == 204 && asked == 1, "stremio:// read as https://, spaces trimmed: added");
  CHECK(localaddons_add("https://good.example/abc/manifest.json") == 409, "the same addon again: 409 (before it is even kept)");
  localaddons_pump(); { const cJSON *l = localaddons_list(); CHECK(l && cJSON_GetArraySize(l) == 1 && !strcmp(cJSON_GetObjectItem(cJSON_GetArrayItem(l, 0), "transportUrl")->valuestring, "https://good.example/abc/manifest.json") && invalidated == 1 && refreshed == 1, "kept on the TV (the store's root), Home made again"); }
  CHECK(strstr(lastToast, "بقالة تجريبية") != NULL, "its Arabic name said as it is");
  CHECK(localaddons_add("https://good.example/plain") == 204, "a link without /manifest.json: it is added to it");
  CHECK(localaddons_add("https://acct.example/manifest.json") == 409, "one the account already has: 409");
  CHECK(localaddons_add("https://page.example") == 422 && localaddons_add("https://half.example/manifest.json") == 422, "a page, or a manifest missing its parts: 422 (not an addon)");
  CHECK(localaddons_add("https://gone.example/manifest.json") == 422, "a link the site doesn't have (404): 422");
  CHECK(localaddons_add("https://nowhere.example/manifest.json") == 502, "no answer: 502");
  localaddons_pump(); CHECK(cJSON_GetArraySize(localaddons_list()) == 2, "two kept, each once");
  CHECK(cJSON_GetArraySize(ACCT) == 1, "the account's list never touched");
  CHECK(phoneAcct == 0, "no one signed in: the phone page says the TV");
  signedIn = 1; CHECK(localaddons_add("https://good.example/acct/manifest.json") == 204, "signed in: an addon checked as before");
  localaddons_pump(); CHECK(acctAdds == 1 && !strcmp(acctUrl, "https://good.example/acct/manifest.json") && cJSON_GetArraySize(localaddons_list()) == 2, "signed in: it goes to the account's own way, not kept on the TV");
  CHECK(phoneAcct == 1, "signed in: the phone page says the account");
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0; }
