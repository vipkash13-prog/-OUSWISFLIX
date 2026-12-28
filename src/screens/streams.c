/* The streams sheet: an opaque side sheet from the right edge with soft leading corners and a shadow over the page's
   glass, a sentence-case heading, calm rows and the gliding accent highlight under the focus. */
#include "screens/livehub.h"
#include "screens/player.h"
#include "screens/streams.h"
#include <SDL2/SDL.h>
#include "screens/sheet.h"
#include "core/app.h"
#include "core/best.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "ui/gfx.h"
#include "ui/glass.h"
#include "ui/text.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#include "ui/sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/hit.h"
#include "core/stremio.h"
#include "core/tpin.h"
#include "core/json.h"
#include "core/store.h"

#define MAXG 64         /* OUSWISFLIX: addons the sheet holds (24 before: the 24th addon giving streams on, often the slow debrid ones at the end of the list, were dropped unseen) */
#define MAXITEMS (STORE_MAX + 3) /* OUSWISFLIX: every stream kept on the sheet in "All" (151 before: an addon's 41st on only behind its own tab, the tabs now filters), with the resume and best rows */
#define PER_ADDON 150  /* an addon's own chip lists this many of its streams (40 before: an aggregator's later ones were never seen) */
#define PER_ALL 40     /* "All" takes this many from each addon, as before: one big addon never fills it */
#define STORE_MAX 1000 /* streams kept for the sheet in all, each about 6.6 KB: a pile of big addons stays within a few MB */
#define FAIR_MIN PER_ALL /* OUSWISFLIX: every addon keeps at least this many of its own, the total reached or not: the slow ones (debrid) answer last, after the fast ones filled it */
#define SW 960.0f          /* the sheet */
#define PADX 52.0f
#define LW (SW - 2 * PADX) /* its content */
#define CHIPS_Y 200.0f
#define CLIP_Y 280.0f
#define LIST_PAD 14.0f
#define SCARD_H 136.0f  /* OUSWISFLIX: a stream's card (its badges, its name, its size and addon), the same for all: read from across the room */
#define SCARD_GAP 12.0f
#define QB_W 118.0f    /* the picture's size, big, at the card's start */ /* the list starts this far under its clip: a held row's line runs outside the row, and the first one's top was cut */
#define MAXALT 16      /* OUSWISFLIX: the same file (its name and size) from this many addons on one card */
#define DS_MAX 16          /* a row's words: all of them (the owner: the stream info must show whole), 16 lines at most as a guard against a runaway text */
enum { R_PLAIN, R_RESUME, R_BEST };
typedef struct { char name[96]; Stream *items; BestCard *cards; unsigned char *rows; int n; int resume; } Group; /* (rows: its badges' lines on its card, 0 not measured) */ /* (OUSWISFLIX: each stream's card read once, as it comes) */
static struct {
  int open, zone; /* 0 list, 1 chips */ Tween x, op; /* the panel's slide and fade: an even ease-out (the quick-tween curve put it all in the first two frames) */ Tween out; int closing; SGlass glass;
  Group groups[MAXG]; int ng; unsigned tok; int loading; double t; char key[160];
  char type[16], id[SB_ID], vid[SB_VID], title[256], ep[400];
  int filter, chipIdx; int chips[MAXG + 1]; int nchips; QT chipsX;
  int sort, filt, plat, pop, popIdx, popN, popV[MAXG + 8], moved; char addonName[96]; unsigned rowsGen; /* OUSWISFLIX: the sort (best, quality, size, addon), the filter (all, ready, 4K, 1080p, a platform, Arabic dub, Arabic subtitles) and its platform: kept; the open list (1 sort, 2 platform) */
  const Stream *items[MAXITEMS]; const BestCard *card[MAXITEMS]; int itemGroup[MAXITEMS], kind[MAXITEMS]; int n, idx;
  const Stream *alt[MAXITEMS][MAXALT]; const BestCard *altc[MAXITEMS][MAXALT]; int altg[MAXITEMS][MAXALT], nalt[MAXITEMS]; /* OUSWISFLIX: each card's streams of the same file (the first plays first) */ QT listY; Nudge nudge; FPill pill;
  float itemH[MAXITEMS], itemY[MAXITEMS], headY[MAXITEMS]; int laid; double nwAt[MAXITEMS]; double enterAt; /* the rows rise in one after another from here (opening, a new filter) */
  const Stream *seen[MAXITEMS]; int nseen; char bestSum[192], resumeSum[192]; int bestShown;
  /* the tabs: the focus highlight and the current tab's underline glide from tab to tab (in the row's own x) */
  FPill chipPill; QT ulX, ulW; int ulOn;
  Tween phA, msgA, spA; /* the waiting rows, the "none" words and the spinner fade in and out (never pop) */
  int pend, asked; Tween leftA; char left[96], leftOld[96]; double leftAt; /* the addons still to answer: said beside the spinner once a wait is noticed ("2 add-ons left"), a new count fading in over the last */
  /* the best pick: where the focus came to rest (its hint after 3 s), OK held on it, its details panel */
  double restAt; int restKey; int holding, swelled; double holdAt; int info; Tween infoK; QT infoY; float infoH, infoW, infoFrom[4], infoTo[4]; const Stream *infoS; SGlass pglass;
  /* measured once, not per frame: each row's header line (in layout), the chips' words and widths (chipsLaid), the total */
  int total, chipsLaid; char chLbl[MAXG + 1][120], chCnt[MAXG + 1][12]; float chW[MAXG + 1]; unsigned chLg;
} S;
int streams_open(void) { return S.open; }
static void count_redo(void) { int n = 0; for (int g = 0; g < S.ng; g++) if (!S.groups[g].resume) n += S.groups[g].n; S.total = n; S.chipsLaid = 0; }
static int count(void) { return S.total; }
static void groups_clear(void) { for (int g = 0; g < S.ng; g++) { free(S.groups[g].items); free(S.groups[g].cards); free(S.groups[g].rows); } memset(S.groups, 0, sizeof S.groups); S.ng = 0; count_redo(); }
/* OUSWISFLIX: the filters over the list (the addons' tabs before: an addon is now in each card, and a sort): every stream
   in "All", the others only narrow it (nothing taken away); the sort and the filter kept for next time */
static const char *TS(const char *en) { char k[96]; snprintf(k, sizeof k, "%s (sources)", en); const char *t = T(k); return strcmp(t, k) ? t : en; } /* OUSWISFLIX: the sources page's own words (a key of their own: the same English word elsewhere keeps its own translation) */
enum { F_ALL, F_READY, F_4K, F_1080, F_PLAT, F_DUB, F_SUB, NFILT }; /* (the numbers kept: the filter is kept by its number) */
static const int CHIPORD[NFILT] = { F_ALL, F_READY, F_4K, F_1080, F_PLAT, F_DUB, F_SUB };
#define PV_ALLADD 1000   /* "Sort by"'s list: "All add-ons", then each addon (PV_ADD + its group): the list narrowed to one addon, the filters on it */
#define PV_ADD 2000
#define PV_STATE 3000 /* OUSWISFLIX: an addon that gave nothing to show, with what it did (not chosen) */
static unsigned reqTok; /* (the request whose addons' states the list shows) */
static int chip_pos(int f) { for (int i = 0; i < NFILT; i++) if (CHIPORD[i] == f) return i; return 0; }
enum { SO_BEST, SO_QUALITY, SO_SIZE, SO_ADDON, NSORT };
static const char *const SORTW[NSORT] = { "Best", "Quality", "Size", "Add-on" };
static void render_chips(void) { S.chipsLaid = 0; S.nchips = NFILT; for (int i = 0; i < NFILT; i++) S.chips[i] = CHIPORD[i]; if (S.chipIdx >= NFILT) S.chipIdx = 0; }
static int was_seen(const Stream *s) { for (int i = 0; i < S.nseen; i++) if (S.seen[i] == s) return 1; return 0; }
static int passes(const BestCard *c, int g) {
  if (S.addonName[0] && strcmp(S.groups[g].name, S.addonName)) return 0; /* (one addon chosen in "Sort by": its streams only) */
  switch (S.filt) { case F_READY: return c->ready > 0; case F_4K: return !strcmp(c->res, "4K"); case F_1080: return !strcmp(c->res, "1080p");
    case F_PLAT: return S.plat < 0 ? c->plat >= 0 : c->plat == S.plat; case F_DUB: return c->dub; case F_SUB: return c->arsub; default: return 1; } }
typedef struct { const Stream *s; const BestCard *c; int g, i; } SRow;
static int sortMode;
static int srow_cmp(const void *pa, const void *pb) { const SRow *a = pa, *b = pb;
  if (sortMode == SO_ADDON) { if (a->g != b->g) return a->g - b->g; return a->i - b->i; }
  if (sortMode == SO_QUALITY && a->c->resn != b->c->resn) { if (!a->c->resn || !b->c->resn) return a->c->resn ? -1 : 1; return b->c->resn - a->c->resn; }
  if (sortMode == SO_SIZE && a->c->mb != b->c->mb) { if (a->c->mb <= 0 || b->c->mb <= 0) return a->c->mb > 0 ? -1 : 1; return a->c->mb > b->c->mb ? -1 : 1; }
  return best_card_cmp(a->c, b->c); }
static SRow rowsBuf[STORE_MAX + 8];
/* OUSWISFLIX: the same file from two addons, known as AIOStreams knows it (github.com/Viren070/AIOStreams, AGPL-3.0: its way,
   written again here): by its file's name (its extension taken off, only its letters, digits and "+" kept, in small
   letters), by its fingerprint (a torrent's infoHash and file, or the file's own hash), or by its details together (its
   size within 10 %, its picture, its codec, HDR or Dolby Vision, 10-bit, its sound, its platform). Any one in common:
   the same file. A name too short to be a release, no size: that key not made */
#include <math.h>
#include <strings.h>
static unsigned key_h(const char *k) { unsigned h = 2166136261u; for (; *k; k++) h = (h ^ (unsigned char)*k) * 16777619u; return h ? h : 1; }
static int file_keys(const Stream *s, const BestCard *c, unsigned out[3]) {
  int n = 0; char b[300]; size_t k = 0; const char *nm = s->filename[0] ? s->filename : c ? c->rel : "";
  const char *dot = strrchr(nm, '.'); static const char *const EXT[] = { "mkv", "mp4", "avi", "ts", "m2ts", "webm", "mov", "wmv", "flv", "m4v", "mpg", "mpeg", NULL };
  size_t L = strlen(nm); const char *sp = strrchr(nm, ' '); /* (the card's name has spaces for dots: its last word the extension then) */
  for (int e = 0; EXT[e]; e++) { if (dot && !strcasecmp(dot + 1, EXT[e])) { L = (size_t)(dot - nm); break; } if (!dot && sp && !strcasecmp(sp + 1, EXT[e])) { L = (size_t)(sp - nm); break; } }
  b[k++] = 'f'; b[k++] = ':'; for (size_t i = 0; i < L && k + 1 < sizeof b; i++) { char ch = nm[i]; if ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || ch == '+') b[k++] = ch; else if (ch >= 'A' && ch <= 'Z') b[k++] = (char)(ch + 32); } b[k] = 0;
  if (k >= 2 + 10) out[n++] = key_h(b);
  if (!strncmp(s->url, "p2p://", 6)) { const char *q = s->url + 6; size_t hl = strcspn(q, "/?"); int idx = q[hl] == '/' ? atoi(q + hl + 1) : 0; if (hl >= 32 && hl < 64) { snprintf(b, sizeof b, "i:%.*s:%d", (int)hl, q, idx); for (char *p = b; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32; out[n++] = key_h(b); } }
  else if (s->hash[0]) { snprintf(b, sizeof b, "v:%s", s->hash); out[n++] = key_h(b); }
  if (c && c->mb > 0 && c->resn) { int bucket = (int)floor(log(c->mb) / log(1.10)); snprintf(b, sizeof b, "d:%d|%d|%s|%d%d%d|%s|%d", bucket, c->resn, c->codec, c->hdr, c->dv, c->bit10, c->audio, c->plat); out[n++] = key_h(b); }
  return n; }
static void rebuild(void) {
  const Stream *sel = S.idx < S.n ? S.items[S.idx] : NULL; int selKind = S.idx < S.n ? S.kind[S.idx] : 0; double now = app_now();
  int n = 0; static double nw[MAXITEMS];
  /* the resume row first (in "All") */
  if (S.filt == F_ALL) for (int g = 0; g < S.ng && n < MAXITEMS - 2; g++) if (S.groups[g].resume) for (int i = 0; i < S.groups[g].n && n < MAXITEMS - 2; i++) { S.items[n] = &S.groups[g].items[i]; S.card[n] = &S.groups[g].cards[i]; S.itemGroup[n] = g; S.kind[n] = R_RESUME; nw[n] = was_seen(S.items[n]) ? 0 : now; n++; }
  int nr = 0; for (int g = 0; g < S.ng; g++) { if (S.groups[g].resume) continue; for (int i = 0; i < S.groups[g].n && nr < STORE_MAX + 8; i++) if (passes(&S.groups[g].cards[i], g)) { rowsBuf[nr].s = &S.groups[g].items[i]; rowsBuf[nr].c = &S.groups[g].cards[i]; rowsBuf[nr].g = g; rowsBuf[nr].i = i; nr++; } }
  sortMode = S.sort; qsort(rowsBuf, nr, sizeof *rowsBuf, srow_cmp);
  int firstPlain = n; for (int i = 0; i < firstPlain; i++) { S.nalt[i] = 1; S.alt[i][0] = S.items[i]; S.altc[i][0] = S.card[i]; S.altg[i][0] = S.itemGroup[i]; }
  static unsigned ck[MAXITEMS][12]; static unsigned char nck[MAXITEMS];
  for (int r = 0; r < nr && n < MAXITEMS - 1; r++) {
    /* OUSWISFLIX: the same file from another addon: on the card that has it already (none taken away: each one played in turn) */
    unsigned fk[3]; int nk = rowsBuf[r].s->url[0] ? file_keys(rowsBuf[r].s, rowsBuf[r].c, fk) : 0, into = -1;
    for (int j = firstPlain; j < n && into < 0 && nk; j++) { if (S.nalt[j] >= MAXALT) continue; int hit = 0; for (int a = 0; a < nck[j] && !hit; a++) for (int b = 0; b < nk; b++) if (ck[j][a] == fk[b]) { hit = 1; break; }
      if (!hit) continue; int same = 0; for (int a = 0; a < S.nalt[j]; a++) if (S.altg[j][a] == rowsBuf[r].g) same = 1; if (!same) into = j; } /* (never two of one addon's on a card) */
    if (into >= 0) { int a = S.nalt[into]++; S.alt[into][a] = rowsBuf[r].s; S.altc[into][a] = rowsBuf[r].c; S.altg[into][a] = rowsBuf[r].g;
      for (int b = 0; b < nk && nck[into] < 12; b++) { int had = 0; for (int z = 0; z < nck[into]; z++) if (ck[into][z] == fk[b]) had = 1; if (!had) ck[into][nck[into]++] = fk[b]; } continue; } /* (its keys the card's too) */
    S.items[n] = rowsBuf[r].s; S.card[n] = rowsBuf[r].c; S.itemGroup[n] = rowsBuf[r].g; S.kind[n] = R_PLAIN; nw[n] = was_seen(S.items[n]) ? 0 : now; /* rows new to the list fade in (never pop) */
    S.nalt[n] = 1; S.alt[n][0] = S.items[n]; S.altc[n][0] = S.card[n]; S.altg[n][0] = S.itemGroup[n]; nck[n] = (unsigned char)nk; for (int b = 0; b < nk; b++) ck[n][b] = fk[b]; n++; }
  for (int j = firstPlain; j < n; j++) if (S.nalt[j] > 1) { /* the ready ones first (in the list's order), the card shown as its first */
    const Stream *as[MAXALT]; const BestCard *ac[MAXALT]; int ag[MAXALT], m = 0;
    for (int pass = 0; pass < 3; pass++) for (int a = 0; a < S.nalt[j]; a++) { int rd = S.altc[j][a]->ready; if ((pass == 0 && rd > 0) || (pass == 1 && rd == 0) || (pass == 2 && rd < 0)) { as[m] = S.alt[j][a]; ac[m] = S.altc[j][a]; ag[m] = S.altg[j][a]; m++; } }
    memcpy(S.alt[j], as, sizeof as[0] * m); memcpy(S.altc[j], ac, sizeof ac[0] * m); memcpy(S.altg[j], ag, sizeof ag[0] * m);
    S.items[j] = as[0]; S.card[j] = ac[0]; S.itemGroup[j] = ag[0]; }
  /* best stream on: the pick for this TV right after the resume row (the same "best first" as the cards: core/best.c) */
  if (best_on() && S.filt == F_ALL && n > firstPlain) { static const Stream *list[MAXITEMS]; int m = 0; for (int i = firstPlain; i < n; i++) list[m++] = S.items[i];
    BestRate r; const Stream *b = m ? best_pick(list, m, best_dur(sb_meta_cached(S.type, S.id), S.type), NULL, -1, &r) : NULL;
    if (b) { int at = firstPlain, bi = -1; for (int i = firstPlain; i < n; i++) if (S.items[i] == b) bi = i;
      memmove(S.items + at + 1, S.items + at, (n - at) * sizeof *S.items); memmove(S.card + at + 1, S.card + at, (n - at) * sizeof *S.card); memmove(S.itemGroup + at + 1, S.itemGroup + at, (n - at) * sizeof *S.itemGroup);
      memmove(S.kind + at + 1, S.kind + at, (n - at) * sizeof *S.kind); memmove(nw + at + 1, nw + at, (n - at) * sizeof *nw);
      memmove(S.alt + at + 1, S.alt + at, (n - at) * sizeof *S.alt); memmove(S.altc + at + 1, S.altc + at, (n - at) * sizeof *S.altc); memmove(S.altg + at + 1, S.altg + at, (n - at) * sizeof *S.altg); memmove(S.nalt + at + 1, S.nalt + at, (n - at) * sizeof *S.nalt);
      if (bi >= 0) { memcpy(S.alt[at], S.alt[bi + 1], sizeof S.alt[at]); memcpy(S.altc[at], S.altc[bi + 1], sizeof S.altc[at]); memcpy(S.altg[at], S.altg[bi + 1], sizeof S.altg[at]); S.nalt[at] = S.nalt[bi + 1]; } else { S.nalt[at] = 1; S.alt[at][0] = b; } /* (the best one: the same file's other addons with it) */
      S.items[at] = b; S.card[at] = bi >= 0 ? S.card[bi + 1] : NULL; S.itemGroup[at] = -1; S.kind[at] = R_BEST; nw[at] = S.bestShown || was_seen(b) ? 0 : now; S.bestShown = 1; n++;
      snprintf(S.bestSum, sizeof S.bestSum, "%s", r.sum); } }
  for (int i = 0; i < n; i++) { if (nw[i] == 0) { /* kept rows keep their fade */ int k = -1; for (int j = 0; j < S.n; j++) if (S.items[j] == S.items[i] && S.kind[j] == S.kind[i]) { k = j; break; } S.nwAt[i] = k >= 0 ? S.nwAt[k] : 0; } else S.nwAt[i] = nw[i]; }
  S.n = n; S.nseen = 0; for (int i = 0; i < n && S.nseen < MAXITEMS; i++) S.seen[S.nseen++] = S.items[i];
  int k = -1; if (sel) for (int i = 0; i < S.n; i++) if (S.items[i] == sel && S.kind[i] == selKind) k = i;
  S.idx = k >= 0 ? k : (S.idx < S.n ? S.idx : (S.n ? S.n - 1 : 0)); S.laid = 0;
  if (!S.moved) S.idx = 0; /* (OUSWISFLIX: not moved yet: the focus on the first card, the best, as the streams come in and sort) */
}
static int ordN;
static void add(const Stream *arr, int n, int gIdx, const char *gName, int resume) {
  if (gIdx >= MAXG) { fprintf(stderr, "[streams] %s: %d streams left out (more than %d addons)\n", gName ? gName : "an addon", n, MAXG - 1); return; } Group *g = &S.groups[gIdx]; if (gIdx >= S.ng) S.ng = gIdx + 1; if (!g->name[0]) snprintf(g->name, sizeof g->name, "%s", gName ? gName : T("Addon")); g->resume = resume;
  int kept = 0; for (int i = 0; i < S.ng; i++) kept += S.groups[i].n;
  int k = n < PER_ADDON - g->n ? n : PER_ADDON - g->n; if (k > STORE_MAX - kept) { int fair = FAIR_MIN - g->n; k = STORE_MAX - kept > fair ? STORE_MAX - kept : (fair < k ? fair : k); } /* (OUSWISFLIX: its first ones always) */
  if (k > 0) { g->items = realloc(g->items, (g->n + k) * sizeof *g->items); memcpy(g->items + g->n, arr, k * sizeof *arr);
    g->cards = realloc(g->cards, (g->n + k) * sizeof *g->cards); g->rows = realloc(g->rows, g->n + k); memset(g->rows + g->n, 0, k); int dur = best_dur(sb_meta_cached(S.type, S.id), S.type); /* (OUSWISFLIX: each one's card, read once) */
    for (int i = 0; i < k; i++) { best_card(&g->items[g->n + i], dur, &g->cards[g->n + i]); g->cards[g->n + i].ord = ++ordN; }
    g->n += k; }
  if (!resume) fprintf(stderr, "[streams] %s: %d of its %d streams on the sheet\n", g->name, k > 0 ? k : 0, n); /* (OUSWISFLIX: which addon gave what to the sheet) */
  count_redo();
  if (S.open) { render_chips(); rebuild(); }
}
/* OUSWISFLIX: what an addon did, in a few words (the Sort by list; the log says it in English) */
static void state_word(const SbAddonState *a, char *out, size_t cap) {
  if (a->state == SB_AS_ASKING || a->state == SB_AS_WAIT_ID) snprintf(out, cap, "%s", T("Still loading\xe2\x80\xa6"));
  else if (a->state == SB_AS_NONE) snprintf(out, cap, "%s", T("Has none"));
  else if (a->state == SB_AS_NOT_THIS) snprintf(out, cap, "%s", T("Doesn\xe2\x80\x99t take this title"));
  else if (a->state == SB_AS_FAILED) { if (a->code > 0) { char c[12]; snprintf(c, sizeof c, "%d", a->code); snprintf(out, cap, "%s", T1("Failed (error {n})", "n", c)); } else snprintf(out, cap, "%s", a->code == -2 ? T("Failed (a wrong answer)") : T("Failed (no answer)")); }
  else snprintf(out, cap, "%d", a->n); }
static void log_states(void) { SbAddonState st[SB_MAX_ADDON_STATES]; int ns = sb_streams_states(reqTok, st, SB_MAX_ADDON_STATES); if (!ns) return; char b[1200] = ""; size_t l = 0;
  for (int k = 0; k < ns && l < sizeof b - 120; k++) { static const char *const W[] = { "asking", "streams", "none", "failed", "doesn't take this title", "waiting for the IMDb id" }; const SbAddonState *a = &st[k];
    if (a->state == SB_AS_GOT) l += (size_t)snprintf(b + l, sizeof b - l, "%s%s: %d", k ? " \xc2\xb7 " : "", a->name, a->n);
    else if (a->state == SB_AS_FAILED) l += (size_t)snprintf(b + l, sizeof b - l, "%s%s: failed (%s%d)", k ? " \xc2\xb7 " : "", a->name, a->code > 0 ? "HTTP " : "", a->code);
    else l += (size_t)snprintf(b + l, sizeof b - l, "%s%s: %s", k ? " \xc2\xb7 " : "", a->name, W[a->state >= 0 && a->state < 6 ? a->state : 0]); }
  fprintf(stderr, "[streams] the addons: %s\n", b); }
/* the words of a card's badges, as the log says them (the tests read them) */
static void card_words(const BestCard *c, char *out, size_t cap) {
  snprintf(out, cap, "%s%s%s%s%s%s%s%s%s%s%s%s%s", c->res[0] ? c->res : "?", c->codec[0] ? " " : "", c->codec, c->ready > 0 ? " ready" : c->ready < 0 ? " not-ready" : "", c->dub ? " ar-dub" : "", c->arsub ? " ar-subs" : "",
    c->plat >= 0 ? " plat:" : "", c->plat >= 0 ? best_plat_en(c->plat) : "", c->hdr ? " HDR" : "", c->dv ? " DV" : "", c->cam ? " cam" : "", c->few ? " few-seeds" : "", c->p2p ? " torrent" : ""); }
static void log_order(void) {
  int sh = 0; char b[160]; fprintf(stderr, "[streams] the list: %d streams, sorted by %s, filter %d%s%s\n", S.n, SORTW[S.sort], S.filt, S.addonName[0] ? ", add-on " : "", S.addonName);
  for (int i = 0; i < S.n && sh < 8; i++) if (S.kind[i] == R_PLAIN && S.card[i]) { card_words(S.card[i], b, sizeof b); char more[300] = ""; size_t ml = 0;
    for (int a = 1; a < S.nalt[i]; a++) ml += snprintf(more + ml, ml < sizeof more ? sizeof more - ml : 0, "%s%s", a == 1 ? " + " : ", ", S.alt[i][a]->addon); /* (OUSWISFLIX: the same file from more addons) */
    fprintf(stderr, "[streams] %d) %s · %s%s\n", ++sh, b, S.items[i]->addon, more); }
  { int cards = 0, held = 0; for (int i = 0; i < S.n; i++) if (S.kind[i] == R_PLAIN && S.nalt[i] > 1) { cards++; held += S.nalt[i]; } if (cards) fprintf(stderr, "[streams] the same file from more than one add-on: %d cards hold %d streams\n", cards, held); }
  if (S.sort == SO_BEST && S.filt == F_ALL) { static const Stream *list[MAXITEMS]; int m = 0, first = -1; for (int i = 0; i < S.n; i++) if (S.kind[i] == R_PLAIN) { if (first < 0 && S.card[i] && S.card[i]->playable) first = i; list[m++] = S.items[i]; }
    BestRate r; const Stream *bp = m ? best_pick(list, m, best_dur(sb_meta_cached(S.type, S.id), S.type), NULL, -1, &r) : NULL;
    fprintf(stderr, "[streams] the automatic best stream is the first card that plays here: %s\n", bp && first >= 0 && bp == S.items[first] ? "yes" : bp ? "no" : "none plays"); } }
static void on_part(StreamGroup *g, int gi, void *ud) { if ((unsigned)(uintptr_t)ud == S.tok) add(g->items, g->n, gi + 1, g->name, 0); free(g->items); } /* the part is ours: add() keeps copies */
static void on_any(int pending, int count, void *ud) { if ((unsigned)(uintptr_t)ud != S.tok) return; S.pend = pending; S.asked = count; } /* (with it, an addon's answer is read whole, not its first 40: add() keeps PER_ADDON) */
static void on_done(int total, void *ud) { (void)total; if ((unsigned)(uintptr_t)ud != S.tok) return; S.loading = 0; log_states(); if (S.open) { rebuild(); log_order(); } }
static int key(int k);
static void tick(float dt);
static void draw(void);
static Screen *sUnder; /* the overlay the sheet opened over (All channels), given the keys back when it closes */
static int overP; /* over the playing picture (a channel held in the hub over it): drawn by the player's side, a little smaller, the picture never stopped */
static Screen sheet = { NULL, NULL, key, tick, draw, NULL, NULL, NULL };
static float sheet_x(void) { return app_rtl() ? 0 : SB_W - SW; }
static char emptyNote[200]; /* said instead of "No streams found." (an episode that has not aired) */
void streams_empty_note(const char *t) { snprintf(emptyNote, sizeof emptyNote, "%s", t ? t : ""); }
void streams_show(const char *type, const char *id, const char *vid, const char *title, const char *epLabel) {
  emptyNote[0] = 0;
  char k[160]; snprintf(k, sizeof k, "%s|%s", type, vid);
  float cur = S.closing ? S.out.v : S.open ? S.op.v : 0; S.open = 1; S.closing = 0; S.zone = 0; if (app_overlay != &sheet) sUnder = app_overlay; app_overlay = &sheet; /* (over All channels: it has the keys again after) */
  /* from closed: it slides in once with its glass baked; reopened mid-close: the slide just turns back */
  if (cur < 0.01f) { tween_set(&S.op, 0); tween_set(&S.x, 48); tween_set(&S.phA, 1); tween_set(&S.msgA, 0); tween_set(&S.spA, 1); Uint32 b0 = SDL_GetTicks(); sglass_bake(&S.glass, sheet_x(), 0, SW, SB_H); fpill_snap(&S.pill); S.enterAt = app_now() + (SDL_GetTicks() - b0) / 1000.0 + 0.06; }
  else tween_set(&S.op, cur);
  tween_to(&S.op, 1, 0.2f, EASE_CSS_EASEOUT); tween_to(&S.x, 0, 0.26f, EASE_CSS_EASEOUT);
  snprintf(S.title, sizeof S.title, "%s", title ? title : ""); snprintf(S.ep, sizeof S.ep, "%s", epLabel ? epLabel : "");
  /* minimised and reopened: keep the results (and the focus) instead of asking every addon again */
  if (!strcmp(k, S.key) && (S.loading || S.ng) && app_now() - S.t < 600) { render_chips(); rebuild(); return; }
  snprintf(S.key, sizeof S.key, "%s", k); S.t = app_now(); S.n = 0; S.idx = 0; S.nseen = 0; S.bestShown = 0; groups_clear(); snprintf(S.type, sizeof S.type, "%s", type); snprintf(S.id, sizeof S.id, "%s", id); snprintf(S.vid, sizeof S.vid, "%s", vid);
  S.filter = -1; S.sort = atoi(store_get("srcSort", "0")); S.filt = atoi(store_get("srcFilter", "0")); S.plat = atoi(store_get("srcPlat", "-1")); S.pop = 0; /* (OUSWISFLIX: the last sort and filter) */
  if (S.sort < 0 || S.sort >= NSORT) S.sort = 0; if (S.filt < 0 || S.filt >= NFILT) S.filt = 0; if (S.plat >= best_plat_n()) S.plat = -1; render_chips(); S.chipIdx = chip_pos(S.filt); S.addonName[0] = 0; /* (every addon: one is chosen for this title only) */
  S.tok++; S.loading = 1; S.moved = 0; qt_set(&S.chipsX, 0); qt_set(&S.listY, 0);
  Stream r; if (sb_resume_stream(id, vid, &r)) { Stream x = r; /* (it keeps its addon: played again, it is remembered as that addon's, not as "Last used") */ snprintf(x.name, sizeof x.name, "%s", T("Resume last stream")); S.resumeSum[0] = 0; { BestRate br; memset(&br, 0, sizeof br); best_rate(&r, NULL, -1, 100, &br); snprintf(S.resumeSum, sizeof S.resumeSum, "%s", br.sum); } /* its specs laid out as the best fit's are */
    add(&x, 1, 0, T("Last used"), 1); }
  else rebuild();
  S.pend = S.asked = 0; S.left[0] = S.leftOld[0] = 0; tween_set(&S.leftA, 0); /* (a new list: its own count) */
  reqTok = sb_streams_ex(type, vid, on_part, on_done, on_any, (void *)(uintptr_t)S.tok);
}
void streams_show_over_player(const char *type, const char *id, const char *title) { overP = 1; streams_show(type, id, id, title, NULL); }
int streams_over_player(void) { return overP && S.open; }
void streams_over_frame(float dt) { if (!overP) return; tick(dt); float a = S.closing ? S.out.v : S.open ? S.op.v : 0; if (!S.open && a <= 0.001f) { overP = 0; return; }
  const float k = 0.88f; gfx_scale_push(k, k, app_rtl() ? 0 : SB_W, SB_H / 2); draw(); gfx_scale_pop(); } /* (a little smaller, against its edge) */
int streams_over_key(int k) { return key(k); }
void streams_close(int instant) {
  if (!S.open && !instant) return; if (S.open) fprintf(stderr, "[streams] the sheet closed\n"); S.open = 0; if (app_overlay == &sheet) app_overlay = sUnder; sUnder = NULL; S.info = 0; S.holding = 0; tween_set(&S.infoK, 0);
  if (instant) { S.closing = 0; tween_set(&S.op, 0); return; }
  S.closing = 1; app_occluder_drop(); tween_set(&S.out, S.op.v); tween_to(&S.out, 0, 0.18f, EASE_IN_OUT); tween_to(&S.x, 32, 0.2f, EASE_CSS_EASEOUT);
}
static void play(int i) { const Stream *s = S.items[i]; fpill_press(&S.pill);
  { static Stream same[MAXALT]; int m = 0; if (S.nalt[i] > 1) for (int a = 0; a < S.nalt[i] && a < MAXALT; a++) same[m++] = *S.alt[i][a]; /* OUSWISFLIX: the same file from the other addons, tried in turn if it doesn't play */
    player_same_file(m > 1 ? same : NULL, m, S.vid); if (m > 1) { s = &same[0]; fprintf(stderr, "[streams] the same file from %d add-ons: %s first\n", m, s->addon); } }
  if (overP && player_open()) { streams_close(0); hub_close(); player_zap_begin(); player_quiet_next(); } /* (over the picture: the switch fades through black as the channel keys do) */
  app_play(s, S.type, S.id, S.vid, 0); }
/* the best pick's details: the row grows into a panel that hugs the stream's own words (every line as the addon wrote
   it, wrapped, nothing cut), on the sheets' glass; a long one scrolls with Up/Down */
#define INFO_PAD 36.0f
#define INFO_M 64.0f   /* the screen's safe margin */
static const char *INFO_LBL[3] = { "Name", "Description", "File" };
static const char *info_text(const Stream *s, int i) { return i == 0 ? s->name : i == 1 ? s->title : s->filename; }
static const char *info_title(void) { return S.idx < S.n && S.kind[S.idx] == R_RESUME ? T("Resume last stream") : T("Best fit for this TV"); } /* the details panel's heading: the row it came from */
static void info_sub(const Stream *s, char *out, size_t cap) { const char *sum = S.idx < S.n && S.kind[S.idx] == R_RESUME ? S.resumeSum : S.bestSum; snprintf(out, cap, "%s%s%s", s->addon, s->addon[0] && sum[0] ? "  \xc2\xb7  " : "", sum); }
/* the widest line of some words (each of their lines measured alone) */
static float lines_w(const char *t, int px, int wt) { float m = 0; char b[600]; const char *p = t;
  while (*p) { const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p); if (l >= sizeof b) l = sizeof b - 1; memcpy(b, p, l); b[l] = 0; float w = text_width(b, px, wt, 0); if (w > m) m = w; if (!e) break; p = e + 1; }
  return m; }
static float info_measure(const Stream *s, float w) {
  char sub[320]; info_sub(s, sub, sizeof sub); float h = text_line_height(30) + 8 + text_wrap_count(sub, w, 3, 24, 600, 0) * 32.0f;
  for (int i = 0; i < 3; i++) { const char *t = info_text(s, i); if (!t[0]) continue; h += 26 + text_line_height(21) + 6 + text_wrap_count(t, w, 80, 26, 400, 0) * 36.0f; }
  return h; }
static void info_open(void) {
  if (S.idx >= S.n) return; const Stream *s = S.items[S.idx]; S.infoS = s; S.info = 1; qt_set(&S.infoY, 0);
  /* its width: the widest line, between a minimum and the sheet's content; its height: the words, within the screen's margins */
  char sub[320]; info_sub(s, sub, sizeof sub); float nat = fmaxf(text_width(info_title(), 30, 700, -0.2f), lines_w(sub, 24, 600));
  for (int i = 0; i < 3; i++) { const char *t = info_text(s, i); if (t[0]) nat = fmaxf(nat, lines_w(t, 26, 400)); }
  float cw = clampf(ceilf(nat) + 2, 520, LW - 2 * INFO_PAD); S.infoW = cw; S.infoH = info_measure(s, cw);
  float pw = cw + 2 * INFO_PAD, ph = clampf(S.infoH + 2 * INFO_PAD, 180, SB_H - 2 * INFO_M);
  float rowY = CLIP_Y + LIST_PAD + S.listY.v + S.itemY[S.idx], py = clampf(rowY + S.itemH[S.idx] / 2 - ph / 2, INFO_M, SB_H - INFO_M - ph), rx = app_rtl() ? LW - pw : 0;
  S.infoFrom[0] = 0; S.infoFrom[1] = rowY; S.infoFrom[2] = LW; S.infoFrom[3] = S.itemH[S.idx];
  S.infoTo[0] = rx; S.infoTo[1] = py; S.infoTo[2] = pw; S.infoTo[3] = ph;
  sglass_bake(&S.pglass, sheet_x() + PADX + rx, py, pw, ph); /* the same frosted backdrop and accent as the sheet, for its own place */
  tween_to(&S.infoK, 1, 0.34f, EASE_ROW); }
static void info_close(void) { S.info = 0; tween_to(&S.infoK, 0, 0.26f, EASE_ROW); }
/* an episode's list: its Watched pill by its name at the top (Up from the list or the providers) */
static int is_ep_list(void) { return S.ep[0] && strchr(S.vid, ':') != NULL; }
static Item ep_item(void) { Item it; memset(&it, 0, sizeof it); snprintf(it.id, sizeof it.id, "%s", S.id); snprintf(it.type, sizeof it.type, "%s", S.type); snprintf(it.videoId, sizeof it.videoId, "%s", S.vid); it.ep = 1; return it; }
static void ep_toggle(void) { Item it = ep_item(); sound_play(SND_TOGGLE); lib_toggle_watched(&it, js_arr(sb_meta_cached(S.type, S.id), "videos")); app_refresh_boards(); if (SCR == SCR_DETAIL) { extern void detail_refresh_watched(void); detail_refresh_watched(); } } /* (the episodes under the sheet ticked at once, not on the page's next visit) */
static void ep_act(int a, int b) { (void)a; (void)b; S.zone = 2; ep_toggle(); }
/* OUSWISFLIX: choosing a filter, a sort or a platform: applied, kept, the list from its top */
static void apply(void) { char b[8]; snprintf(b, sizeof b, "%d", S.sort); store_set("srcSort", b); snprintf(b, sizeof b, "%d", S.filt); store_set("srcFilter", b); snprintf(b, sizeof b, "%d", S.plat); store_set("srcPlat", b);
  S.idx = 0; S.enterAt = app_now(); S.chipsLaid = 0; rebuild(); log_order(); }
static void pop_open(int which) { S.pop = which; S.popN = 0;
  if (which == 1) { for (int i = 0; i < NSORT; i++) S.popV[S.popN++] = i; S.popIdx = S.sort; /* the sorts, then "All add-ons" and every addon by its name (OUSWISFLIX) */
    S.popV[S.popN++] = PV_ALLADD; for (int g = 0; g < S.ng && S.popN < MAXG + 7; g++) if (!S.groups[g].resume && S.groups[g].n) S.popV[S.popN++] = PV_ADD + g;
    { SbAddonState st[SB_MAX_ADDON_STATES]; int ns = sb_streams_states(reqTok, st, SB_MAX_ADDON_STATES); for (int k = 0; k < ns && S.popN < MAXG + 7; k++) { int has = 0; for (int g = 0; g < S.ng && !has; g++) has = !S.groups[g].resume && S.groups[g].n && !strcmp(S.groups[g].name, st[k].name); if (!has) S.popV[S.popN++] = PV_STATE + k; } } } /* OUSWISFLIX: then every addon that gave nothing to show, with what it did */
  else { S.popV[S.popN++] = -1; S.popIdx = 0; int have[32] = { 0 }; for (int g = 0; g < S.ng; g++) for (int i = 0; i < S.groups[g].n; i++) if (S.groups[g].cards[i].plat >= 0) have[S.groups[g].cards[i].plat]++;
    for (int i = 0; i < best_plat_n() && S.popN < 16; i++) if (have[i]) { if (i == S.plat) S.popIdx = S.popN; S.popV[S.popN++] = i; } }
  sound_focus(); }
static void pop_choose(int i) { if (i < 0 || i >= S.popN) return; if (S.pop == 1 && S.popV[i] >= PV_STATE) { nudge_start(&S.nudge, K_RIGHT); return; } /* (an addon with nothing to show: nothing to choose) */ if (S.pop == 1) { int v = S.popV[i]; if (v < NSORT) S.sort = v; else if (v == PV_ALLADD) S.addonName[0] = 0; else snprintf(S.addonName, sizeof S.addonName, "%s", S.groups[v - PV_ADD].name); } else { S.filt = F_PLAT; S.plat = S.popV[i]; S.chipIdx = chip_pos(F_PLAT); } S.pop = 0; sound_play(SND_TOGGLE); apply(); }
static void filt_choose(int f) { if (f == F_PLAT) { pop_open(2); return; } S.filt = f; S.chipIdx = chip_pos(f); sound_play(SND_TOGGLE); apply(); }
static int key(int k) {
  /* closed, yet still given the keys (a sheet left as the overlay after it closed: the tester's freeze on webOS 10, Back
     twice after a torrent episode, then every OK toggled the episode's Watched pill unseen and Back did nothing): it
     lets go, and the key goes on to the page */
  if (!S.open) { if (app_overlay == &sheet) app_overlay = sUnder; sUnder = NULL; S.zone = 0; fprintf(stderr, "[streams] closed but still given the keys: let go\n"); return -1; }
  if (S.zone == 2) { /* the Watched pill */
    if (k == K_OK) ep_toggle(); else if (k == K_DOWN) { S.zone = 4; sound_focus(); } else if (k == K_BACK || k == K_LEFT) streams_close(0); else nudge_start(&S.nudge, k);
    return 1; }
  if (S.info) { float mx = S.infoH - (S.infoTo[3] - 2 * INFO_PAD); if (mx < 0) mx = 0;
    /* any way out closes it (it shrinks back into its row): Back, OK, Left/Right, or Up/Down past its ends */
    if (k == K_BACK || k == K_OK || k == K_LEFT || k == K_RIGHT) info_close();
    else if (k == K_DOWN || k == K_UP) { float to = S.infoY.to + (k == K_DOWN ? 160 : -160); to = to < 0 ? 0 : to > mx ? mx : to; if (to == S.infoY.to) info_close(); else qt_to(&S.infoY, to, 0.24f); }
    return 1; }
  if (S.pop) { /* OUSWISFLIX: an open list (the sort, or the platforms): Up / Down, OK chooses, Back closes it */
    if (k == K_UP) { if (S.popIdx > 0) S.popIdx--; else nudge_start(&S.nudge, k); }
    else if (k == K_DOWN) { if (S.popIdx < S.popN - 1) S.popIdx++; else nudge_start(&S.nudge, k); }
    else if (k == K_OK) pop_choose(S.popIdx);
    else if (k == K_BACK || k == K_LEFT || k == K_RIGHT) S.pop = 0;
    return 1; }
  if (S.zone == 4) { /* OUSWISFLIX: "Sort by" */
    if (k == K_OK) pop_open(1); else if (k == K_DOWN) S.zone = 1; else if (k == K_UP) { if (is_ep_list()) { S.zone = 2; sound_focus(); } else nudge_start(&S.nudge, k); }
    else if (k == K_BACK || k == K_LEFT) streams_close(0); else nudge_start(&S.nudge, k);
    return 1; }
  if (S.zone == 1) { /* OUSWISFLIX: the filters: the focus moves, OK applies (the platforms: their list) */
    if (k == K_RIGHT) { if (S.chipIdx >= NFILT - 1) nudge_start(&S.nudge, k); else S.chipIdx++; }
    else if (k == K_LEFT) { if (S.chipIdx > 0) S.chipIdx--; else streams_close(0); }
    else if (k == K_OK) filt_choose(S.chips[S.chipIdx]);
    else if (k == K_DOWN) { if (S.n) S.zone = 0; else nudge_start(&S.nudge, k); }
    else if (k == K_UP) S.zone = 4;
    else if (k == K_BACK) streams_close(0);
    return 1; }
  S.moved = 1; /* (a key on the list: the focus stays where it is put, the list sorting under it) */
  if (k == K_DOWN) { if (S.idx < S.n - 1) S.idx++; else nudge_start(&S.nudge, k); }
  else if (k == K_UP) { if (S.idx > 0) S.idx--; else S.zone = 1; }
  else if (k == K_RIGHT) nudge_start(&S.nudge, k);
  else if (k == K_OK) { if (S.idx < S.n && S.kind[S.idx] != R_PLAIN) { S.holding = 1; S.swelled = 0; S.holdAt = app_now(); } /* a tap plays it, held: its details */
    else if (S.idx < S.n) play(S.idx); }
  else if (k == K_BACK) { S.zone = 1; S.idx = 0; S.chipIdx = chip_pos(S.filt); fprintf(stderr, "[streams] Back: up to the filters\n"); } /* OUSWISFLIX: Back in the list: up to the filters at once (Back there: the page closes) */
  else if (k == K_LEFT) streams_close(0);
  return 1;
}
#define NM_PX 27
#define NM_LH 35.0f   /* 27px at 1.3 */
#define DS_PX 26
#define DS_LH 37.0f   /* 26px at 1.42 */
static float head_h(void) { return 26 + text_line_height(24) + 10; }
/* OUSWISFLIX: every card the same height (nothing measured: a thousand of them laid out at once) */
typedef struct { char t[64]; uint32_t fg, bg, ring; } Badge;
static int badges_of(const BestCard *c, const char *addon, int kind, Badge *b, int max, int row);
static int card_rows(int i) { /* the lines its badges take (the card a line taller for each one past the first) */
  const BestCard *c = S.card[i]; if (!c) return 1; unsigned char *cache = NULL;
  if (S.kind[i] == R_PLAIN && S.itemGroup[i] >= 0 && S.nalt[i] <= 1) { Group *g = &S.groups[S.itemGroup[i]]; long k = c - g->cards; if (k >= 0 && k < g->n) cache = &g->rows[k]; }
  if (cache && *cache) return *cache;
  Badge b[32]; int nb = badges_of(c, S.items[i]->addon, S.kind[i], b, 32, i), rows = 1; float bx = 0, cw = LW - 16 - QB_W - 22 - 20;
  for (int k = 0; k < nb; k++) { float w = text_width(b[k].t, 22, 600, 0) + 28; if (w > cw) w = cw; if (bx > 0 && bx + w > cw) { rows++; bx = 0; } bx += w + 10; }
  if (cache) *cache = (unsigned char)rows; return rows; }
static void layout(void) { if (S.laid) return; S.laid = 1;
  if (S.rowsGen != (unsigned)i18n_gen()) { S.rowsGen = (unsigned)i18n_gen(); for (int g = 0; g < S.ng; g++) if (S.groups[g].rows) memset(S.groups[g].rows, 0, S.groups[g].n); } /* (another language: badges of other widths) */
  float y = 0; for (int i = 0; i < S.n; i++) { float h = SCARD_H + (card_rows(i) - 1) * 48.0f; S.headY[i] = -1; S.itemY[i] = y; S.itemH[i] = h; y += h + SCARD_GAP; } }
static void tick(float dt) {
  tween_tick(&S.x, dt > 0.034f ? 0.034f : dt); tween_tick(&S.op, dt > 0.034f ? 0.034f : dt); tween_tick(&S.out, dt); if (S.closing && !S.out.on && S.out.v <= 0) S.closing = 0;
  nudge_tick(&S.nudge, dt); qt_tick(&S.chipsX, dt); qt_tick(&S.listY, dt); fpill_tick(&S.pill, dt); sglass_tick(&S.glass, dt);
  layout(); float y = S.idx > 0 && S.idx - 1 < S.n ? S.itemY[S.idx - 1] : 0; /* the card above the focus stays fully visible */
  qt_to(&S.listY, -y, 0.24f);
  if (S.zone == 0 && S.idx < S.n) fpill_to(&S.pill, 0, S.itemY[S.idx], LW, S.itemH[S.idx], GLIDE_DUR); else fpill_hide(&S.pill);
  fpill_tick(&S.chipPill, dt); qt_tick(&S.ulX, dt); qt_tick(&S.ulW, dt); tween_to(&S.phA, S.loading && !S.n ? 1 : 0, 0.22f, EASE_IN_OUT); tween_to(&S.msgA, !S.loading && !S.n ? 1 : 0, 0.26f, EASE_IN_OUT); tween_to(&S.spA, S.loading ? 1 : 0, 0.25f, EASE_IN_OUT);
  { char nl[96] = ""; if (S.loading && S.pend > 0) { char n[16]; snprintf(n, sizeof n, "%d", S.pend); snprintf(nl, sizeof nl, "%s", S.pend == 1 ? T("1 add-on left") : T1("{n} add-ons left", "n", n)); }
    if (nl[0] && strcmp(nl, S.left)) { snprintf(S.leftOld, sizeof S.leftOld, "%s", S.left); snprintf(S.left, sizeof S.left, "%s", nl); S.leftAt = app_now(); } /* (a new count: it fades in over the last) */
    tween_to(&S.leftA, S.loading && S.pend > 0 && app_now() - S.t > 1.2 ? 1 : 0, 0.3f, EASE_IN_OUT); tween_tick(&S.leftA, dt); } /* (said only once the wait is noticed: a quick answer never flashes it) */
  tween_tick(&S.phA, dt); tween_tick(&S.msgA, dt); tween_tick(&S.spA, dt); tween_tick(&S.infoK, dt); qt_tick(&S.infoY, dt); sglass_tick(&S.pglass, dt);
  { int rk = S.zone * 1000 + S.idx + (S.idx < S.n ? S.kind[S.idx] * 100000 : 0); if (rk != S.restKey) { S.restKey = rk; S.restAt = app_now(); } }
  if (S.holding) {
    if (S.zone != 0 || S.idx >= S.n || S.kind[S.idx] == R_PLAIN || !S.open) S.holding = 0;
    else if (app_hold_k(S.holdAt) >= 1) { S.holding = 0; info_open(); }
    else if (!app_ok_down()) { S.holding = 0; play(S.idx); }
    else if (app_hold_k(S.holdAt) > 0 && !S.swelled) { S.swelled = 1; sound_play(SND_HOLD); } }
}
static void chip_focus(int i, int b) { (void)b; if (S.zone != 1 || S.chipIdx != i) { S.zone = 1; S.chipIdx = i; } }
static void chip_act(int i, int b) { (void)b; S.zone = 1; S.chipIdx = i; filt_choose(i); }
static void sort_focus(int i, int b) { (void)i; (void)b; S.zone = 4; }
static void sort_act(int i, int b) { (void)i; (void)b; S.zone = 4; pop_open(1); }
static void pop_focus(int i, int b) { (void)b; S.popIdx = i; }
static void pop_act(int i, int b) { (void)b; pop_choose(i); }
static void item_focus(int i, int b) { (void)b; if (S.zone != 0 || S.idx != i) { S.zone = 0; S.idx = i; } }
static void item_act(int i, int b) { (void)b; S.zone = 0; S.idx = i; play(i); }
static void outside_act(int a, int b) { (void)a; (void)b; if (S.pop) { S.pop = 0; return; } streams_close(0); } /* beside the sheet: put it away (an open list: that first) */
/* the small spinner: a quarter turn of the accent on a faint ring */
static void spinner(float cx, float cy) {
  gfx_ring(cx - 10, cy - 10, 20, 20, 10, 3, acc_a(0.25f)); float ph = (float)fmod(app_now() / 0.8, 1) * 6.2832f;
  for (int i = 0; i < 7; i++) { float an = ph - 2.36f + i * 0.26f; gfx_circle(cx + cosf(an) * 8.5f, cy + sinf(an) * 8.5f, 1.5f, ACC2); }
}
/* OUSWISFLIX: the filters' words ("📺 Platform ▾", or the platform chosen) */
static void chip_text(int pos, char *lbl, size_t lc, char *cnt, size_t cc) { cnt[0] = 0; (void)cc; int i = CHIPORD[pos];
  static const char *const W[NFILT] = { "All", "\xe2\x9a\xa1 Ready", "4K", "1080p", NULL, "\xf0\x9f\x8e\x99\xef\xb8\x8f Arabic dub", "\xf0\x9f\x92\xac Arabic subtitles" };
  if (i == F_PLAT) snprintf(lbl, lc, "\xf0\x9f\x93\xba %s \xe2\x96\xbe", S.filt == F_PLAT && S.plat >= 0 ? best_plat_word(S.plat) : TS("Platform")); else snprintf(lbl, lc, "%s", i == F_4K || i == F_1080 ? W[i] : T(W[i])); }
static float chipX[NFILT], chipW[NFILT], sortBX, sortBW;
static void draw_chip_row(float x0, float y, int rtl) {
  float x = 0; float xs[MAXG + 1], *ws = S.chW;
  if (!S.chipsLaid || S.chLg != i18n_gen()) { S.chipsLaid = 1; S.chLg = i18n_gen();
    for (int i = 0; i < S.nchips; i++) { chip_text(i, S.chLbl[i], sizeof S.chLbl[i], S.chCnt[i], sizeof S.chCnt[i]); ws[i] = 40 + text_width(S.chLbl[i], 24, 600, 0); } }
  for (int i = 0; i < S.nchips; i++) { xs[i] = x; x += ws[i] + 12; }
  float want = 0; if (S.zone == 1 && S.chipIdx < S.nchips) { float e = xs[S.chipIdx] + ws[S.chipIdx]; if (e > LW - 20) want = e - LW + 20; }
  qt_to(&S.chipsX, want, 0.24f);
  gfx_clip_push(x0 - 6, y - 6, LW + 12, 76);
  #define CHIP_X(lx_, w_) (rtl ? x0 + LW - ((lx_) - S.chipsX.v) - (w_) : x0 + (lx_) - S.chipsX.v)
  for (int i = 0; i < S.nchips; i++) { const char *lbl = S.chLbl[i];
    int id = S.chips[i], cur = id == S.filt, f = S.zone == 1 && i == S.chipIdx && !S.pop; float cx = CHIP_X(xs[i], ws[i]), h = 56;
    float nx = f ? nudge_x(&S.nudge) : 0; cx += nx; chipX[i] = cx; chipW[i] = ws[i];
    hit_add(cx, y, ws[i], h, chip_focus, chip_act, i, 0);
    /* the one in use: white, the page's words dark on it; a filter of its own colour (ready green, dub dark green, subtitles blue) ringed in it; the focus: the accent */
    uint32_t ring = id == F_READY ? RGB(70, 200, 110) : id == F_DUB ? RGB(40, 150, 80) : id == F_SUB ? RGB(60, 130, 220) : WHITE_A(60);
    uint32_t fg = f ? ACC_FG : cur ? RGB(20, 20, 24) : id == F_READY ? RGB(130, 230, 150) : id == F_DUB ? RGB(120, 220, 150) : id == F_SUB ? RGB(140, 190, 255) : WHITE_A(220);
    if (f) gfx_rrect(cx, y, ws[i], h, 18, ACC | 0xff000000u); else if (cur) gfx_rrect(cx, y, ws[i], h, 18, WHITE_A(245)); else { gfx_rrect(cx, y, ws[i], h, 18, WHITE_A(16)); gfx_ring(cx, y, ws[i], h, 18, 1.5f, ring); }
    text_draw(lbl, cx + ws[i] / 2, y + (h - text_line_height(24)) / 2, 24, 600, fg, 0, 0, ALIGN_CENTER); }
  gfx_clip_pop();
  #undef CHIP_X
}
/* OUSWISFLIX: "Sort by: Best ▾", on the title's line at the far side */
static void draw_sort_btn(float x0, float y, int rtl) {
  char v[64]; snprintf(v, sizeof v, "%s \xe2\x96\xbe", TS(SORTW[S.sort])); const char *k = T("Sort by:");
  float kw = text_width(k, 24, 500, 0), vw = text_width(v, 24, 700, 0), w = 28 + kw + 10 + vw + 28, h = 60, bx = rtl ? x0 : x0 + LW - w; sortBX = bx; sortBW = w;
  int f = S.zone == 4 && !S.pop; float nx = f ? nudge_x(&S.nudge) : 0; bx += nx;
  hit_add(bx, y, w, h, sort_focus, sort_act, 0, 0);
  gfx_rrect(bx, y, w, h, 20, f ? (ACC | 0xff000000u) : WHITE_A(20)); if (!f) gfx_ring(bx, y, w, h, 20, 1, WHITE_A(40));
  float ty = y + (h - text_line_height(24)) / 2;
  if (rtl) { text_draw(k, bx + w - 28, ty, 24, 500, f ? ACC_FG : WHITE_A(220), 0, 0, ALIGN_RIGHT); text_draw(v, bx + w - 28 - kw - 10, ty, 24, 700, f ? ACC_FG : ACC3, 0, 0, ALIGN_RIGHT); }
  else { text_draw(k, bx + 28, ty, 24, 500, f ? ACC_FG : WHITE_A(220), 0, 0, ALIGN_LEFT); text_draw(v, bx + 28 + kw + 10, ty, 24, 700, f ? ACC_FG : ACC3, 0, 0, ALIGN_LEFT); }
}
/* OUSWISFLIX: the open list under its button: the sorts, or the platforms the streams name (each with how many) */
static void draw_pop(int rtl) {
  if (!S.pop) return; int vis = S.popN < 9 ? S.popN : 9, first = S.popIdx - vis / 2; if (first > S.popN - vis) first = S.popN - vis; if (first < 0) first = 0; /* (a long list: nine at a time, the focus kept in them) */
  float w = 480, ih = 64, h = vis * ih + 20, px, py;
  if (S.pop == 1) { px = rtl ? sortBX : sortBX + sortBW - w; py = 52 + 30 + 6 + 66; } else { int cp = chip_pos(F_PLAT); float cx = chipX[cp], cw = chipW[cp]; px = rtl ? cx + cw - w : cx; py = CHIPS_Y + 66; }
  if (px < sheet_x() + 16) px = sheet_x() + 16; if (px + w > sheet_x() + SW - 16) px = sheet_x() + SW - 16 - w;
  hit_shield(px, py, w, h); gfx_shadow(px, py + 12, w, h, 20, 40, BLACK_A(140)); gfx_rrect(px, py, w, h, 20, RGBA(30, 28, 38, 250)); gfx_ring(px, py, w, h, 20, 1, WHITE_A(36));
  int cnt[32] = { 0 }; if (S.pop == 2) for (int g = 0; g < S.ng; g++) for (int i = 0; i < S.groups[g].n; i++) if (S.groups[g].cards[i].plat >= 0) cnt[S.groups[g].cards[i].plat]++;
  for (int i = first; i < first + vis; i++) { float iy = py + 10 + (i - first) * ih; int f = i == S.popIdx, on = S.pop == 1 ? (S.popV[i] < NSORT ? S.popV[i] == S.sort : S.popV[i] == PV_ALLADD ? !S.addonName[0] : S.popV[i] >= PV_STATE ? 0 : !strcmp(S.groups[S.popV[i] - PV_ADD].name, S.addonName)) : (S.filt == F_PLAT && S.popV[i] == S.plat);
    hit_add(px, iy, w, ih, pop_focus, pop_act, i, 0);
    if (S.pop == 1 && S.popV[i] == PV_ALLADD && i > first) gfx_rect(px + 24, iy - 1, w - 48, 1, WHITE_A(40)); /* (the addons under the sorts) */
    if (f) gfx_rrect(px + 8, iy, w - 16, ih, 14, ACC | 0xff000000u);
    char lb[96], n[64] = ""; SbAddonState stv[SB_MAX_ADDON_STATES]; int dim = 0;
    if (S.pop == 1 && S.popV[i] >= PV_STATE) { int ns = sb_streams_states(reqTok, stv, SB_MAX_ADDON_STATES), k = S.popV[i] - PV_STATE; const SbAddonState *a = k < ns ? &stv[k] : NULL; dim = 1;
      snprintf(lb, sizeof lb, "%s", a ? a->name : ""); if (a) state_word(a, n, sizeof n); }
    else if (S.pop == 1) snprintf(lb, sizeof lb, "%s", S.popV[i] < NSORT ? TS(SORTW[S.popV[i]]) : S.popV[i] == PV_ALLADD ? T("All add-ons") : S.groups[S.popV[i] - PV_ADD].name); else if (S.popV[i] < 0) snprintf(lb, sizeof lb, "%s", T("All platforms")); else { snprintf(lb, sizeof lb, "%s", best_plat_word(S.popV[i])); snprintf(n, sizeof n, "%d", cnt[S.popV[i]]); }
    uint32_t fg = f ? ACC_FG : dim ? WHITE_A(150) : WHITE_A(235); float ty = iy + (ih - text_line_height(26)) / 2, nw = n[0] ? text_width(n, 22, 500, 0) + 16 : 0; if (nw > w * 0.55f) nw = w * 0.55f;
    text_draw(lb, rtl ? px + w - 32 : px + 32, ty, 26, on ? 700 : 500, fg, 0, dim ? w - 64 - nw : w - 140, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
    if (n[0]) text_draw(n, rtl ? px + 32 : px + w - 32, ty + (dim ? 2 : 0), dim ? 22 : 24, 500, col_alpha(fg, dim ? 0.85f : 0.6f), 0, dim ? nw : 0, rtl ? ALIGN_LEFT : ALIGN_RIGHT);
    else if (on) icon_draw("check", rtl ? px + 26 : px + w - 26 - 28, iy + (ih - 28) / 2, 28, f ? ACC_FG : ACC3); }
}
/* OUSWISFLIX: a stream's card: its picture size big at its start (4K in gold), what it is on badges of their own colours
   (ready, Arabic, the platform, the picture, the sound, warnings: only what its words say), its name, its size and addon */
/* OUSWISFLIX: each addon its own colour, the same every time (from its name): where the stream is from, at a glance */
static uint32_t addon_col(const char *a) { static const uint32_t P[] = { RGB(0, 122, 122), RGB(112, 68, 176), RGB(186, 96, 18), RGB(168, 48, 110), RGB(58, 78, 182), RGB(104, 116, 26), RGB(128, 78, 48), RGB(18, 116, 158), RGB(150, 60, 60), RGB(80, 100, 120) };
  unsigned h = 2166136261u; for (const unsigned char *p = (const unsigned char *)a; *p; p++) h = (h ^ *p) * 16777619u; return P[h % (sizeof P / sizeof P[0])]; }
static int badges_of(const BestCard *c, const char *addon, int kind, Badge *b, int max, int row) { int n = 0;
  #define BADGE(txt, f, g, r) do { if (n < max) { snprintf(b[n].t, sizeof b[n].t, "%s", txt); b[n].fg = f; b[n].bg = g; b[n].ring = r; n++; } } while (0)
  if (addon && addon[0]) BADGE(addon, WHITE_A(255), addon_col(addon), 0); /* (the addon first) */
  if (row >= 0 && row < S.n && S.nalt[row] > 1) { /* OUSWISFLIX: the same file from more addons: each one's badge, and how many */
    for (int a = 1; a < S.nalt[row]; a++) { const char *an = S.alt[row][a]->addon; int dup = !strcmp(an, addon ? addon : ""); for (int z = 1; z < a && !dup; z++) dup = !strcmp(S.alt[row][z]->addon, an); if (!dup && an[0]) BADGE(an, WHITE_A(255), addon_col(an), 0); }
    char nn[12]; snprintf(nn, sizeof nn, "%d", S.nalt[row]); const char *k = S.nalt[row] == 2 ? "Available in {n} add-ons (sources, two)" : S.nalt[row] <= 10 ? "Available in {n} add-ons (sources)" : "Available in {n} add-ons (sources, 11+)"; /* (Arabic counts: two, up to ten, past ten) */
    const char *t = T1(k, "n", nn); char av[64]; if (!strncmp(t, "Available in {n}", 16) || strstr(t, "(sources")) t = T1("Available in {n} add-ons", "n", nn); snprintf(av, sizeof av, "%s", t); BADGE(av, WHITE_A(235), WHITE_A(18), WHITE_A(120)); }
  if (kind == R_BEST) BADGE(T("Best fit for this TV"), ACC_FG, ACC | 0xff000000u, 0); else if (kind == R_RESUME) BADGE(T("Resume last stream"), ACC_FG, ACC | 0xff000000u, 0);
  char w[96];
  if (c->cam) { snprintf(w, sizeof w, "\xe2\x9a\xa0 %s", TS("Camera recording")); BADGE(w, RGB(255, 120, 120), RGBA(170, 40, 40, 70), 0); }
  if (c->few) BADGE(TS("Few seeds"), RGB(255, 120, 120), RGBA(170, 40, 40, 70), 0);
  if (c->ready > 0) { snprintf(w, sizeof w, "\xe2\x9a\xa1 %s", TS("Ready")); BADGE(w, RGB(120, 230, 140), RGBA(40, 130, 70, 80), 0); }
  else if (c->ready < 0) { snprintf(w, sizeof w, "\xe2\x8f\xb3 %s", T("Not ready \xc2\xb7 a little slow to start")); BADGE(w, RGB(245, 205, 90), RGBA(150, 115, 20, 80), 0); }
  if (c->plat >= 0) { snprintf(w, sizeof w, "%s %s", c->plat == best_plat_n() - 1 ? "\xf0\x9f\x92\xbf" : "\xf0\x9f\x93\xba", best_plat_word(c->plat)); BADGE(w, WHITE_A(240), WHITE_A(18), WHITE_A(90)); }
  if (c->dub) { snprintf(w, sizeof w, "\xf0\x9f\x8e\x99\xef\xb8\x8f %s", TS("Arabic dub")); BADGE(w, WHITE_A(255), RGB(28, 120, 62), 0); }
  if (c->arsub) { snprintf(w, sizeof w, "\xf0\x9f\x92\xac %s", TS("Arabic subtitles")); BADGE(w, WHITE_A(255), RGB(32, 92, 178), 0); }
  if (c->dv) BADGE("Dolby Vision", RGB(245, 200, 100), RGBA(130, 95, 20, 80), 0);
  if (c->hdr) BADGE("HDR", RGB(245, 200, 100), RGBA(130, 95, 20, 80), 0);
  if (c->bit10) BADGE("10bit", RGB(245, 200, 100), RGBA(130, 95, 20, 80), 0);
  if (c->audio[0]) BADGE(c->audio, RGB(200, 175, 255), RGBA(95, 65, 175, 80), 0);
  #undef BADGE
  return n; }
static void draw_card(int i, float x0, float y, int f, float nx, int rtl) {
  const BestCard *c = S.card[i]; const Stream *s = S.items[i]; int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT; float x = x0 + nx, CH = S.itemH[i], ex = CH - SCARD_H; /* (ex: the badges' more lines) */
  if (f) { gfx_rrect(x, y, LW, CH, 22, acc_a(0.16f)); gfx_ring(x, y, LW, CH, 22, 3, ACC | 0xff000000u); } else { gfx_rrect(x, y, LW, CH, 22, WHITE_A(14)); gfx_ring(x, y, LW, CH, 22, 1, WHITE_A(20)); }
  /* the picture's size */
  float qx = rtl ? x + LW - 16 - QB_W : x + 16, qy = y + 14, qh = CH - 28; int gold = c && !strcmp(c->res, "4K");
  gfx_rrect(qx, qy, QB_W, qh, 16, gold ? RGBA(120, 92, 16, 230) : WHITE_A(20));
  const char *big = c && c->res[0] ? (!strcmp(c->res, "SD") ? T("SD (quality)") : c->res) : c && c->cam ? "CAM" : "\xe2\x80\x93";
  const char *sub = c && c->codec[0] ? c->codec : c && (c->hdr || c->dv) ? (c->dv ? "DV" : "HDR") : "";
  int bpx = 40; while (bpx > 26 && text_width(big, bpx, 700, 0) > QB_W - 14) bpx -= 2; /* (as big as fits: "1080p" whole) */ float bh = text_line_height(bpx), sh2 = sub[0] ? text_line_height(20) + 4 : 0, by = qy + (qh - bh - sh2) / 2;
  text_draw(big, qx + QB_W / 2, by, bpx, 700, gold ? RGB(255, 214, 102) : WHITE_A(250), 0, QB_W - 12, ALIGN_CENTER);
  if (sub[0]) text_draw(sub, qx + QB_W / 2, by + bh + 4, 20, 700, gold ? RGBA(255, 214, 102, 210) : WHITE_A(170), 0.5f, QB_W - 12, ALIGN_CENTER);
  /* badges, the name, the size and addon */
  float cw = LW - 16 - QB_W - 22 - 20, cx = rtl ? qx - 22 : qx + QB_W + 22, by2 = y + 16;
  if (c) { Badge b[32]; int nb = badges_of(c, s->addon, S.kind[i], b, 32, i); float bx = 0;
    for (int k = 0; k < nb; k++) { float tw = text_width(b[k].t, 22, 600, 0), w = tw + 28; if (w > cw) w = cw; if (bx > 0 && bx + w > cw) { bx = 0; by2 += 48; } /* (OUSWISFLIX: no room on this line: the next one, never left out) */
      float px = rtl ? cx - bx - w : cx + bx; gfx_rrect(px, by2, w, 38, 12, b[k].bg); if (b[k].ring) gfx_ring(px, by2, w, 38, 12, 1.5f, b[k].ring);
      text_draw(b[k].t, px + w / 2, by2 + (38 - text_line_height(22)) / 2, 22, 600, b[k].fg, 0, w - 16, ALIGN_CENTER); bx += w + 10; } }
  int lk = tpin_url_locked(s->url, s->p2p); /* (a torrent behind the lock: a small lock by its source) */
  text_draw(c && c->rel[0] ? c->rel : s->name, cx, y + ex + 16 + 38 + 10, 26, 700, WHITE_A(250), 0, cw, al);
  char meta[200] = ""; size_t m = 0;
  if (c && c->mb > 0) { char g[24]; if (c->mb >= 1024) snprintf(g, sizeof g, "%.1f", c->mb / 1024); else snprintf(g, sizeof g, "%.0f", c->mb); m += snprintf(meta + m, sizeof meta - m, "\xe2\x80\x8e%s %s", g, c->mb >= 1024 ? TS("GB") : TS("MB")); }
  if (c && c->debrid[0] && !c->p2p) m += snprintf(meta + m, sizeof meta - m, "%s%s", m ? "   " : "", best_debrid_word(c->debrid));
  if (c && c->p2p) m += snprintf(meta + m, sizeof meta - m, "%s%s", m ? "   " : "", T("Direct torrent"));
  float my = y + ex + 16 + 38 + 10 + 38, mw = text_draw(meta, cx, my, 22, 500, WHITE_A(170), 0, cw - (lk ? 34 : 0), al);
  if (lk) icon_draw("pf_lock", rtl ? cx - mw - 30 : cx + mw + 6, my + (text_line_height(22) - 24) / 2, 24, WHITE_A(170));
}
/* a row's way in: rows rise 22 px and fade in one after another (40 ms apart, 0.32 s each, the page's ease-out) when
   the sheet opens or the filter changes; a row an addon just sent fades and rises 12 px; closing, they sink a little
   with the sheet. Alpha and offset only: no extra layer */
static float row_in(int i, int vis, double now, float *dy) {
  float e = (float)((now - S.enterAt - 0.025 * (vis < 8 ? vis : 8)) / 0.24); e = e < 0 ? 0 : e > 1 ? 1 : e; e = 1 - (1 - e) * (1 - e) * (1 - e);
  float f = S.nwAt[i] > 0 && now - S.nwAt[i] < 0.3 ? (float)((now - S.nwAt[i]) / 0.3) : 1; f = 1 - (1 - f) * (1 - f) * (1 - f);
  float out = S.closing ? 1 - S.out.v : 0;
  *dy = (1 - e) * 14 + (1 - f) * 10 + out * 8; return e * f;
}
/* the details panel: the best row's accent plate grows into the panel and turns to the sheets' glass on the way; its
   words come in once it has room */
static void draw_info(float x0, int rtl) {
  const Stream *s = S.infoS; float k = S.infoK.v, e = clampf(k, 0, 1);
  float px = x0 + lerpf(S.infoFrom[0], S.infoTo[0], e), py = lerpf(S.infoFrom[1], S.infoTo[1], e), pw = lerpf(S.infoFrom[2], S.infoTo[2], e), ph = lerpf(S.infoFrom[3], S.infoTo[3], e);
  hit_shield(px, py, pw, ph);
  gfx_shadow(px, py + 14, pw, ph, 20, 46, BLACK_A((int)(120 * e)));
  sglass_draw(&S.pglass, px, py, pw, ph, 20);
  if (e < 1) gfx_rrect(px, py, pw, ph, 20, col_alpha(ACC, 1 - e)); /* (the row's accent, fading as it grows) */
  gfx_ring(px, py, pw, ph, 20, 1, WHITE_A((int)(31 * e)));
  float ca = clampf((k - 0.55f) / 0.45f, 0, 1); if (ca <= 0.001f) return;
  int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT; float w = S.infoW, tx = rtl ? px + pw - INFO_PAD : px + INFO_PAD;
  gfx_clip_push(px + 4, py + 4, pw - 8, ph - 8); gfx_opacity_push(ca); gfx_offset_push(0, (1 - ca) * 8 - S.infoY.v);
  float y = py + INFO_PAD; char sub[320]; info_sub(s, sub, sizeof sub);
  text_draw(info_title(), tx, y, 30, 700, WHITE_A(255), -0.2f, w, al); y += text_line_height(30) + 8;
  y += text_draw_wrapped(sub, tx, y + (32 - text_line_height(24)) / 2, w, 3, 24, 600, ACC3, 0, al, 32) * 32.0f;
  for (int i = 0; i < 3; i++) { const char *t = info_text(s, i); if (!t[0]) continue; y += 26;
    char lb[64]; snprintf(lb, sizeof lb, "%s", T(INFO_LBL[i])); text_upper(lb, sizeof lb);
    text_draw(lb, tx, y, 21, 800, WHITE_A(166), 1.4f, w, al); y += text_line_height(21) + 6;
    y += text_draw_wrapped(t, tx, y + (36 - text_line_height(26)) / 2, w, 80, 26, 400, WHITE_A(230), 0, al, 36) * 36.0f; }
  gfx_offset_pop(); gfx_opacity_pop(); gfx_clip_pop();
  /* more below: a soft hint of it at the bottom edge */
  float mx = S.infoH - (S.infoTo[3] - 2 * INFO_PAD);
  if (mx > 1 && S.infoY.v < mx - 1) { gfx_opacity_push(ca); gfx_clip_push(px, py + ph - 56, pw, 56); gfx_rrect_v(px, py + ph - 76, pw, 76, 20, BLACK_A(0), BLACK_A(90)); gfx_clip_pop(); gfx_opacity_pop(); }
}
static void draw(void) {
  float a = S.closing ? S.out.v : S.open ? S.op.v : 0; if (a <= 0.001f) return;
  layout(); /* (the rows' words are made there; normally the tick already did) */
  int rtl = app_rtl(); float sx = sheet_x(), dx = S.x.v * (rtl ? -1 : 1);
  gfx_opacity_push(a); gfx_offset_push(dx, 0);
  if (S.open) { hit_act(0, 0, SB_W, SB_H, outside_act, 0, 0); hit_shield(sx, 0, SW, SB_H); }
  /* the sheet: soft leading corners (the far ones are off the screen), its shadow, the glass */
  float bx = rtl ? sx - 40 : sx, bw = SW + 40;
  if (S.glass.ok && S.glass.a.v >= 0.999f) gfx_shadow_under(rtl ? bx + 24 : bx - 24, 0, bw, SB_H, 32, 70, BLACK_A(128), bx, 0, bw, SB_H, 32); else gfx_shadow(rtl ? bx + 24 : bx - 24, 0, bw, SB_H, 32, 70, BLACK_A(128)); /* (the sheet opaque: none under it) */
  sglass_draw(&S.glass, bx, 0, bw, SB_H, 32);
  if (S.open && !S.closing && a >= 0.999f && fabsf(dx) < 0.01f && S.glass.ok && S.glass.a.v >= 0.999f) app_occluder(bx + 24, 0, bw - 48, SB_H); /* still and opaque */
  gfx_clip_push(rtl ? sx + SW - 1 : sx, 1, 1, SB_H - 2); gfx_ring(bx, 0, bw, SB_H, 32, 1, WHITE_A(18)); gfx_clip_pop(); /* its inner edge */
  float x0 = sx + PADX, lx = rtl ? x0 + LW : x0; int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float y = 52; char hl[160]; { int na = 0; for (int g = 0; g < S.ng; g++) if (S.groups[g].n && !S.groups[g].resume) na++; char n1[16], n2[16]; snprintf(n1, sizeof n1, "%d", count()); snprintf(n2, sizeof n2, "%d", na); /* OUSWISFLIX: "Streams · 214 from 12 add-ons" */
    if (S.addonName[0]) { int an = 0; for (int g = 0; g < S.ng; g++) if (!S.groups[g].resume && !strcmp(S.groups[g].name, S.addonName)) an += S.groups[g].n; snprintf(n1, sizeof n1, "%d", an); snprintf(hl, sizeof hl, "%s", T2("Streams \xc2\xb7 {a} \xc2\xb7 {n}", "a", S.addonName, "n", n1)); } /* (OUSWISFLIX: the addon chosen, by its name) */
    else if (count()) snprintf(hl, sizeof hl, "%s", T2("Streams \xc2\xb7 {n} from {a} add-ons", "n", n1, "a", n2)); else snprintf(hl, sizeof hl, "%s", T("Streams")); }
  float hw = text_draw(hl, lx, y + (30 - text_line_height(24)) / 2, 24, 600, WHITE_A(184), 0, 0, al);
  if (S.spA.v > 0.001f) { gfx_opacity_push(S.spA.v); spinner(rtl ? lx - hw - 14 - 10 : lx + hw + 14 + 10, y + 15 + 1); gfx_opacity_pop(); }
  if (S.leftA.v > 0.001f && S.left[0]) { /* beside the spinner, quietly: how many addons are still to answer */
    float tx = rtl ? lx - hw - 14 - 20 - 12 : lx + hw + 14 + 20 + 12, ty = y + 15 + 1 - text_line_height(20) / 2.0f, ke = (float)((app_now() - S.leftAt) / 0.28); if (ke > 1) ke = 1; ke = ease_apply(EASE_CSS_EASE, ke);
    gfx_opacity_push(S.leftA.v); if (ke < 1 && S.leftOld[0]) { gfx_opacity_push(1 - ke); text_draw(S.leftOld, tx, ty - 6 * ke, 20, 500, WHITE_A(150), 0.1f, 0, al); gfx_opacity_pop(); }
    gfx_opacity_push(ke); text_draw(S.left, tx, ty + 6 * (1 - ke), 20, 500, WHITE_A(150), 0.1f, 0, al); gfx_opacity_pop(); gfx_opacity_pop(); }
  y += 30 + 6; draw_sort_btn(x0, y - 8, rtl); text_draw(S.title, lx, y + (44 - text_line_height(36)) / 2, 36, 700, WHITE_A(255), -0.4f, LW - sortBW - 24, al); y += 44; /* (OUSWISFLIX: "Sort by" on its line, at the far side) */
  if (S.ep[0]) { y += 4; float ew = text_draw(S.ep, lx, y, 24, 500, WHITE_A(199), 0, LW - 300, al);
    if (is_ep_list()) { Item it = ep_item(); int on = lib_is_marked_watched(&it), f = S.zone == 2; const char *lb = T(on ? "Watched" : "Mark as watched"); /* its Watched pill */
      float th = text_line_height(24), h = 40, w = 36 + 10 + text_width(lb, 21, 600, 0) + 22, px = rtl ? lx - ew - 20 - w : lx + ew + 20, py = y + th / 2 - h / 2, nx = f ? nudge_x(&S.nudge) : 0;
      hit_add(px, py, w, h, NULL, ep_act, 0, 0); gfx_offset_push(nx, 0);
      if (f) { gfx_rrect(px, py, w, h, h / 2, ACC | 0xff000000u);  } else { gfx_rrect(px, py, w, h, h / 2, on ? acc_a(0.4f) : WHITE_A(20)); gfx_ring(px, py, w, h, h / 2, 1, WHITE_A(46)); }
      uint32_t fg = f ? ACC_FG : WHITE_A(240); icon_draw(on ? "check" : "eye", rtl ? px + w - 14 - 24 : px + 14, py + 8, 24, fg); text_draw(lb, rtl ? px + w - 46 : px + 46, py + (h - text_line_height(21)) / 2, 21, 600, fg, 0, 0, al);
      gfx_offset_pop(); } }
  draw_chip_row(x0, CHIPS_Y, rtl); /* OUSWISFLIX: the filters */
  /* the list */
  gfx_clip_push(x0 - 16, CLIP_Y, LW + 32, SB_H - CLIP_Y); gfx_offset_push(0, CLIP_Y + LIST_PAD + S.listY.v); /* (room at the sides for a held row's line too) */
  if (S.msgA.v > 0.001f && !S.n) { const char *m = S.filt != F_ALL && count() ? T("No streams with this filter") : emptyNote[0] ? emptyNote : T("No streams found."); text_draw(m, rtl ? lx - 22 : lx + 22, 28 + 8 * (1 - S.msgA.v), 26, 400, WHITE_A((int)(199 * S.msgA.v)), 0, LW - 44, al); }
  if (S.phA.v > 0.001f) { gfx_opacity_push(S.phA.v); /* rows on their way: an addon's header and rows laid out as the real ones (their plates, a
       name line and two lines of words in the waiting look), fading down the list */
    float yy = 0, rh = SCARD_H; static const float NW[4] = { 0.36f, 0.5f, 0.42f, 0.3f }, DW[4] = { 0.78f, 0.64f, 0.72f, 0.7f };
    ph_text(rtl ? lx - 22 : lx + 22, yy + 26, 170, 1, 24, text_line_height(24), al); yy += head_h();
    for (int i = 0; i < 4 && yy < SB_H - CLIP_Y; i++) { gfx_opacity_push(1 - 0.22f * i);
      gfx_rrect(x0, yy, LW, rh, 18, WHITE_A(14)); float tx = rtl ? lx - 24 : x0 + 24;
      ph_text(tx, yy + 18, (LW - 48) * NW[i], 1, NM_PX, NM_LH, al); ph_text(tx, yy + 18 + NM_LH + 8, (LW - 48) * DW[i], 2, DS_PX, DS_LH, al);
      gfx_opacity_pop(); yy += rh + 8; } gfx_opacity_pop(); }
  float top = -S.listY.v - 10, bot = -S.listY.v + SB_H - CLIP_Y; double now = app_now();
  /* the highlight under the focus, then the rows */
  int vis0 = -1; for (int i = 0; i < S.n; i++) if (S.itemY[i] + S.itemH[i] >= top) { vis0 = i; break; } /* the stagger counts from the first row in view */
  for (int i = 0; i < S.n; i++) { float iy = S.itemY[i], ih = S.itemH[i]; if (iy > bot) break; if (iy + ih < top) continue;
    float rdy, fa = row_in(i, i - vis0, now, &rdy);
    if (fa < 1) gfx_opacity_push(fa); if (rdy > 0.01f) gfx_offset_push(0, rdy);
    int f = S.zone == 0 && i == S.idx && !S.pop; float nx = f ? nudge_x(&S.nudge) : 0, ny = f ? nudge_y(&S.nudge) : 0;
    hit_add(x0, iy, LW, ih, item_focus, item_act, i, 0);
    if (f && S.infoK.v > 0.001f) gfx_opacity_push(1 - S.infoK.v);
    draw_card(i, x0, iy + ny, f, nx, rtl); /* OUSWISFLIX: the stream as a card */
    if (f && S.infoK.v > 0.001f) gfx_opacity_pop();
    if (S.kind[i] != R_PLAIN && f) { float ha = (float)((now - S.restAt - 3) / 0.4); ha = ha < 0 ? 0 : ha > 1 ? 1 : ha; /* resting on it 3 s: how to see all of it, faint */
      if (S.holding || S.info) ha = 0;
      if (ha > 0) key_hint(rtl ? x0 + 24 + nx : x0 + LW - 24 + nx, iy + ih - 30 + ny, K_OK, T("Hold for details"), col_alpha(WHITE_A(255), 0.8f * ha), !rtl); /* the remote's OK, then what holding it does */
      float hk = S.holding ? app_hold_k(S.holdAt) : 0; if (hk > 0) hold_trace_draw(x0 + nx, iy + ny, LW, ih, 22, ease_apply(EASE_IN_OUT, hk)); }
    if (rdy > 0.01f) gfx_offset_pop(); if (fa < 1) gfx_opacity_pop(); }
  gfx_offset_pop(); gfx_clip_pop();
  if (S.infoK.v > 0.001f && S.infoS) draw_info(x0, rtl);
  draw_pop(rtl); /* OUSWISFLIX: the sort's or the platforms' list, over everything */
  gfx_offset_pop(); gfx_opacity_pop();
}
/* movie streams minimised (opened, then closed with Left/Back): hint how to bring them back */
