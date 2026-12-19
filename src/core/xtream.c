/* OUSWISFLIX: Live TV from the user's own Xtream Codes account (see xtream.h). Nothing here is ever printed with its
   address, user name or password: the log says what happened ("[xtream] 1248 channels"), never where. */
#include "core/xtream.h"
#include "core/json.h"
#include "core/addons.h"
#include "core/tmdb.h"
#include "core/store.h"
#include "core/httpd.h"
#include "core/i18n.h"
#include "core/app.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAXACC 8
#define REFRESH_S (6 * 3600)
typedef struct { char name[96], server[300], user[128], pass[128]; } Acc;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; /* the accounts (the phone page's Save runs on the server's thread) */
static Acc acc[MAXACC]; static int nacc, active = -1; static char accPath[600];
static cJSON *extra; /* per account, on this TV: favourites, recent, hidden categories; and the code (hashed) */
static unsigned gen, addonGen, accGen; static int inited; /* (accGen: an account or the code changed, from the phone or here) */

/* ---- the lists of the account in use ---- */
static XtCat *cats[3]; static int ncats[3];
static XtCh *chs; static int nchs;
static XtVod *vods[2]; static int nvods[2]; /* [0] films, [1] series */
static XtInfo info;
static int haveLists, loading, pend; static double loadedAt; static time_t updAt; /* (updAt: when the lists last came from the server) */
static unsigned loadGen;
static int unlocked; /* the code was given: the adult categories open until the app closes */

static double now_s(void) { return app_now(); }
static unsigned fnv(const char *s) { unsigned h = 2166136261u; for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h; }
static void acc_key(int i, char *out, size_t cap) { char t[600]; snprintf(t, sizeof t, "%s|%s", acc[i].server, acc[i].user); snprintf(out, cap, "a%08x", fnv(t)); }
static const char *cur_key(void) { static char k[16]; if (active < 0 || active >= nacc) return ""; acc_key(active, k, sizeof k); return k; }

/* ---- the accounts file (this TV only, readable by the app alone) ---- */
static void save_locked(void) {
  cJSON *o = cJSON_CreateObject(), *a = cJSON_AddArrayToObject(o, "accounts");
  for (int i = 0; i < nacc; i++) { cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "name", acc[i].name); cJSON_AddStringToObject(e, "server", acc[i].server); cJSON_AddStringToObject(e, "user", acc[i].user); cJSON_AddStringToObject(e, "pass", acc[i].pass); cJSON_AddItemToArray(a, e); }
  cJSON_AddNumberToObject(o, "active", active);
  if (extra) cJSON_AddItemToObject(o, "extra", cJSON_Duplicate(extra, 1));
  char *s = cJSON_PrintUnformatted(o); cJSON_Delete(o); if (!s) return;
  char tmp[640]; snprintf(tmp, sizeof tmp, "%s.tmp", accPath); FILE *f = fopen(tmp, "wb");
  if (f) { size_t n = strlen(s); int ok = fwrite(s, 1, n, f) == n; if (fclose(f) != 0) ok = 0; chmod(tmp, 0600); if (ok) rename(tmp, accPath); else remove(tmp); }
  free(s); }
static void load_file(void) {
  FILE *f = fopen(accPath, "rb"); if (!f) return; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n <= 0 || n > 4 << 20) { fclose(f); return; } char *b = malloc((size_t)n + 1); if (!b) { fclose(f); return; }
  size_t got = fread(b, 1, (size_t)n, f); fclose(f); b[got] = 0; cJSON *o = cJSON_Parse(b); free(b); if (!o) return;
  const cJSON *e; nacc = 0; cJSON_ArrayForEach(e, js_arr(o, "accounts")) { if (nacc >= MAXACC) break; Acc *x = &acc[nacc]; snprintf(x->name, sizeof x->name, "%s", js_str(e, "name", "")); snprintf(x->server, sizeof x->server, "%s", js_str(e, "server", "")); snprintf(x->user, sizeof x->user, "%s", js_str(e, "user", "")); snprintf(x->pass, sizeof x->pass, "%s", js_str(e, "pass", "")); if (x->server[0] && x->user[0]) nacc++; }
  active = (int)js_num(o, "active", nacc ? 0 : -1); if (active >= nacc) active = nacc ? 0 : -1;
  cJSON *x = cJSON_DetachItemFromObject(o, "extra"); if (cJSON_IsObject(x)) { cJSON_Delete(extra); extra = x; } else cJSON_Delete(x);
  cJSON_Delete(o); }
static cJSON *xnode(const char *what) { /* this account's list of something (created when missing) */
  if (!extra) extra = cJSON_CreateObject(); const char *k = cur_key(); if (!*k) return NULL;
  cJSON *a = cJSON_GetObjectItem(extra, k); if (!cJSON_IsObject(a)) { cJSON_DeleteItemFromObject(extra, k); a = cJSON_AddObjectToObject(extra, k); }
  cJSON *l = cJSON_GetObjectItem(a, what); if (!cJSON_IsArray(l)) { cJSON_DeleteItemFromObject(a, what); l = cJSON_AddArrayToObject(a, what); } return l; }

/* ---- addresses ---- */
static void enc(const char *s, char *out, size_t cap) { addon_urlenc(s, out, cap); }
static int api_url(const Acc *a, const char *action, const char *more, char *out, size_t cap) {
  char u[400], p[400]; enc(a->user, u, sizeof u); enc(a->pass, p, sizeof p);
  return snprintf(out, cap, "%s/player_api.php?username=%s&password=%s%s%s%s", a->server, u, p, action && *action ? "&action=" : "", action ? action : "", more ? more : "") < (int)cap; }
static void norm_server(const char *in, char *out, size_t cap) {
  char t[300]; size_t o = 0; for (const char *p = in; *p && o + 1 < sizeof t; p++) if (!isspace((unsigned char)*p)) t[o++] = *p; t[o] = 0;
  char *q = strstr(t, "/player_api.php"); if (q) *q = 0; q = strstr(t, "/get.php"); if (q) *q = 0;
  size_t n = strlen(t); while (n && t[n - 1] == '/') t[--n] = 0;
  if (strncasecmp(t, "http://", 7) && strncasecmp(t, "https://", 8)) snprintf(out, cap, "http://%s", t); else snprintf(out, cap, "%s", t); }
static void host_of(const char *server, char *out, size_t cap) { const char *h = strstr(server, "://"); h = h ? h + 3 : server; size_t k = strcspn(h, ":/"); if (k >= cap) k = cap - 1; memcpy(out, h, k); out[k] = 0; }
static void media_url(const char *kind, int id, const char *ext, char *out, size_t cap) {
  if (active < 0) { out[0] = 0; return; } const Acc *a = &acc[active]; char u[400], p[400]; enc(a->user, u, sizeof u); enc(a->pass, p, sizeof p);
  snprintf(out, cap, "%s/%s/%s/%s/%d.%s", a->server, kind, u, p, id, ext && *ext ? ext : "mp4"); }

/* ---- small readers (a field may come as a number or a string) ---- */
static const char *jstr(const cJSON *o, const char *k, char *buf, size_t cap) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k); if (cJSON_IsString(v) && v->valuestring) return v->valuestring;
  if (cJSON_IsNumber(v)) { if (v->valuedouble == (double)(long long)v->valuedouble) snprintf(buf, cap, "%lld", (long long)v->valuedouble); else snprintf(buf, cap, "%.1f", v->valuedouble); return buf; } return ""; }
static long jnum(const cJSON *o, const char *k) { char b[32]; const char *s = jstr(o, k, b, sizeof b); return *s ? atol(s) : 0; }
static int b64v(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1; }
static void b64dec(const char *in, char *out, size_t cap) {
  size_t o = 0; int acc_ = 0, bits = 0, any = 0;
  for (const char *p = in; *p && o + 1 < cap; p++) { int v = b64v((unsigned char)*p); if (v < 0) { if (*p == '=' || isspace((unsigned char)*p)) continue; snprintf(out, cap, "%s", in); return; } any = 1; acc_ = (acc_ << 6) | v; bits += 6; if (bits >= 8) { bits -= 8; out[o++] = (char)((acc_ >> bits) & 0xff); } }
  out[o] = 0; if (!any) snprintf(out, cap, "%s", in); }

/* ---- adult categories ---- */
static int adult_name(const char *n) {
  static const char *const W[] = { "adult", "xxx", "18+", "+18", "porn", "for adults", "\xd9\x84\xd9\x84\xd9\x83\xd8\xa8\xd8\xa7\xd8\xb1", "\xd9\x83\xd8\xa8\xd8\xa7\xd8\xb1" }; /* للكبار، كبار */
  char l[128]; size_t i = 0; for (; n[i] && i + 1 < sizeof l; i++) l[i] = (char)tolower((unsigned char)n[i]); l[i] = 0;
  for (size_t k = 0; k < sizeof W / sizeof W[0]; k++) if (strstr(l, W[k])) return 1; return 0; }

/* ---- the TV's copy of the lists ---- */
static const char *const PART[7] = { "info", "live_categories", "live_streams", "vod_categories", "vod_streams", "series_categories", "series" };
static const char *const ACTION[7] = { "", "get_live_categories", "get_live_streams", "get_vod_categories", "get_vod_streams", "get_series_categories", "get_series" };
static void cache_path(int part, char *out, size_t cap) { snprintf(out, cap, "%s/xt_%s_%s.json", store_data_dir(), cur_key(), PART[part]); }
static void cache_put(int part, const unsigned char *b, size_t n) {
  char p[700], t[720]; cache_path(part, p, sizeof p); snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "wb"); if (!f) return;
  int ok = fwrite(b, 1, n, f) == n; if (fclose(f) != 0) ok = 0; chmod(t, 0600); if (ok) rename(t, p); else remove(t); }
static void cache_clear(const char *key) { for (int i = 0; i < 7; i++) { char p[700]; snprintf(p, sizeof p, "%s/xt_%s_%s.json", store_data_dir(), key, PART[i]); remove(p); } }

static void cat_counts(void) {
  for (int k = 0; k < 3; k++) for (int i = 0; i < ncats[k]; i++) cats[k][i].n = 0;
  #define BUMP(K, C) do { for (int q = 0; q < ncats[K]; q++) if (!strcmp(cats[K][q].id, (C))) { cats[K][q].n++; break; } } while (0)
  for (int i = 0; i < nchs; i++) BUMP(XT_LIVE, chs[i].cat);
  for (int i = 0; i < nvods[0]; i++) BUMP(XT_VOD, vods[0][i].cat);
  for (int i = 0; i < nvods[1]; i++) BUMP(XT_SER, vods[1][i].cat);
  #undef BUMP
}
static void take(int part, const cJSON *j) { /* one list, as the server or the TV's copy has it */
  char b[64];
  if (part == 0) { const cJSON *u = js_obj(j, "user_info"); if (!u) return; memset(&info, 0, sizeof info); info.has = 1;
    snprintf(info.status, sizeof info.status, "%s", jstr(u, "status", b, sizeof b)); info.exp = jnum(u, "exp_date"); info.active = (int)jnum(u, "active_cons"); info.maxc = (int)jnum(u, "max_connections");
    long d = info.exp > 0 ? (info.exp - (long)time(NULL)) : -1; info.days = info.exp > 0 ? (int)(d > 0 ? (d + 86399) / 86400 : 0) : -1; return; }
  if (part == 1 || part == 3 || part == 5) { int k = part == 1 ? XT_LIVE : part == 3 ? XT_VOD : XT_SER; int n = cJSON_GetArraySize(j); free(cats[k]); cats[k] = calloc((size_t)(n ? n : 1), sizeof(XtCat)); ncats[k] = 0;
    const cJSON *e; cJSON_ArrayForEach(e, j) { XtCat *c = &cats[k][ncats[k]]; snprintf(c->id, sizeof c->id, "%s", jstr(e, "category_id", b, sizeof b)); snprintf(c->name, sizeof c->name, "%s", jstr(e, "category_name", b, sizeof b)); if (!c->id[0]) continue; c->adult = adult_name(c->name); ncats[k]++; }
    cat_counts(); return; }
  if (part == 2) { int n = cJSON_GetArraySize(j); free(chs); chs = calloc((size_t)(n ? n : 1), sizeof(XtCh)); nchs = 0; const cJSON *e;
    cJSON_ArrayForEach(e, j) { XtCh *c = &chs[nchs]; c->sid = (int)jnum(e, "stream_id"); if (c->sid <= 0) continue; c->num = (int)jnum(e, "num"); if (c->num <= 0) c->num = nchs + 1;
      snprintf(c->name, sizeof c->name, "%s", jstr(e, "name", b, sizeof b)); snprintf(c->icon, sizeof c->icon, "%s", jstr(e, "stream_icon", b, sizeof b)); snprintf(c->cat, sizeof c->cat, "%s", jstr(e, "category_id", b, sizeof b)); snprintf(c->epg, sizeof c->epg, "%s", jstr(e, "epg_channel_id", b, sizeof b)); nchs++; }
    cat_counts(); return; }
  if (part == 4 || part == 6) { int v = part == 6; int n = cJSON_GetArraySize(j); free(vods[v]); vods[v] = calloc((size_t)(n ? n : 1), sizeof(XtVod)); nvods[v] = 0; const cJSON *e;
    cJSON_ArrayForEach(e, j) { XtVod *x = &vods[v][nvods[v]]; x->id = (int)jnum(e, v ? "series_id" : "stream_id"); if (x->id <= 0) continue;
      snprintf(x->name, sizeof x->name, "%s", jstr(e, "name", b, sizeof b)); snprintf(x->icon, sizeof x->icon, "%s", jstr(e, v ? "cover" : "stream_icon", b, sizeof b)); snprintf(x->cat, sizeof x->cat, "%s", jstr(e, "category_id", b, sizeof b));
      snprintf(x->ext, sizeof x->ext, "%s", jstr(e, "container_extension", b, sizeof b)); snprintf(x->rating, sizeof x->rating, "%s", jstr(e, "rating", b, sizeof b));
      { const char *d = jstr(e, v ? "releaseDate" : "releasedate", b, sizeof b); if (strlen(d) >= 4 && isdigit((unsigned char)d[0])) snprintf(x->year, sizeof x->year, "%.4s", d); }
      x->added = jnum(e, v ? "last_modified" : "added"); nvods[v]++; }
    cat_counts(); return; } }

typedef struct { unsigned g; int part, fromDisk; } LoadUd;
static void fetch_part(int part);
static void part_done(void) {
  if (--pend > 0) return; loading = 0; haveLists = 1; loadedAt = now_s(); gen++;
  fprintf(stderr, "[xtream] %d channels, %d films, %d series (%d, %d, %d categories)\n", nchs, nvods[0], nvods[1], ncats[0], ncats[1], ncats[2]); }
static void on_part(int st, const unsigned char *body, size_t len, void *ud) {
  LoadUd *u = ud; int part = u->part, disk = u->fromDisk; unsigned g = u->g; free(u);
  if (g != loadGen) return; /* (another account since) */
  cJSON *j = st == 200 ? net_json(body) : NULL;
  int ok = j && (part == 0 ? cJSON_IsObject(j) : cJSON_IsArray(j));
  if (ok) { take(part, j); if (!disk) { cache_put(part, body, len); if (part == 2) updAt = time(NULL); } }
  if (j) net_json_free(j);
  if (disk && !ok) { fetch_part(part); return; } /* (no copy on the TV: the server) */
  if (!disk && !ok) fprintf(stderr, "[xtream] the server didn't send its %s (HTTP %d)\n", PART[part], st);
  part_done(); }
static void fetch_part(int part) {
  if (active < 0) { part_done(); return; } char url[1200]; if (!api_url(&acc[active], ACTION[part], NULL, url, sizeof url)) { part_done(); return; }
  LoadUd *u = malloc(sizeof *u); if (!u) { part_done(); return; } u->g = loadGen; u->part = part; u->fromDisk = 0;
  if (!net_get_timeout(url, 120000, on_part, u)) { free(u); part_done(); } }
static void load(int fromDisk) {
  loadGen++; loading = 1; pend = 7; int fresh = 0;
  if (fromDisk) { char p[700]; struct stat sb; cache_path(2, p, sizeof p); if (stat(p, &sb) == 0) { updAt = sb.st_mtime; fresh = time(NULL) - sb.st_mtime < REFRESH_S; } }
  for (int i = 0; i < 7; i++) {
    if (fromDisk && fresh) { char p[700]; cache_path(i, p, sizeof p); LoadUd *u = malloc(sizeof *u); if (!u) { part_done(); continue; } u->g = loadGen; u->part = i; u->fromDisk = 1; if (!net_file(p, on_part, u)) { free(u); fetch_part(i); } }
    else fetch_part(i); } }
static void clear_lists(void) {
  for (int k = 0; k < 3; k++) { free(cats[k]); cats[k] = NULL; ncats[k] = 0; } free(chs); chs = NULL; nchs = 0;
  for (int v = 0; v < 2; v++) { free(vods[v]); vods[v] = NULL; nvods[v] = 0; } memset(&info, 0, sizeof info); haveLists = 0; }

/* ---- the phone page's Save (the server's thread): the account checked before it is kept ---- */
static int check_and_add(const char *server, const char *user, const char *pass, const char *name) {
  Acc a; memset(&a, 0, sizeof a); norm_server(server, a.server, sizeof a.server);
  { const char *s = user; while (isspace((unsigned char)*s)) s++; snprintf(a.user, sizeof a.user, "%s", s); size_t n = strlen(a.user); while (n && isspace((unsigned char)a.user[n - 1])) a.user[--n] = 0; }
  snprintf(a.pass, sizeof a.pass, "%s", pass); snprintf(a.name, sizeof a.name, "%s", name ? name : "");
  if (strlen(a.server) < 10 || !a.user[0] || !a.pass[0]) return 400;
  char url[1200]; if (!api_url(&a, NULL, NULL, url, sizeof url)) return 400;
  size_t len = 0; int st = 0; unsigned char *b = net_fetch_sync(url, &len, &st, 15000);
  if (!b || st <= 0) { free(b); fprintf(stderr, "[xtream] an account's server didn't answer\n"); return 502; }
  cJSON *j = cJSON_Parse((const char *)b); free(b); const cJSON *u = js_obj(j, "user_info"); char t[32];
  int ok = u && (jnum(u, "auth") == 1 || !strcasecmp(jstr(u, "auth", t, sizeof t), "1")); const char *status = u ? jstr(u, "status", t, sizeof t) : "";
  if (ok && *status && strcasecmp(status, "Active")) ok = 0; cJSON_Delete(j);
  if (!ok) { fprintf(stderr, "[xtream] an account was refused by its server (HTTP %d)\n", st); return 401; }
  if (!a.name[0]) host_of(a.server, a.name, sizeof a.name);
  pthread_mutex_lock(&mu); int at = -1; for (int i = 0; i < nacc; i++) if (!strcmp(acc[i].server, a.server) && !strcmp(acc[i].user, a.user)) at = i;
  if (at < 0 && nacc < MAXACC) at = nacc++; if (at >= 0) { acc[at] = a; active = at; save_locked(); } pthread_mutex_unlock(&mu);
  if (at < 0) return 507;
  fprintf(stderr, "[xtream] an account was checked and kept (%d on this TV)\n", nacc);
  return 204; }
static volatile int phoneAdded; /* (the main thread loads the account the phone added) */
static int from_phone(const char *server, const char *user, const char *pass, const char *name) { int r = check_and_add(server, user, pass, name); if (r == 204) phoneAdded = 1; return r; }
static int pin_from_phone(const char *pin) {
  size_t n = strlen(pin); if (n < 4 || n > 8) return 400; for (size_t i = 0; i < n; i++) if (!isdigit((unsigned char)pin[i])) return 400;
  char h[32]; snprintf(h, sizeof h, "%08x", fnv(pin) ^ 0x5bd1e995u);
  pthread_mutex_lock(&mu); if (!extra) extra = cJSON_CreateObject(); cJSON_DeleteItemFromObject(extra, "pin"); cJSON_AddStringToObject(extra, "pin", h); save_locked(); pthread_mutex_unlock(&mu);
  phoneAdded = 2; return 204; }

static void urldec(const char *in, char *out, size_t cap);
static void *test_add(void *arg) { char *c = arg, *f[4] = { c, NULL, NULL, NULL }; for (int i = 1; i < 4; i++) { char *b = f[i - 1] ? strchr(f[i - 1], '|') : NULL; if (b) { *b = 0; f[i] = b + 1; } }
  char nm[200] = ""; if (f[3]) urldec(f[3], nm, sizeof nm); if (f[1] && f[2]) { int r = from_phone(f[0], f[1], f[2], nm); fprintf(stderr, "[xtream] the test account: %d\n", r); } free(c); return NULL; }
void xt_init(void) {
  if (inited) return; inited = 1;
  snprintf(accPath, sizeof accPath, "%s/xtream.json", store_data_dir());
  pthread_mutex_lock(&mu); load_file(); pthread_mutex_unlock(&mu);
  httpd_set_xtream_handler(from_phone); httpd_set_xtpin_handler(pin_from_phone);
  if (active >= 0) { addonGen++; load(1); }
  const char *t = getenv("SB_XT_ADD"); /* tests only: "server|user|pass|name" (the name %-encoded), added as the phone's page would (checked first) */
  if (t && *t) { char *c = strdup(t); pthread_t th; if (c && pthread_create(&th, NULL, test_add, c) == 0) pthread_detach(th); else free(c); } }

/* ---- answers to the addon's requests, handed back on a later frame ---- */
typedef struct Job { unsigned id; NetCb cb; void *ud; char *body; int st, ready, dead; struct Job *next; } Job;
static Job *jobs; static unsigned jobSeq;
static Job *job_new(NetCb cb, void *ud) { Job *j = calloc(1, sizeof *j); if (!j) return NULL; j->id = 0x80000000u | (++jobSeq & 0x7fffffffu); j->cb = cb; j->ud = ud; j->next = jobs; jobs = j; return j; }
static void job_answer(Job *j, int st, cJSON *o) { if (!j) { cJSON_Delete(o); return; } j->st = st; j->body = o ? cJSON_PrintUnformatted(o) : NULL; cJSON_Delete(o); j->ready = 1; }
static unsigned lastTick;
void xt_tick(void) {
  if (!inited) return;
  if (phoneAdded) { int what = phoneAdded; phoneAdded = 0; if (what == 1) { xt_use(active); } gen++; accGen++; }
  if (active >= 0 && haveLists && !loading && now_s() - loadedAt > REFRESH_S) load(0);
  /* (answers in the order asked: the list is newest first) */
  for (;;) { Job *pick = NULL, **pp = NULL; for (Job **q = &jobs; *q; q = &(*q)->next) if ((*q)->ready) { pick = *q; pp = q; }
    if (!pick) break; *pp = pick->next; if (!pick->dead && pick->cb) pick->cb(pick->st, (const unsigned char *)(pick->body ? pick->body : ""), pick->body ? strlen(pick->body) : 0, pick->ud); free(pick->body); free(pick); }
  lastTick++; }
void xt_cancel(unsigned id) { for (Job *j = jobs; j; j = j->next) if (j->id == id) j->dead = 1; }

/* ---- accounts ---- */
unsigned xt_gen(void) { return gen; }
unsigned xt_addon_gen(void) { return addonGen; }
unsigned xt_acc_gen(void) { return accGen; }
int xt_accounts(void) { return nacc; }
const char *xt_acc_name(int i) { return i >= 0 && i < nacc ? acc[i].name : ""; }
int xt_active(void) { return active; }
int xt_has(void) { return active >= 0 && active < nacc; }
int xt_ready(void) { return haveLists; }
int xt_loading(void) { return loading; }
void xt_use(int i) { if (i < 0 || i >= nacc) return; pthread_mutex_lock(&mu); active = i; save_locked(); pthread_mutex_unlock(&mu); clear_lists(); addonGen++; gen++; load(1); }
void xt_remove(int i) {
  if (i < 0 || i >= nacc) return; char k[16]; acc_key(i, k, sizeof k); cache_clear(k);
  pthread_mutex_lock(&mu); if (extra) cJSON_DeleteItemFromObject(extra, k); for (int q = i; q + 1 < nacc; q++) acc[q] = acc[q + 1]; nacc--; memset(&acc[nacc], 0, sizeof acc[nacc]);
  if (active == i) active = nacc ? 0 : -1; else if (active > i) active--; save_locked(); pthread_mutex_unlock(&mu);
  clear_lists(); addonGen++; gen++; if (active >= 0) load(1); fprintf(stderr, "[xtream] an account was removed (%d left)\n", nacc); }
void xt_refresh(void) { if (active >= 0 && !loading) load(0); }
void xt_info(XtInfo *o) { *o = info; o->updated = updAt; snprintf(o->name, sizeof o->name, "%s", xt_acc_name(active)); }

/* ---- lists ---- */
int xt_cat_hidden(int kind, const char *id) { const cJSON *h = xnode("hidden"), *e; char k[40]; snprintf(k, sizeof k, "%d:%s", kind, id); cJSON_ArrayForEach(e, h) if (cJSON_IsString(e) && !strcmp(e->valuestring, k)) return 1; return 0; }
void xt_cat_hide(int kind, const char *id, int on) {
  cJSON *h = xnode("hidden"); if (!h) return; char k[40]; snprintf(k, sizeof k, "%d:%s", kind, id); int i = 0, at = -1; const cJSON *e; cJSON_ArrayForEach(e, h) { if (cJSON_IsString(e) && !strcmp(e->valuestring, k)) at = i; i++; }
  if (on && at < 0) cJSON_AddItemToArray(h, cJSON_CreateString(k)); else if (!on && at >= 0) cJSON_DeleteItemFromArray(h, at); else return;
  pthread_mutex_lock(&mu); save_locked(); pthread_mutex_unlock(&mu); gen++; }
int xt_hidden_count(void) { const cJSON *h = xnode("hidden"); return h ? cJSON_GetArraySize(h) : 0; }
void xt_hidden_clear(void) { cJSON *h = xnode("hidden"); if (!h) return; while (cJSON_GetArraySize(h)) cJSON_DeleteItemFromArray(h, 0); pthread_mutex_lock(&mu); save_locked(); pthread_mutex_unlock(&mu); gen++; }
int xt_pin_set(void) { return extra && cJSON_IsString(cJSON_GetObjectItem(extra, "pin")); }
int xt_pin_ok(const char *pin) { if (!xt_pin_set()) return 0; char h[32]; snprintf(h, sizeof h, "%08x", fnv(pin) ^ 0x5bd1e995u); int ok = !strcmp(h, cJSON_GetObjectItem(extra, "pin")->valuestring); if (ok) { unlocked = 1; gen++; } return ok; }
void xt_pin_clear(void) { if (!extra) return; cJSON_DeleteItemFromObject(extra, "pin"); pthread_mutex_lock(&mu); save_locked(); pthread_mutex_unlock(&mu); unlocked = 0; gen++; }
void xt_lock_again(void) { unlocked = 0; gen++; }
static const XtCat *cat_by_id(int kind, const char *id) { for (int i = 0; i < ncats[kind]; i++) if (!strcmp(cats[kind][i].id, id)) return &cats[kind][i]; return NULL; }
int xt_cat_adult(int kind, const char *id) { const XtCat *c = cat_by_id(kind, id); return c && c->adult; }
int xt_cat_locked(int kind, const char *id) { return xt_cat_adult(kind, id) && !unlocked; } /* (no code set: they stay shut; Settings › Live TV sets one) */
static int cat_shown(int kind, const char *id) { return !xt_cat_hidden(kind, id); }
static int cat_open(int kind, const char *id) { return cat_shown(kind, id) && !xt_cat_locked(kind, id); }
int xt_ncat(int kind) { int n = 0; for (int i = 0; i < ncats[kind]; i++) if (cat_shown(kind, cats[kind][i].id)) n++; return n; }
const XtCat *xt_cat(int kind, int i) { for (int q = 0; q < ncats[kind]; q++) if (cat_shown(kind, cats[kind][q].id) && i-- == 0) return &cats[kind][q]; return NULL; }
int xt_count(int kind) { int n = 0; for (int i = 0; i < ncats[kind]; i++) if (cat_open(kind, cats[kind][i].id)) n += cats[kind][i].n; return n; }
int xt_nch(void) { return nchs; }
int xt_ncat_all(int kind) { return kind >= 0 && kind < 3 ? ncats[kind] : 0; }
const XtCat *xt_cat_all(int kind, int i) { return kind >= 0 && kind < 3 && i >= 0 && i < ncats[kind] ? &cats[kind][i] : NULL; }
const XtCh *xt_ch(int i) { return i >= 0 && i < nchs ? &chs[i] : NULL; }
int xt_ch_by_sid(int sid) { for (int i = 0; i < nchs; i++) if (chs[i].sid == sid) return i; return -1; }
int xt_ch_by_num(int num) { for (int i = 0; i < nchs; i++) if (chs[i].num == num && cat_open(XT_LIVE, chs[i].cat)) return i; return -1; }
static int sid_list(const char *what, int *out, int max) { const cJSON *l = xnode(what), *e; int n = 0; cJSON_ArrayForEach(e, l) { if (n >= max) break; int i = xt_ch_by_sid((int)e->valuedouble); if (i >= 0 && cat_open(XT_LIVE, chs[i].cat)) out[n++] = i; } return n; }
int xt_ch_in_cat(const char *cat, int *out, int max) {
  if (!strcmp(cat, "__fav")) return sid_list("fav", out, max); if (!strcmp(cat, "__rec")) return sid_list("recent", out, max);
  int n = 0; for (int i = 0; i < nchs && n < max; i++) if ((!*cat || !strcmp(chs[i].cat, cat)) && cat_open(XT_LIVE, chs[i].cat)) out[n++] = i; return n; }
void xt_ch_item(const XtCh *c, Item *it) { memset(it, 0, sizeof *it); snprintf(it->id, sizeof it->id, "xtl:%d", c->sid); snprintf(it->type, sizeof it->type, "tv"); snprintf(it->name, sizeof it->name, "%s", c->name); snprintf(it->logo, sizeof it->logo, "%s", c->icon); snprintf(it->poster, sizeof it->poster, "%s", c->icon); it->shape = 2; }
void xt_ch_livech(const XtCh *c, LiveCh *lc) { memset(lc, 0, sizeof *lc); snprintf(lc->id, sizeof lc->id, "xtl:%d", c->sid); snprintf(lc->type, sizeof lc->type, "tv"); snprintf(lc->name, sizeof lc->name, "%s", c->name); snprintf(lc->logo, sizeof lc->logo, "%s", c->icon); snprintf(lc->poster, sizeof lc->poster, "%s", c->icon); }
int xt_sid_of(const char *id) { return id && !strncmp(id, "xtl:", 4) ? atoi(id + 4) : 0; }
int xt_fav(int sid) { const cJSON *l = xnode("fav"), *e; cJSON_ArrayForEach(e, l) if ((int)e->valuedouble == sid) return 1; return 0; }
static void sid_put(const char *what, int sid, int on, int front, int max) {
  cJSON *l = xnode(what); if (!l) return; int i = 0; const cJSON *e; cJSON_ArrayForEach(e, l) { if ((int)e->valuedouble == sid) { cJSON_DeleteItemFromArray(l, i); break; } i++; }
  if (on) { if (front) cJSON_InsertItemInArray(l, 0, cJSON_CreateNumber(sid)); else cJSON_AddItemToArray(l, cJSON_CreateNumber(sid)); } while (cJSON_GetArraySize(l) > max) cJSON_DeleteItemFromArray(l, cJSON_GetArraySize(l) - 1);
  pthread_mutex_lock(&mu); save_locked(); pthread_mutex_unlock(&mu); gen++; }
void xt_fav_set(int sid, int on) { sid_put("fav", sid, on, 0, 200); }
void xt_recent_add(int sid) { sid_put("recent", sid, 1, 1, 30); }
int xt_nfav(void) { int t[200]; return sid_list("fav", t, 200); }
int xt_nrecent(void) { int t[30]; return sid_list("recent", t, 30); }

/* ---- the guide ---- */
#define NEPG 96
typedef struct { int sid; XtEpg e; } EpgSlot;
static EpgSlot epg[NEPG]; static int epgNext, epgInFlight;
static void on_epg(int st, const unsigned char *b, size_t len, void *ud) {
  (void)len; int sid = (int)(intptr_t)ud; epgInFlight--; EpgSlot *s = NULL; for (int i = 0; i < NEPG; i++) if (epg[i].sid == sid) s = &epg[i]; if (!s) return;
  cJSON *j = st == 200 ? net_json(b) : NULL; const cJSON *l = js_arr(j, "epg_listings"), *e; s->e.n = 0; char t[64];
  cJSON_ArrayForEach(e, l) { if (s->e.n >= 16) break; XtProg *p = &s->e.p[s->e.n]; char raw[1200];
    p->st = (time_t)jnum(e, "start_timestamp"); p->en = (time_t)jnum(e, "stop_timestamp"); if (p->en <= p->st) continue;
    snprintf(raw, sizeof raw, "%s", jstr(e, "title", t, sizeof t)); b64dec(raw, p->title, sizeof p->title);
    snprintf(raw, sizeof raw, "%s", jstr(e, "description", t, sizeof t)); b64dec(raw, p->desc, sizeof p->desc); s->e.n++; }
  s->e.state = s->e.n ? 1 : -1; s->e.at = now_s(); if (j) net_json_free(j); gen++; }
const XtEpg *xt_epg(int sid) {
  if (active < 0 || sid <= 0) return NULL; EpgSlot *s = NULL; for (int i = 0; i < NEPG; i++) if (epg[i].sid == sid) s = &epg[i];
  if (s && (s->e.state == 0 || now_s() - s->e.at < 600)) return &s->e; /* (asked, or known for 10 minutes) */
  if (epgInFlight >= 4) return s ? &s->e : NULL;
  if (!s) { s = &epg[epgNext]; epgNext = (epgNext + 1) % NEPG; memset(s, 0, sizeof *s); s->sid = sid; }
  char more[48], url[1200]; snprintf(more, sizeof more, "&stream_id=%d&limit=16", sid);
  if (!api_url(&acc[active], "get_short_epg", more, url, sizeof url)) return &s->e;
  s->e.state = 0; s->e.at = now_s(); if (net_get_timeout(url, 20000, on_epg, (void *)(intptr_t)sid)) epgInFlight++; else s->e.state = -1;
  return &s->e; }
const XtProg *xt_now(int sid, float *pr) { const XtEpg *e = xt_epg(sid); time_t t = time(NULL); if (pr) *pr = 0; if (!e || e->state != 1) return NULL;
  for (int i = 0; i < e->n; i++) if (e->p[i].st <= t && t < e->p[i].en) { if (pr) *pr = (float)(t - e->p[i].st) / (float)(e->p[i].en - e->p[i].st); return &e->p[i]; } return NULL; }
const XtProg *xt_next(int sid) { const XtEpg *e = xt_epg(sid); time_t t = time(NULL); if (!e || e->state != 1) return NULL; for (int i = 0; i < e->n; i++) if (e->p[i].st > t) return &e->p[i]; return NULL; }

/* ---- the addon ---- */
static char addonBase[40];
static const char *base_now(void) { snprintf(addonBase, sizeof addonBase, "xtream://%s", cur_key()); return addonBase; }
int xt_addon_is(const char *url) { return url && !strncmp(url, "xtream://", 9); }
const struct cJSON *xt_addon_entry(void) {
  static cJSON *e; static unsigned eg = ~0u; if (!xt_has()) return NULL; if (e && eg == addonGen) return e; cJSON_Delete(e); eg = addonGen;
  e = cJSON_CreateObject(); char tu[80]; snprintf(tu, sizeof tu, "%s/manifest.json", base_now()); cJSON_AddStringToObject(e, "transportUrl", tu);
  cJSON *m = cJSON_AddObjectToObject(e, "manifest"); cJSON_AddStringToObject(m, "id", XT_ADDON_ID); cJSON_AddStringToObject(m, "version", "1.0.0"); cJSON_AddStringToObject(m, "name", T("Live TV"));
  cJSON *ty = cJSON_AddArrayToObject(m, "types"), *px = cJSON_AddArrayToObject(m, "idPrefixes"); static const char *const TY[3] = { "movie", "series", "tv" }, *const PX[3] = { "xtv:", "xts:", "xtl:" };
  for (int i = 0; i < 3; i++) { cJSON_AddItemToArray(ty, cJSON_CreateString(TY[i])); cJSON_AddItemToArray(px, cJSON_CreateString(PX[i])); }
  cJSON *rs = cJSON_AddArrayToObject(m, "resources"); cJSON_AddItemToArray(rs, cJSON_CreateString("catalog"));
  static const char *const RN[2] = { "meta", "stream" }; for (int r = 0; r < 2; r++) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "name", RN[r]); cJSON_AddItemToObject(o, "types", cJSON_Duplicate(ty, 1)); cJSON_AddItemToObject(o, "idPrefixes", cJSON_Duplicate(px, 1)); cJSON_AddItemToArray(rs, o); }
  cJSON *cs = cJSON_AddArrayToObject(m, "catalogs"); static const char *const CN[3] = { "Live TV films", "Live TV series", "Live TV channels" };
  for (int i = 0; i < 3; i++) { cJSON *c = cJSON_CreateObject(); cJSON_AddStringToObject(c, "type", TY[i]); char id[16]; snprintf(id, sizeof id, "xtq_%d", i == 0 ? XT_VOD : i == 1 ? XT_SER : XT_LIVE); cJSON_AddStringToObject(c, "id", id); cJSON_AddStringToObject(c, "name", T(CN[i]));
    cJSON *ex = cJSON_AddArrayToObject(c, "extra"), *s = cJSON_CreateObject(); cJSON_AddStringToObject(s, "name", "search"); cJSON_AddTrueToObject(s, "isRequired"); cJSON_AddItemToArray(ex, s); cJSON_AddItemToArray(cs, c); }
  return e; }
int xt_board_defs(CatalogDef *out, int max, int kind) {
  int n = 0; const char *ty = kind == XT_SER ? "series" : "movie"; if (!xt_has()) return 0;
  #define DEF(T_, ID_) do { CatalogDef *d = &out[n++]; memset(d, 0, sizeof *d); snprintf(d->title, sizeof d->title, "%s", T_); snprintf(d->type, sizeof d->type, "%s", ty); snprintf(d->path, sizeof d->path, "%s/catalog/%s/%s", base_now(), ty, ID_); d->skip = 1; snprintf(d->key, sizeof d->key, "xt%s", ID_); snprintf(d->url, sizeof d->url, "%s.json", d->path); } while (0)
  if (n < max) { char id[24]; snprintf(id, sizeof id, "xtc_%d_all", kind); DEF(T(kind == XT_SER ? "Recently added series" : "Recently added films"), id); }
  for (int i = 0; i < ncats[kind] && n < max; i++) { const XtCat *c = &cats[kind][i]; if (!c->n || !cat_open(kind, c->id)) continue; char id[40]; snprintf(id, sizeof id, "xtc_%d_%s", kind, c->id); DEF(c->name, id); }
  #undef DEF
  fprintf(stderr, "[xtream] the %s page: %d rows\n", kind == XT_SER ? "series" : "films", n); return n; }

static void urldec(const char *in, char *out, size_t cap) { size_t o = 0; for (const char *p = in; *p && o + 1 < cap; p++) { if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) { char h[3] = { p[1], p[2], 0 }; out[o++] = (char)strtol(h, NULL, 16); p += 2; } else out[o++] = *p == '+' ? ' ' : *p; } out[o] = 0; }
static void lower(const char *in, char *out, size_t cap) { size_t i = 0; for (; in[i] && i + 1 < cap; i++) out[i] = (char)tolower((unsigned char)in[i]); out[i] = 0; }
static cJSON *meta_of_vod(const XtVod *x, int series) {
  cJSON *m = cJSON_CreateObject(); char id[32]; snprintf(id, sizeof id, "%s%d", series ? "xts:" : "xtv:", x->id); cJSON_AddStringToObject(m, "id", id); cJSON_AddStringToObject(m, "type", series ? "series" : "movie");
  cJSON_AddStringToObject(m, "name", x->name); if (x->icon[0]) cJSON_AddStringToObject(m, "poster", x->icon); cJSON_AddStringToObject(m, "posterShape", "poster");
  if (x->year[0]) cJSON_AddStringToObject(m, "releaseInfo", x->year); if (x->rating[0] && atof(x->rating) > 0) cJSON_AddStringToObject(m, "imdbRating", x->rating); return m; }
static cJSON *meta_of_ch(const XtCh *c) { cJSON *m = cJSON_CreateObject(); char id[32]; snprintf(id, sizeof id, "xtl:%d", c->sid); cJSON_AddStringToObject(m, "id", id); cJSON_AddStringToObject(m, "type", "tv"); cJSON_AddStringToObject(m, "name", c->name); if (c->icon[0]) { cJSON_AddStringToObject(m, "poster", c->icon); cJSON_AddStringToObject(m, "logo", c->icon); } cJSON_AddStringToObject(m, "posterShape", "square"); return m; }
static int by_added(const void *a, const void *b) { long x = (*(const XtVod *const *)a)->added, y = (*(const XtVod *const *)b)->added; return x < y ? 1 : x > y ? -1 : 0; }
static void answer_catalog(Job *j, const char *type, const char *cid, const char *extraStr) {
  char search[200] = "", q[200] = ""; int skip = 0;
  if (extraStr && *extraStr) { char ex[400]; snprintf(ex, sizeof ex, "%s", extraStr); for (char *t = strtok(ex, "&"); t; t = strtok(NULL, "&")) { char *eq = strchr(t, '='); if (!eq) continue; *eq = 0; if (!strcmp(t, "search")) urldec(eq + 1, search, sizeof search); else if (!strcmp(t, "skip")) skip = atoi(eq + 1); } }
  lower(search, q, sizeof q);
  cJSON *o = cJSON_CreateObject(), *metas = cJSON_AddArrayToObject(o, "metas"); cJSON_AddNumberToObject(o, "cacheMaxAge", 1800);
  int kind = -1; char cat[32] = "";
  if (!strncmp(cid, "xtq_", 4)) kind = atoi(cid + 4); else if (!strncmp(cid, "xtc_", 4)) { kind = atoi(cid + 4); const char *u = strchr(cid + 4, '_'); if (u) snprintf(cat, sizeof cat, "%s", u + 1); }
  if (kind < 0 || kind > 2) { job_answer(j, 404, o); return; }
  if (!strcmp(cat, "all")) cat[0] = 0;
  int got = 0, seen = 0;
  if (kind == XT_LIVE) { for (int i = 0; i < nchs && got < 100; i++) { const XtCh *c = &chs[i]; if (!cat_open(XT_LIVE, c->cat) || (*cat && strcmp(c->cat, cat))) continue; if (*q) { char l[128]; lower(c->name, l, sizeof l); if (!strstr(l, q)) continue; } if (seen++ < skip) continue; cJSON_AddItemToArray(metas, meta_of_ch(c)); got++; } }
  else { int v = kind == XT_SER; XtVod **ord = malloc(sizeof *ord * (size_t)(nvods[v] ? nvods[v] : 1)); int n = 0; if (!ord) { job_answer(j, 500, o); return; }
    for (int i = 0; i < nvods[v]; i++) { const XtVod *x = &vods[v][i]; if (!cat_open(kind, x->cat) || (*cat && strcmp(x->cat, cat))) continue; if (*q) { char l[160]; lower(x->name, l, sizeof l); if (!strstr(l, q)) continue; } ord[n++] = (XtVod *)x; }
    if (!*cat && !*q) qsort(ord, (size_t)n, sizeof *ord, by_added); /* (all of them: the newest first) */
    for (int i = skip; i < n && got < 100; i++, got++) cJSON_AddItemToArray(metas, meta_of_vod(ord[i], v)); free(ord); }
  fprintf(stderr, "[xtream] a %s list answered: %d titles\n", kind == XT_LIVE ? "channel" : kind == XT_SER ? "series" : "film", got); (void)type; job_answer(j, 200, o); }

/* a title's page: the server's facts, the story in Arabic from TMDB when the server names TMDB's id */
typedef struct { Job *j; cJSON *meta; int series; } MetaCtx;
static void on_tmdb_story(int st, const unsigned char *b, size_t len, void *ud) {
  (void)len; MetaCtx *c = ud; cJSON *t = st == 200 ? net_json(b) : NULL; const char *ov = js_str(t, "overview", ""), *nm = js_str(t, c->series ? "name" : "title", "");
  if (*ov) { cJSON_DeleteItemFromObject(c->meta, "description"); cJSON_AddStringToObject(c->meta, "description", ov); }
  (void)nm; if (t) net_json_free(t); cJSON *o = cJSON_CreateObject(); cJSON_AddItemToObject(o, "meta", c->meta); cJSON_AddNumberToObject(o, "cacheMaxAge", 3600); job_answer(c->j, 200, o); free(c); }
static void meta_done(Job *j, cJSON *meta, const char *tmdb, int series) {
  if (tmdb && atoi(tmdb) > 0 && tmdb_has_key() && strcmp(i18n_lang(), "en")) { MetaCtx *c = malloc(sizeof *c); char p[96]; snprintf(p, sizeof p, "/%s/%d?language=%s", series ? "tv" : "movie", atoi(tmdb), i18n_lang());
    if (c) { c->j = j; c->meta = meta; c->series = series; if (tmdb_request(p, on_tmdb_story, c)) return; free(c); } }
  cJSON *o = cJSON_CreateObject(); cJSON_AddItemToObject(o, "meta", meta); cJSON_AddNumberToObject(o, "cacheMaxAge", 3600); job_answer(j, 200, o); }
static void add_list(cJSON *m, const char *key, const char *csv) { if (!csv || !*csv) return; cJSON *a = cJSON_AddArrayToObject(m, key); char t[600]; snprintf(t, sizeof t, "%s", csv); for (char *p = strtok(t, ","); p; p = strtok(NULL, ",")) { while (*p == ' ') p++; size_t n = strlen(p); while (n && p[n - 1] == ' ') p[--n] = 0; if (*p) cJSON_AddItemToArray(a, cJSON_CreateString(p)); } }
static const XtVod *vod_find(int v, int id) { for (int i = 0; i < nvods[v]; i++) if (vods[v][i].id == id) return &vods[v][i]; return NULL; }
typedef struct { Job *j; int id, series; char want[64]; int stream; } InfoCtx;
#define NSI 6
static struct { int sid; cJSON *j; } seriesInfo[NSI]; static int siNext;
static cJSON *si_get(int sid) { for (int i = 0; i < NSI; i++) if (seriesInfo[i].sid == sid && seriesInfo[i].j) return seriesInfo[i].j; return NULL; }
static void si_put(int sid, cJSON *j) { for (int i = 0; i < NSI; i++) if (seriesInfo[i].sid == sid) { cJSON_Delete(seriesInfo[i].j); seriesInfo[i].j = j; return; } cJSON_Delete(seriesInfo[siNext].j); seriesInfo[siNext].sid = sid; seriesInfo[siNext].j = j; siNext = (siNext + 1) % NSI; }
static void series_streams(Job *j, int sid, int season, int ep);
static void meta_series(Job *j, int sid, const cJSON *r) {
  char b[64]; const cJSON *in = js_obj(r, "info"); const XtVod *x = vod_find(1, sid);
  cJSON *m = cJSON_CreateObject(); char id[32]; snprintf(id, sizeof id, "xts:%d", sid); cJSON_AddStringToObject(m, "id", id); cJSON_AddStringToObject(m, "type", "series");
  const char *nm = jstr(in, "name", b, sizeof b); cJSON_AddStringToObject(m, "name", *nm ? nm : x ? x->name : "");
  { const char *c = jstr(in, "cover", b, sizeof b); if (!*c && x) c = x->icon; if (*c) cJSON_AddStringToObject(m, "poster", c); }
  { const cJSON *bp = cJSON_GetObjectItem(in, "backdrop_path"); const char *bg = cJSON_IsArray(bp) && cJSON_GetArraySize(bp) && cJSON_IsString(cJSON_GetArrayItem(bp, 0)) ? cJSON_GetArrayItem(bp, 0)->valuestring : cJSON_IsString(bp) ? bp->valuestring : ""; if (bg && *bg) cJSON_AddStringToObject(m, "background", bg); }
  { const char *p = jstr(in, "plot", b, sizeof b); if (*p) cJSON_AddStringToObject(m, "description", p); }
  { const char *d = jstr(in, "releaseDate", b, sizeof b); if (strlen(d) >= 4) { char y[8]; snprintf(y, sizeof y, "%.4s", d); cJSON_AddStringToObject(m, "releaseInfo", y); } }
  { const char *rt = jstr(in, "rating", b, sizeof b); if (*rt && atof(rt) > 0) cJSON_AddStringToObject(m, "imdbRating", rt); }
  add_list(m, "genres", jstr(in, "genre", b, sizeof b)); add_list(m, "cast", jstr(in, "cast", b, sizeof b)); add_list(m, "director", jstr(in, "director", b, sizeof b));
  cJSON *vids = cJSON_AddArrayToObject(m, "videos"); const cJSON *eps = js_obj(r, "episodes"), *season;
  cJSON_ArrayForEach(season, eps) { const cJSON *e; cJSON_ArrayForEach(e, season) { int s = (int)jnum(e, "season"); if (s <= 0) s = atoi(season->string ? season->string : "1"); int en = (int)jnum(e, "episode_num"); char vid[64]; snprintf(vid, sizeof vid, "xts:%d:%d:%d", sid, s, en);
      cJSON *v = cJSON_CreateObject(); cJSON_AddStringToObject(v, "id", vid); cJSON_AddNumberToObject(v, "season", s); cJSON_AddNumberToObject(v, "episode", en); cJSON_AddStringToObject(v, "title", jstr(e, "title", b, sizeof b));
      const cJSON *ei = js_obj(e, "info"); const char *th = jstr(ei, "movie_image", b, sizeof b); if (*th) cJSON_AddStringToObject(v, "thumbnail", th); const char *pl = jstr(ei, "plot", b, sizeof b); if (*pl) cJSON_AddStringToObject(v, "overview", pl);
      const char *rd = jstr(ei, "releasedate", b, sizeof b); if (*rd) cJSON_AddStringToObject(v, "released", rd); cJSON_AddItemToArray(vids, v); } }
  char tm[32]; snprintf(tm, sizeof tm, "%s", jstr(in, "tmdb", b, sizeof b)); if (!*tm) snprintf(tm, sizeof tm, "%s", jstr(in, "tmdb_id", b, sizeof b));
  meta_done(j, m, tm, 1); }
static void meta_movie(Job *j, int vid, const cJSON *r) {
  char b[64]; const cJSON *in = js_obj(r, "info"), *md = js_obj(r, "movie_data"); const XtVod *x = vod_find(0, vid);
  cJSON *m = cJSON_CreateObject(); char id[32]; snprintf(id, sizeof id, "xtv:%d", vid); cJSON_AddStringToObject(m, "id", id); cJSON_AddStringToObject(m, "type", "movie");
  const char *nm = jstr(md, "name", b, sizeof b); if (!*nm) nm = jstr(in, "name", b, sizeof b); cJSON_AddStringToObject(m, "name", *nm ? nm : x ? x->name : "");
  { const char *c = jstr(in, "cover_big", b, sizeof b); if (!*c) c = jstr(in, "movie_image", b, sizeof b); if (!*c && x) c = x->icon; if (*c) cJSON_AddStringToObject(m, "poster", c); }
  { const cJSON *bp = cJSON_GetObjectItem(in, "backdrop_path"); const char *bg = cJSON_IsArray(bp) && cJSON_GetArraySize(bp) && cJSON_IsString(cJSON_GetArrayItem(bp, 0)) ? cJSON_GetArrayItem(bp, 0)->valuestring : cJSON_IsString(bp) ? bp->valuestring : ""; if (bg && *bg) cJSON_AddStringToObject(m, "background", bg); }
  { const char *p = jstr(in, "plot", b, sizeof b); if (!*p) p = jstr(in, "description", b, sizeof b); if (*p) cJSON_AddStringToObject(m, "description", p); }
  { const char *d = jstr(in, "releasedate", b, sizeof b); if (strlen(d) >= 4) { char y[8]; snprintf(y, sizeof y, "%.4s", d); cJSON_AddStringToObject(m, "releaseInfo", y); } else if (x && x->year[0]) cJSON_AddStringToObject(m, "releaseInfo", x->year); }
  { long s = jnum(in, "duration_secs"); if (s > 0) { char rt[24]; snprintf(rt, sizeof rt, "%ld min", (s + 59) / 60); cJSON_AddStringToObject(m, "runtime", rt); } }
  { const char *rt = jstr(in, "rating", b, sizeof b); if (*rt && atof(rt) > 0) cJSON_AddStringToObject(m, "imdbRating", rt); }
  add_list(m, "genres", jstr(in, "genre", b, sizeof b)); add_list(m, "cast", jstr(in, "cast", b, sizeof b)); add_list(m, "director", jstr(in, "director", b, sizeof b));
  char tm[32]; snprintf(tm, sizeof tm, "%s", jstr(in, "tmdb_id", b, sizeof b)); meta_done(j, m, tm, 0); }
static void on_info(int st, const unsigned char *b, size_t len, void *ud) {
  (void)len; InfoCtx *c = ud; cJSON *r = st == 200 ? net_json(b) : NULL;
  if (!r || !cJSON_IsObject(r)) { if (r) net_json_free(r); job_answer(c->j, 404, NULL); free(c); return; }
  if (c->series) { cJSON *keep = cJSON_Duplicate(r, 1); si_put(c->id, keep);
    if (c->stream) { int s = 0, e = 0; sscanf(c->want, "%d:%d", &s, &e); series_streams(c->j, c->id, s, e); } else meta_series(c->j, c->id, r); }
  else meta_movie(c->j, c->id, r);
  net_json_free(r); free(c); }
static void ask_info(Job *j, int id, int series, const char *want, int stream) {
  if (active < 0) { job_answer(j, 404, NULL); return; } char more[48], url[1200]; snprintf(more, sizeof more, series ? "&series_id=%d" : "&vod_id=%d", id);
  if (!api_url(&acc[active], series ? "get_series_info" : "get_vod_info", more, url, sizeof url)) { job_answer(j, 404, NULL); return; }
  InfoCtx *c = calloc(1, sizeof *c); if (!c) { job_answer(j, 500, NULL); return; } c->j = j; c->id = id; c->series = series; c->stream = stream; snprintf(c->want, sizeof c->want, "%s", want ? want : "");
  if (!net_get_timeout(url, 30000, on_info, c)) { free(c); job_answer(j, 502, NULL); } }
static cJSON *stream_obj(const char *url, const char *title) { cJSON *s = cJSON_CreateObject(); cJSON_AddStringToObject(s, "url", url); cJSON_AddStringToObject(s, "name", "OUSWISFLIX"); cJSON_AddStringToObject(s, "title", title); cJSON *bh = cJSON_AddObjectToObject(s, "behaviorHints"); cJSON_AddTrueToObject(bh, "notWebReady"); cJSON_AddStringToObject(bh, "bingeGroup", "ouswisflix-xtream"); return s; }
static void series_streams(Job *j, int sid, int season, int ep) {
  const cJSON *r = si_get(sid); if (!r) { char w[32]; snprintf(w, sizeof w, "%d:%d", season, ep); ask_info(j, sid, 1, w, 1); return; }
  cJSON *o = cJSON_CreateObject(), *a = cJSON_AddArrayToObject(o, "streams"); const cJSON *eps = js_obj(r, "episodes"), *sn; char b[64];
  cJSON_ArrayForEach(sn, eps) { const cJSON *e; cJSON_ArrayForEach(e, sn) { int s = (int)jnum(e, "season"); if (s <= 0) s = atoi(sn->string ? sn->string : "0"); if (s != season || (int)jnum(e, "episode_num") != ep) continue;
      int eid = (int)jnum(e, "id"); char url[1400]; media_url("series", eid, jstr(e, "container_extension", b, sizeof b), url, sizeof url); cJSON_AddItemToArray(a, stream_obj(url, T("Live TV"))); goto done; } }
  done: job_answer(j, 200, o); }
static void answer_stream(Job *j, const char *id) {
  cJSON *o = cJSON_CreateObject(), *a = cJSON_AddArrayToObject(o, "streams"); char url[1400];
  if (!strncmp(id, "xtl:", 4)) { int sid = atoi(id + 4); media_url("live", sid, "ts", url, sizeof url); cJSON_AddItemToArray(a, stream_obj(url, T("Live TV"))); media_url("live", sid, "m3u8", url, sizeof url); cJSON_AddItemToArray(a, stream_obj(url, "HLS")); job_answer(j, 200, o); return; }
  if (!strncmp(id, "xtv:", 4)) { int vid = atoi(id + 4); const XtVod *x = vod_find(0, vid); media_url("movie", vid, x && x->ext[0] ? x->ext : "mp4", url, sizeof url); cJSON_AddItemToArray(a, stream_obj(url, T("Live TV"))); job_answer(j, 200, o); return; }
  if (!strncmp(id, "xts:", 4)) { int sid = 0, s = 0, e = 0; if (sscanf(id + 4, "%d:%d:%d", &sid, &s, &e) == 3) { cJSON_Delete(o); series_streams(j, sid, s, e); return; } }
  job_answer(j, 200, o); }
unsigned xt_addon_get(const char *url, NetCb cb, void *ud) {
  Job *j = job_new(cb, ud); if (!j) return 0;
  const char *p = url + 9; p = strchr(p, '/'); if (!p) { job_answer(j, 404, NULL); return j->id; } p++;
  char path[1200]; snprintf(path, sizeof path, "%s", p); char *qm = strchr(path, '?'); if (qm) *qm = 0;
  size_t L = strlen(path); if (L > 5 && !strcmp(path + L - 5, ".json")) path[L - 5] = 0;
  char *parts[5] = { 0 }; int np = 0; for (char *t = strtok(path, "/"); t && np < 5; t = strtok(NULL, "/")) parts[np++] = t;
  char a1[400] = "", a2[400] = "", a3[600] = ""; if (np > 1) urldec(parts[1], a1, sizeof a1); if (np > 2) urldec(parts[2], a2, sizeof a2); if (np > 3) snprintf(a3, sizeof a3, "%s", parts[3]);
  if (np == 1 && !strcmp(parts[0], "manifest")) { const cJSON *e = xt_addon_entry(); job_answer(j, e ? 200 : 404, e ? cJSON_Duplicate(cJSON_GetObjectItem(e, "manifest"), 1) : NULL); return j->id; }
  if (np >= 3 && !strcmp(parts[0], "catalog")) { answer_catalog(j, a1, a2, a3); return j->id; }
  if (np >= 3 && !strcmp(parts[0], "meta")) { if (!strncmp(a2, "xtv:", 4)) ask_info(j, atoi(a2 + 4), 0, NULL, 0); else if (!strncmp(a2, "xts:", 4)) { int sid = atoi(a2 + 4); const cJSON *r = si_get(sid); if (r) meta_series(j, sid, r); else ask_info(j, sid, 1, NULL, 0); }
    else if (!strncmp(a2, "xtl:", 4)) { int i = xt_ch_by_sid(atoi(a2 + 4)); cJSON *o = cJSON_CreateObject(); if (i >= 0) cJSON_AddItemToObject(o, "meta", meta_of_ch(&chs[i])); job_answer(j, i >= 0 ? 200 : 404, o); } else job_answer(j, 404, NULL); return j->id; }
  if (np >= 3 && !strcmp(parts[0], "stream")) { fprintf(stderr, "[xtream] streams asked for %s\n", a2); answer_stream(j, a2); return j->id; }
  if (np >= 1 && !strcmp(parts[0], "subtitles")) { cJSON *o = cJSON_CreateObject(); cJSON_AddArrayToObject(o, "subtitles"); job_answer(j, 200, o); return j->id; }
  job_answer(j, 404, NULL); return j->id; }
