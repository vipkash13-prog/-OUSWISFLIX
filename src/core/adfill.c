/* OUSWISFLIX: the account's incomplete addon copies completed from each addon's own manifest (see adfill.h). Read four
   at a time off the drawing thread; each outcome handed back on the drawing thread (net_file of nothing) and put in the
   addon list kept on this TV. The logs name the addon and its kind of host, never its address. */
#include "core/adfill.h"
#include "core/net.h"
#include "core/store.h"
#include "core/stremio.h"
#include "core/xtream.h"
#include "core/json.h"
#include "platform/plat.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include <pthread.h>

#define STALL_S 15            /* no byte for this long: the site isn't answering */
#define TOTAL_S 25            /* and never longer than this in all */
#define BODY_MAX (6L << 20)
/* what the account's copy may lack, taken from the manifest read (never its id: the addon's on/off key stays) */
static const char *FIELDS[] = { "name", "catalogs", "resources", "types", "idPrefixes" };
#define NF (sizeof FIELDS / sizeof *FIELDS)

typedef struct { char *url; int st; } Ent; /* st: 0 not yet, 1 being read, 2 read, -1 couldn't be read */
static Ent *E; static int nE, capE;
typedef struct { char *url, host[40]; int code; double secs; cJSON *man; } Res;
typedef struct { unsigned char *buf; long len, cap; int big; double t0; } Ctx;

static double mono_s(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec / 1e9; }
static Ent *ent_of(const char *url, int make) {
  for (int i = 0; i < nE; i++) if (!strcmp(E[i].url, url)) return &E[i];
  if (!make) return NULL;
  if (nE >= capE) { int nc = capE ? capE * 2 : 64; Ent *p = realloc(E, (size_t)nc * sizeof *p); if (!p) return NULL; E = p; capE = nc; }
  Ent *e = &E[nE]; e->url = strdup(url); if (!e->url) return NULL; e->st = 0; nE++; return e; }
static void host_of(const char *u, char *out, size_t cap) {
  const char *h = strstr(u, "://"); h = h ? h + 3 : u; { const char *at = strchr(h, '@'), *sl = h + strcspn(h, "/?#"); if (at && at < sl) h = at + 1; } /* (no user or password before it) */
  size_t n = strcspn(h, "/:?#"); if (n >= cap) n = cap - 1; memcpy(out, h, n); out[n] = 0; for (char *c = out; *c; c++) *c = (char)tolower((unsigned char)*c); }

const char *adfill_name(const cJSON *ad, char *buf, size_t cap) {
  const char *nm = js_str(js_obj(ad, "manifest"), "name", ""); while (*nm == ' ') nm++;
  if (*nm) { snprintf(buf, cap, "%s", nm); return buf; }
  host_of(js_str(ad, "transportUrl", ""), buf, cap); if (!*buf) snprintf(buf, cap, "?"); return buf; }

/* the account's copy lacks something the app needs: no manifest, no name, or nothing said of what it serves */
static int lacking(const cJSON *ad) {
  const cJSON *m = js_obj(ad, "manifest"); if (!cJSON_IsObject(m)) return 1; const char *nm = js_str(m, "name", ""); while (*nm == ' ') nm++;
  return !*nm || !cJSON_IsArray(js_arr(m, "catalogs")) || !cJSON_IsArray(js_arr(m, "resources")); }
static int field_missing(const cJSON *m, const char *f) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(m, f); if (!v || cJSON_IsNull(v)) return 1;
  if (!strcmp(f, "name")) { const char *s = cJSON_IsString(v) ? v->valuestring : ""; while (*s == ' ') s++; return !*s; }
  return !cJSON_IsArray(v); }
/* what the entry lacks, taken from a manifest (from: the one read, or the same addon's earlier completed copy); how many fields */
static int fill(cJSON *e, const cJSON *from) {
  if (!cJSON_IsObject(from)) return 0; cJSON *m = cJSON_GetObjectItemCaseSensitive(e, "manifest");
  if (!cJSON_IsObject(m)) { if (m) cJSON_DeleteItemFromObjectCaseSensitive(e, "manifest"); m = cJSON_AddObjectToObject(e, "manifest"); if (!m) return 0; }
  int n = 0;
  for (size_t i = 0; i < NF; i++) { const cJSON *v = cJSON_GetObjectItemCaseSensitive(from, FIELDS[i]); if (!field_missing(m, FIELDS[i]) || field_missing(from, FIELDS[i])) continue;
    cJSON *c = cJSON_Duplicate(v, 1); if (!c) continue; if (cJSON_GetObjectItemCaseSensitive(m, FIELDS[i])) cJSON_ReplaceItemInObjectCaseSensitive(m, FIELDS[i], c); else cJSON_AddItemToObject(m, FIELDS[i], c); n++; }
  return n; }

void adfill_keep(cJSON *got, const cJSON *had) {
  if (!cJSON_IsArray(got) || !cJSON_IsArray(had)) return; cJSON *e;
  cJSON_ArrayForEach(e, got) { if (!lacking(e)) continue; const char *u = js_str(e, "transportUrl", ""); const cJSON *h; if (!*u) continue;
    cJSON_ArrayForEach(h, had) if (!strcmp(js_str(h, "transportUrl", ""), u)) { fill(e, js_obj(h, "manifest")); break; } } }

static int sink(const unsigned char *p, size_t n, void *ud) {
  Ctx *c = ud; if (mono_s() - c->t0 > TOTAL_S) return 0; if (!p) return 1;
  if (c->len + (long)n > BODY_MAX) { c->big = 1; return 0; }
  if (c->len + (long)n + 1 > c->cap) { long nc = (c->len + (long)n + 1) * 2; if (nc > BODY_MAX + 1) nc = BODY_MAX + 1; unsigned char *q = realloc(c->buf, (size_t)nc); if (!q) return 0; c->buf = q; c->cap = nc; }
  memcpy(c->buf + c->len, p, n); c->len += (long)n; return 1; }
static void no_hdr(const char *l, void *ud) { (void)l; (void)ud; } /* (the pipe calls one for every header line) */
static void read_one(Res *r) {
  Ctx c; memset(&c, 0, sizeof c); c.t0 = mono_s();
  r->code = net_pipe_sync(r->url, "Accept: application/json", 0, no_hdr, sink, &c, STALL_S); r->secs = mono_s() - c.t0;
  if (r->code >= 200 && r->code < 300 && c.buf) { c.buf[c.len] = 0; const char *b = (const char *)c.buf; while (*b && isspace((unsigned char)*b)) b++;
    cJSON *j = *b ? cJSON_Parse(b) : NULL; if (cJSON_IsObject(j)) r->man = j; else cJSON_Delete(j); }
  free(c.buf); }

static void on_res(int st, const unsigned char *b, size_t n, void *ud) { (void)st; (void)b; (void)n; Res *r = ud;
  Ent *e = ent_of(r->url, 1); cJSON *a = store_node("addons"); int idx = -1, i = 0; const cJSON *ad = NULL;
  if (cJSON_IsArray(a)) cJSON_ArrayForEach(ad, a) { if (!strcmp(js_str(ad, "transportUrl", ""), r->url) && lacking(ad)) { idx = i; break; } i++; }
  int got = 0; char nm[120] = "";
  if (idx >= 0 && r->man) { cJSON *nl = cJSON_Duplicate(a, 1); cJSON *x = cJSON_GetArrayItem(nl, idx); got = x ? fill(x, r->man) : 0;
    if (got) { adfill_name(x, nm, sizeof nm); store_set_node("addons", nl); store_flush(); extern void board_addons_changed(void); board_addons_changed(); extern void board_refresh_quiet(void); board_refresh_quiet(); } /* (Home or Discover on screen: made again in place, the rows keeping what they have) */ else cJSON_Delete(nl); }
  else if (idx >= 0) adfill_name(ad, nm, sizeof nm);
  if (e) e->st = r->man ? 2 : -1;
  int nc = r->man ? cJSON_GetArraySize(js_arr(r->man, "catalogs")) : 0;
  if (idx < 0) ; /* (gone from the list, or completed meanwhile) */
  else if (got) fprintf(stderr, "[addons] \xc2\xab%s\xc2\xbb (%s): what the account's copy lacked taken from its own manifest (%d fields, %d catalogs, %.1f s)\n", nm, r->host, got, nc, r->secs);
  else if (r->man) fprintf(stderr, "[addons] \xc2\xab%s\xc2\xbb (%s): its own manifest read, but it has nothing the account's copy lacks\n", nm, r->host);
  else fprintf(stderr, "[addons] \xc2\xab%s\xc2\xbb (%s): its own manifest couldn't be read (HTTP %d, %.1f s): shown by its site's name\n", nm, r->host, r->code, r->secs);
  { extern void settings_addons_changed(void); settings_addons_changed(); }
  cJSON_Delete(r->man); free(r->url); free(r); }

typedef struct { Res **r; int n, next, left; pthread_mutex_t mu; } Job;
static void job_drop(Job *j) { pthread_mutex_lock(&j->mu); int last = --j->left == 0; pthread_mutex_unlock(&j->mu); if (last) { pthread_mutex_destroy(&j->mu); free(j->r); free(j); } }
static void *worker(void *p) { plat_thread_background(5); Job *j = p;
  for (;;) { pthread_mutex_lock(&j->mu); int i = j->next < j->n ? j->next++ : -1; pthread_mutex_unlock(&j->mu); if (i < 0) break;
    read_one(j->r[i]); net_file("", on_res, j->r[i]); }
  job_drop(j); return NULL; }

static int is_ours(const char *url) { const cJSON *x = xt_addon_entry(); return x && !strcmp(js_str(x, "transportUrl", ""), url); } /* (Live TV's own: served inside the app) */
void adfill_start(int again) {
  cJSON *a = store_node("addons"); const cJSON *ad; if (!cJSON_IsArray(a)) return;
  int total = cJSON_GetArraySize(a), lack = 0, n = 0; Res **rs = calloc((size_t)(total ? total : 1), sizeof *rs); if (!rs) return;
  cJSON_ArrayForEach(ad, a) { const char *u = js_str(ad, "transportUrl", ""); if (!*u || is_ours(u) || !lacking(ad)) continue; lack++;
    Ent *e = ent_of(u, 1); if (!e || e->st == 1 || (e->st != 0 && !again)) continue; /* (each once a launch; a sync done by hand reads the failed ones again) */
    int dup = 0; for (int k = 0; k < n; k++) if (!strcmp(rs[k]->url, u)) dup = 1; if (dup) continue;
    char nm[120]; adfill_name(ad, nm, sizeof nm);
    if (strncmp(u, "http://", 7) && strncmp(u, "https://", 8)) { e->st = -1; fprintf(stderr, "[addons] \xc2\xab%s\xc2\xbb: its address is no web address: shown by its site's name\n", nm); continue; }
    Res *r = calloc(1, sizeof *r); if (!r) break; r->url = strdup(u); if (!r->url) { free(r); break; } snprintf(r->host, sizeof r->host, "%s", sb_host_class(u)); rs[n++] = r; e->st = 1; }
  if (lack || again) fprintf(stderr, "[addons] %d addons on the account, %d of them incomplete in the account's copy: %d read from their own manifests\n", total, lack, n);
  if (!n) { free(rs); return; }
  /* left: the workers and this call (its own hold, let go last: a worker done at once never frees the job under it) */
  Job *j = calloc(1, sizeof *j); if (!j) { for (int i = 0; i < n; i++) { Ent *e = ent_of(rs[i]->url, 0); if (e) e->st = 0; free(rs[i]->url); free(rs[i]); } free(rs); return; }
  j->r = rs; j->n = n; j->left = 1; pthread_mutex_init(&j->mu, NULL); int nt = n < 4 ? n : 4, started = 0;
  for (int t = 0; t < nt; t++) { pthread_t th; pthread_mutex_lock(&j->mu); j->left++; pthread_mutex_unlock(&j->mu);
    if (pthread_create(&th, NULL, worker, j) == 0) { pthread_detach(th); started++; } else { pthread_mutex_lock(&j->mu); j->left--; pthread_mutex_unlock(&j->mu); } }
  if (!started) { for (int i = 0; i < n; i++) { Ent *e = ent_of(rs[i]->url, 0); if (e) e->st = 0; free(rs[i]->url); free(rs[i]); } j->n = 0; }
  job_drop(j); }
