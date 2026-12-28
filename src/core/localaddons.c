/* OUSWISFLIX: a guest's addons (see localaddons.h). Kept under the store's root ("oxLocalAddons"), apart from the
   account's list ("addons", which signing in replaces): a guest who signs in later loses none of them. */
#include "core/localaddons.h"
#include "core/store.h"
#include "core/net.h"
#include "core/json.h"
#include "core/httpd.h"
#include "core/app.h"
#include "core/i18n.h"
#include "core/stremio.h"
#include "core/acctaddons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <ctype.h>

int ox_guest(void) { return !strcmp(store_root_get("oxGuest", ""), "1"); }
void ox_guest_set(int on) { store_root_set("oxGuest", on ? "1" : NULL); }
static unsigned gen = 1;
unsigned localaddons_gen(void) { return gen; }
const cJSON *localaddons_list(void) { cJSON *l = store_root_node("oxLocalAddons"); return cJSON_IsArray(l) && cJSON_GetArraySize(l) ? l : NULL; }

/* the link as Stremio takes it: stremio:// read as https://, spaces trimmed, ".../manifest.json" at its end */
static int norm(const char *in, char *out, size_t cap) {
  while (*in && isspace((unsigned char)*in)) in++; char t[2048]; snprintf(t, sizeof t, "%s", in); size_t n = strlen(t); while (n && isspace((unsigned char)t[n - 1])) t[--n] = 0;
  const char *p = t; char tmp[2100];
  if (!strncasecmp(p, "stremio://", 10)) { snprintf(tmp, sizeof tmp, "https://%s", p + 10); p = tmp; }
  if (strncasecmp(p, "https://", 8) && strncasecmp(p, "http://", 7)) return 0;
  for (const char *c = p; *c; c++) if ((unsigned char)*c <= 0x20 || *c == '"' || *c == '<' || *c == '>') return 0;
  if (strstr(p, "/manifest.json")) snprintf(out, cap, "%s", p); else snprintf(out, cap, "%s%smanifest.json", p, p[strlen(p) - 1] == '/' ? "" : "/");
  return strlen(out) > 12 && strlen(out) < cap - 1; }

/* what was added, handed to the main thread (the store is the main thread's) */
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static struct { char *entry; char name[128]; } pend[8]; static int npend;
static char urls[64][1100]; static int nurls; /* (the links kept, for "already there" on any thread) */
static int have_url(const char *u) { for (int i = 0; i < nurls; i++) if (!strcmp(urls[i], u)) return 1; return 0; }
static void urls_sync(void) { /* main thread: the kept links as the store has them */
  pthread_mutex_lock(&mu); nurls = 0; const cJSON *l = localaddons_list(), *e; if (l) cJSON_ArrayForEach(e, l) if (nurls < 64) snprintf(urls[nurls++], sizeof urls[0], "%s", js_str(e, "transportUrl", ""));
  cJSON *a = store_node("addons"); if (cJSON_IsArray(a)) cJSON_ArrayForEach(e, a) if (nurls < 64) snprintf(urls[nurls++], sizeof urls[0], "%s", js_str(e, "transportUrl", "")); pthread_mutex_unlock(&mu); }

int localaddons_add(const char *link) {
  char u[1100]; if (!link || !norm(link, u, sizeof u)) { fprintf(stderr, "[addons] a link that isn't an addon's address\n"); return 400; }
  pthread_mutex_lock(&mu); int dup = have_url(u); pthread_mutex_unlock(&mu); if (dup) { fprintf(stderr, "[addons] already on this TV\n"); return 409; }
  size_t len = 0; int st = 0; unsigned char *b = net_fetch_sync(u, &len, &st, 15000);
  if (!b || st != 200) { free(b); fprintf(stderr, "[addons] its manifest didn't come (%d)\n", st); return st >= 400 && st < 500 ? 422 : 502; }
  cJSON *m = cJSON_ParseWithLength((const char *)b, len); free(b);
  const char *id = js_str(m, "id", ""), *nm = js_str(m, "name", ""), *ver = js_str(m, "version", "");
  int res = cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(m, "resources")) || cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(m, "catalogs"));
  if (!cJSON_IsObject(m) || !*id || !*nm || !*ver || !res) { cJSON_Delete(m); fprintf(stderr, "[addons] not an addon's manifest\n"); return 422; }
  cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "transportUrl", u); cJSON_AddStringToObject(e, "transportName", "http"); cJSON_AddItemToObject(e, "manifest", m); cJSON_AddItemToObject(e, "flags", cJSON_CreateObject());
  char name[128]; snprintf(name, sizeof name, "%s", nm); /* (its name kept before the manifest goes with the entry) */
  char *txt = cJSON_PrintUnformatted(e); cJSON_Delete(e); if (!txt) return 502;
  pthread_mutex_lock(&mu); int ok = npend < 8 && !have_url(u); if (ok) { pend[npend].entry = txt; snprintf(pend[npend].name, sizeof pend[0].name, "%s", name); npend++; if (nurls < 64) snprintf(urls[nurls++], sizeof urls[0], "%s", u); } pthread_mutex_unlock(&mu);
  if (!ok) { free(txt); return 409; }
  return 204; }

static char lastMsg[300]; static int lastSt;
static void *add_job(void *a) { char *link = a; int st = localaddons_add(link); free(link); pthread_mutex_lock(&mu); lastSt = st ? st : 502; pthread_mutex_unlock(&mu); return NULL; }
void localaddons_add_async(const char *link) { char *c = strdup(link ? link : ""); pthread_t t; if (c && !pthread_create(&t, NULL, add_job, c)) { pthread_detach(t); toast(T("Checking the addon\xe2\x80\xa6"), 15000, NULL); return; } free(c); }

void localaddons_pump(void) {
  static int synced; if (!synced) { synced = 1; urls_sync(); localaddons_init(); }
  { static int was = -1; int si = sb_signed_in(); if (si != was) { was = si; httpd_set_addon_account(si); } } /* (the phone page's words: the account or this TV) */
  pthread_mutex_lock(&mu); int n = npend, st = lastSt; lastSt = 0; char *ent[8]; char nm[8][128]; for (int i = 0; i < n; i++) { ent[i] = pend[i].entry; snprintf(nm[i], sizeof nm[i], "%s", pend[i].name); } npend = 0; pthread_mutex_unlock(&mu);
  for (int i = 0; i < n; i++) { cJSON *e = cJSON_Parse(ent[i]); free(ent[i]); if (!e) continue;
    if (sb_signed_in()) { acct_addon_add(e, nm[i]); cJSON_Delete(e); continue; } /* OUSWISFLIX: signed in: saved to the account, safely (core/acctaddons.c) */
    cJSON *l = store_root_node("oxLocalAddons"); cJSON *nl = cJSON_IsArray(l) ? cJSON_Duplicate(l, 1) : cJSON_CreateArray(); cJSON_AddItemToArray(nl, e); store_root_set_node("oxLocalAddons", nl); gen++;
    fprintf(stderr, "[addons] added on this TV: «%s» (%d on this TV)\n", nm[i], cJSON_GetArraySize(nl));
    snprintf(lastMsg, sizeof lastMsg, "%s", T1("Addon added: {name}", "name", nm[i])); toast(lastMsg, 3000, NULL);
    extern void board_addons_changed(void), board_refresh_quiet(void), settings_addons_changed(void); board_addons_changed(); board_refresh_quiet(); settings_addons_changed(); } /* (Home and Discover made again with its catalogs: made in place now when one is on screen, the rows keeping what they have, as an addon filled from its own manifest is; else when next shown. The addons' page with it) */
  if (st && st != 204) toast(T(st == 400 ? "That isn\xe2\x80\x99t an addon\xe2\x80\x99s link" : st == 409 ? "This addon is already on the TV" : st == 422 ? "That link isn\xe2\x80\x99t an addon" : "The addon didn\xe2\x80\x99t answer. Check the link and try again"), 3500, NULL); }

void localaddons_urls_sync(void) { urls_sync(); } /* (after the account's list changed: "already there" as it is now) */
static int from_phone(const char *link) { return localaddons_add(link); } /* (the phone page's Save: the server thread) */
void localaddons_init(void) { httpd_set_addon_handler(from_phone); }
