/* OUSWISFLIX: «البث المباشر», the Live TV section (the user's own Xtream account, core/xtream.c).
   - The section's page: three big cards (Channels, Films, Series, each with its count), the account's facts under them
     (its name, the days left, the devices, the last update), then the channels watched lately.
   - Channels: the categories on the reading side (Favourites, Recent, then the account's, each with its count), the
     channels in the middle (number, logo, what is on and how far along), the focused channel playing in a window on
     the far side with what is on now, its time, its story and what comes next. OK: full screen (Up / Down there switch
     channels); held: a favourite; the number keys: a channel by its number; the yellow key: the last channel.
   - The guide: every channel of the category against the clock. Search: the app's own (it finds channels too).
   - Films and Series: Home's page with a row per category (the account's own addon answers them). */
#include "screens/xlive.h"
#include "core/xtream.h"
#include "core/xtguide.h"
#include "core/app.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/live.h"
#include "core/store.h"
#include "screens/livepeek.h"
#include "screens/settings.h"
#include "screens/player.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/sound.h"
#include "core/anim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <ctype.h>
#include <strings.h>
#include "platform/plat.h"

enum { M_HUB, M_CH, M_GUIDE };
#define MAXL 4000
static struct {
  int mode, hubRow, hubCol, recCol;
  int zone, catIdx, chIdx, hdrIdx; /* zone 0 the category's title, 1 channels, 2 the header's buttons, 3 the chosen channel's buttons */
  int btnIdx, panOn, panIdx; float panOff; /* (OUSWISFLIX, Majid: «تشغيل فوري» / «أضف للمفضلة»; the categories' list) */
  int list[MAXL], nlist; char listCat[24]; unsigned listGen; short bak[MAXL]; /* (the same name again: its backup number, 0 the first) */
  float catOff, chOff; Tween catY, chY, focK;
  int okPending; double okAt;
  char digits[8]; double digitsAt;
  int pinOn; char pin[9]; int pinCat; double pinBad;
  int gRow, gCol; float gOff; /* the guide */
  double enterAt;
} X;
extern void board_home_set_type(const char *t);
static void sx(const char *s, char *out, size_t cap) { /* the digits in Arabic-Indic for Arabic */
  if (!app_rtl()) { snprintf(out, cap, "%s", s); return; } size_t o = 0;
  for (const char *p = s; *p && o + 3 < cap; p++) { if (*p >= '0' && *p <= '9') { out[o++] = (char)0xd9; out[o++] = (char)(0xa0 + (*p - '0')); } else out[o++] = *p; } out[o] = 0; }
static void numx(long n, char *out, size_t cap) { /* a count with its thousands, "1,248" */
  char t[32]; snprintf(t, sizeof t, "%ld", n); char g[40]; size_t L = strlen(t), o = 0; for (size_t i = 0; i < L; i++) { g[o++] = t[i]; if ((L - i - 1) % 3 == 0 && i + 1 < L) g[o++] = ','; } g[o] = 0;
  if (app_rtl()) { char r[64]; size_t q = 0; for (size_t i = 0; g[i] && q + 3 < sizeof r; i++) { if (g[i] == ',') { r[q++] = (char)0xd8; r[q++] = (char)0x8c; } /* (Majid: «٥٧،٠١٨», the Arabic comma: «٬٠» read as «:») */ else { r[q++] = (char)0xd9; r[q++] = (char)(0xa0 + (g[i] - '0')); } } r[q] = 0; snprintf(out, cap, "%s", r); } else snprintf(out, cap, "%s", g); }
static void hm(time_t t, char *out, size_t cap) { struct tm tm; localtime_r(&t, &tm); int h = tm.tm_hour % 12; if (!h) h = 12; char a[24];
  if (app_rtl()) { snprintf(a, sizeof a, "%d:%02d", h, tm.tm_min); char d[40]; sx(a, d, sizeof d); snprintf(out, cap, "%s %s", d, tm.tm_hour < 12 ? "\xd8\xb5" : "\xd9\x85"); } /* ص / م */
  else snprintf(out, cap, "%d:%02d %s", h, tm.tm_min, tm.tm_hour < 12 ? "AM" : "PM"); }
static int rtl(void) { return app_rtl(); }
static float RX(float x, float w) { return rtl() ? SB_W - x - w : x; } /* a box laid out from the reading start */
static const uint32_t TONES[8] = { 0xff1e8e3e, 0xff1a66d6, 0xff6b21c8, 0xffd32f2f, 0xff00838f, 0xfff57c00, 0xff37474f, 0xff283593 };
static void initials(const char *name, char *out, size_t cap) { /* a channel without a logo: its first letter, and its number when its second word is one ("رياضة ٢" → "ر٢") */
  const unsigned char *p = (const unsigned char *)name; while (*p == ' ') p++; size_t o = 0; out[0] = 0; if (!*p) return;
  int n = *p < 0x80 ? 1 : *p < 0xe0 ? 2 : *p < 0xf0 ? 3 : 4; memcpy(out, p, (size_t)n); o = (size_t)n; out[o] = 0;
  const char *sp = strchr((const char *)p, ' '); if (!sp) return; while (*sp == ' ') sp++;
  int digits = 1; size_t k = 0; for (const unsigned char *q = (const unsigned char *)sp; *q && *q != ' '; q++, k++) { if (*q >= '0' && *q <= '9') continue; if (*q == 0xd9 && q[1] >= 0xa0 && q[1] <= 0xa9) { q++; continue; } digits = 0; break; }
  if (digits && k && k < 6) { char w[16]; size_t m = strcspn(sp, " "); if (m >= sizeof w) m = sizeof w - 1; memcpy(w, sp, m); w[m] = 0; char d[32]; sx(w, d, sizeof d); snprintf(out + o, cap - o, "%s", d); } }
static void logo_box(const XtCh *c, float x, float y, float s, float r, float a) {
  uint32_t tone = TONES[(unsigned)c->sid % 8]; float asp = 0; GLuint t = c->icon[0] ? img_get(c->icon, (int)s, (int)s, &asp) : 0;
  if (t && asp > 0) { gfx_rrect(x, y, s, s, r, RGBA(255, 255, 255, (int)(235 * a))); float m = s * 0.12f, bw = s - 2 * m, bh = bw; float lw = asp >= 1 ? bw : bh * asp, lh = asp >= 1 ? bw / asp : bh; gfx_image(t, x + (s - lw) / 2, y + (s - lh) / 2, lw, lh, 0, WHITE_A((int)(255 * a)), 0, 0, 1, 1); return; }
  gfx_rrect(x, y, s, s, r, (tone & 0xffffff) | ((uint32_t)(255 * a) << 24)); char in[24]; initials(c->name, in, sizeof in); text_draw(in, x + s / 2, y + s / 2 - text_line_height((int)(s * 0.3f)) / 2.0f, (int)(s * 0.3f), 800, WHITE_A((int)(255 * a)), 0, s - 8, ALIGN_CENTER); }

/* ---- a channel's name as shown (OUSWISFLIX, Majid: the whole name): the country's prefix off ("AR | ", "KSA: ",
   "|AR|", "[UK]"), 8K / 4K out of it to their badge (*q 8 or 4, 0 none) ---- */
static int cc_code(const char *w, size_t n) {
  static const char *const CC[] = { "AR", "ARA", "ARB", "KSA", "SA", "UAE", "AE", "EG", "QA", "KW", "BH", "OM", "JO", "LB", "SY", "IQ", "MA", "DZ", "TN", "LY", "SD", "YE", "PS",
    "UK", "GB", "US", "USA", "CA", "FR", "DE", "IT", "ES", "PT", "NL", "BE", "TR", "IN", "PK", "IR", "AF", "RU", "BR", "MX", "AU", "EN", "EU", "AFR", "ASIA", "LAT" };
  for (size_t i = 0; i < sizeof CC / sizeof CC[0]; i++) if (strlen(CC[i]) == n && !strncasecmp(w, CC[i], n)) return 1; return 0; }
static int deco(char c) { return c == '#' || c == '*' || c == '=' || c == '~' || c == '_' || c == '|' || c == ':' || c == '-' || c == '[' || c == ']' || c == '(' || c == ')'; }
static int res_word(const char *a, size_t n) { /* UHD, 3840P, 2160P, 4320P: what the badge says already */
  static const char *const W[] = { "UHD", "3840P", "2160P", "4320P" }; for (size_t i = 0; i < sizeof W / sizeof W[0]; i++) if (strlen(W[i]) == n && !strncasecmp(a, W[i], n)) return 1; return 0; }
static void ch_name_pass(const char *p, char *out, size_t cap, int *q, int dropRes) {
  size_t o = 0; const char *w = p; if (q) *q = 0;
  while (*w) { while (*w == ' ') w++; if (!*w) break; const char *e = w; while (*e && *e != ' ') e++;
    const char *a = w, *b = e; while (a < b && deco(*a)) a++; while (b > a && deco(b[-1])) b--;
    int k = (b - a == 2 && (a[0] == '8' || a[0] == '4') && (a[1] == 'K' || a[1] == 'k')) ? a[0] - '0' : 0;
    if (k) { if (q && k > *q) *q = k; } /* (8K / 4K: to the badge) */
    else if (a == b) { } /* (a word of «#» only: off) */
    else if (dropRes && res_word(a, (size_t)(b - a))) { }
    else { if (o && o + 1 < cap) out[o++] = ' '; for (const char *c = a; c < b && o + 1 < cap; c++) out[o++] = *c; } /* (the word without the marks around it) */
    w = e; }
  out[o] = 0; while (o && (out[o - 1] == ' ' || deco(out[o - 1]))) out[--o] = 0; }
static void ch_name(const char *in, char *out, size_t cap, int *q) {
  if (q) *q = 0; out[0] = 0; if (!in) return; const char *p = in;
  for (;;) { /* the prefixes: a country's code before | : - ] */
    while (*p == ' ' || *p == '|' || *p == '[' || *p == '(' || *p == '-' || *p == ':' || *p == '#' || *p == '*') p++;
    size_t n = 0; while (isalpha((unsigned char)p[n])) n++; const char *a = p + n; while (*a == ' ') a++;
    if (n >= 2 && n <= 4 && cc_code(p, n) && (*a == '|' || *a == ':' || *a == ']' || *a == ')' || *a == '-')) { p = a + 1; continue; }
    break; }
  int qq = 0; ch_name_pass(p, out, cap, &qq, 0); /* (Majid: UHD / 3840P off only beside a 4K / 8K badge, the name never empty) */
  if (qq) { char t[256]; ch_name_pass(p, t, sizeof t, NULL, 1); if (t[0]) snprintf(out, cap, "%s", t); }
  if (q) *q = qq; if (!out[0]) snprintf(out, cap, "%s", in); }
static const char *cat_name(const char *in) { static char o[2][160]; static int w; w ^= 1; int q = 0; ch_name(in, o[w], sizeof o[w], &q); if (q) { size_t L = strlen(o[w]); snprintf(o[w] + L, sizeof o[w] - L, " %dK", q); } return o[w]; }

/* ---- the channels' list for a category ---- */
static const char *cat_id_at(int i, const char **name, int *count, int *locked) {
  static char nm[96]; if (locked) *locked = 0;
  if (i == 0) { if (name) *name = T("Favorites"); if (count) *count = xt_nfav(); return "__fav"; }
  if (i == 1) { if (name) *name = T("Recently watched"); if (count) *count = xt_nrecent(); return "__rec"; }
  const XtCat *c = xt_cat(XT_LIVE, i - 2); if (!c) return NULL; snprintf(nm, sizeof nm, "%s", c->name); if (name) *name = nm; if (count) *count = c->n; if (locked) *locked = xt_cat_locked(XT_LIVE, c->id); return c->id; }
static int ncats(void) { return 2 + xt_ncat(XT_LIVE); }
static void list_make(void) {
  const char *cid = cat_id_at(X.catIdx, NULL, NULL, NULL); if (!cid) cid = "";
  if (!strcmp(X.listCat, cid) && X.listGen == xt_gen()) return;
  int keepSid = X.nlist && X.chIdx < X.nlist && !strcmp(X.listCat, cid) ? xt_ch(X.list[X.chIdx])->sid : 0;
  snprintf(X.listCat, sizeof X.listCat, "%s", cid); X.listGen = xt_gen();
  int lk = X.catIdx >= 2 && xt_cat_locked(XT_LIVE, cid); X.nlist = lk ? 0 : xt_ch_in_cat(cid, X.list, MAXL);
  { /* every channel stays (OUSWISFLIX, Majid: never one hidden): the same name again is a backup, numbered */
    static unsigned long long seen[8192]; static short cnt[8192]; memset(seen, 0, sizeof seen); int nb = 0;
    for (int i = 0; i < X.nlist; i++) { char nm[256]; ch_name(xt_ch(X.list[i])->name, nm, sizeof nm, NULL); unsigned long long h = 1469598103934665603ULL; for (const char *c = nm; *c; c++) { h ^= (unsigned char)tolower((unsigned char)*c); h *= 1099511628211ULL; } if (!h) h = 1;
      unsigned at = (unsigned)(h & 8191), tries = 0; while (seen[at] && seen[at] != h && tries++ < 8192) at = (at + 1) & 8191;
      if (seen[at] == h) { X.bak[i] = (short)(++cnt[at]); nb++; } else { if (!seen[at]) { seen[at] = h; cnt[at] = 0; } X.bak[i] = 0; } }
    int cc = -1; cat_id_at(X.catIdx, NULL, &cc, NULL); fprintf(stderr, "[xlive] list: %s %d of %d, %d backups\n", cid, X.nlist, lk ? 0 : cc, nb); }
  X.chIdx = 0; if (keepSid) for (int i = 0; i < X.nlist; i++) if (xt_ch(X.list[i])->sid == keepSid) X.chIdx = i; }
static const XtCh *cur_ch(void) { return X.chIdx >= 0 && X.chIdx < X.nlist ? xt_ch(X.list[X.chIdx]) : NULL; }

/* ---- playing ---- */
static int lastSid, prevSid;
static void play_list(const int *idx, int n, int at) {
  if (at < 0 || at >= n) return; static LiveCh lc[MAXL]; static const LiveCh *ptr[MAXL]; if (n > MAXL) n = MAXL;
  for (int i = 0; i < n; i++) { xt_ch_livech(xt_ch(idx[i]), &lc[i]); ptr[i] = &lc[i]; }
  const XtCh *c = xt_ch(idx[at]); if (c->sid != lastSid) { prevSid = lastSid; lastSid = c->sid; } xt_recent_add(c->sid);
  sound_play(SND_PLAY); fprintf(stderr, "[xlive] a channel full screen (%d in its line-up)\n", n); live_start_list(ptr, n, at, 0); }
void xlive_play_sid(int sid, int zap) {
  int i = xt_ch_by_sid(sid); if (i < 0) return; const XtCh *c = xt_ch(i);
  if (zap) { int all[MAXL]; int n = xt_ch_in_cat(c->cat, all, MAXL), at = 0; for (int q = 0; q < n; q++) if (all[q] == i) at = q; if (c->sid != lastSid) { prevSid = lastSid; lastSid = c->sid; } xt_recent_add(c->sid);
    static LiveCh lc[MAXL]; static const LiveCh *ptr[MAXL]; for (int q = 0; q < n; q++) { xt_ch_livech(xt_ch(all[q]), &lc[q]); ptr[q] = &lc[q]; } live_start_list(ptr, n, at, 1); return; }
  int one[1] = { i }; if (X.mode == M_CH && X.nlist) { for (int q = 0; q < X.nlist; q++) if (X.list[q] == i) { play_list(X.list, X.nlist, q); return; } } play_list(one, 1, 0); }
int xlive_last_sid(void) { return prevSid; }
void xlive_note_playing(int sid) { if (sid && sid != lastSid) { prevSid = lastSid; lastSid = sid; } }

/* ---- keys ---- */
static void to_channels(void) { X.mode = M_CH; X.zone = 1; X.catIdx = xt_nfav() ? 0 : 2; if (X.catIdx >= ncats()) X.catIdx = 0; X.listCat[0] = 0; list_make(); sound_play(SND_TAB); }
static void open_board(int kind) { board_home_set_type(kind == XT_SER ? "xtseries" : "xtmovie"); app_go(SCR_HOME, NULL, 0); }
static void ask_pin(int cat) { if (!xt_pin_set()) { toast(T("Set a code for the adult categories in Settings \xe2\x80\xba Live TV"), 3000, NULL); return; } X.pinOn = 1; X.pin[0] = 0; X.pinCat = cat; X.pinBad = 0; }
static void open_digits(void) {
  int num = atoi(X.digits); X.digits[0] = 0; if (num <= 0) { if (prevSid) xlive_play_sid(prevSid, player_open()); return; } /* (0 alone: the last channel) */
  int i = xt_ch_by_num(num); if (i < 0) { toast(T("No channel with that number"), 1800, NULL); return; } xlive_play_sid(xt_ch(i)->sid, player_open()); }
static void text_in(const char *t) {
  if (X.pinOn) { for (const char *p = t; *p; p++) if (*p >= '0' && *p <= '9' && strlen(X.pin) < 8) { size_t n = strlen(X.pin); X.pin[n] = *p; X.pin[n + 1] = 0; } else if (*p == '\b' && X.pin[0]) X.pin[strlen(X.pin) - 1] = 0; return; }
  if (X.mode == M_HUB && !xt_ready()) return;
  for (const char *p = t; *p; p++) if (*p >= '0' && *p <= '9' && strlen(X.digits) < 5) { size_t n = strlen(X.digits); X.digits[n] = *p; X.digits[n + 1] = 0; X.digitsAt = app_now(); } }
static int gvis(const XtEpg *e, int q, time_t *a, time_t *b) { /* (Majid: two programmes at once: never drawn over each other) */
  time_t prevEnd = 0; for (int i = 0; i <= q; i++) { const XtProg *p = &e->p[i]; time_t st = p->st, en = p->en; if (st < prevEnd) st = prevEnd;
    if (i + 1 < e->n && e->p[i + 1].st > st && e->p[i + 1].st < en) en = e->p[i + 1].st; int ok = en > st; if (ok) prevEnd = en;
    if (i == q) { if (a) *a = st; if (b) *b = en; return ok; } } return 0; }
static int gfirst(int row) { /* the programme on now (else the first to come) of that row */
  if (row < 0 || row >= X.nlist) return 0; const XtEpg *e = xt_epg(xt_ch(X.list[row])->sid); if (!e || e->state != 1) return 0; time_t now = time(NULL), a, b;
  for (int q = 0; q < e->n; q++) if (gvis(e, q, &a, &b) && b > now) return q; return 0; }
static void cat_pick(int i) { /* a category from the list: locked, its code first */
  if (i < 0 || i >= ncats()) return; X.catIdx = i; list_make(); int lk = 0; cat_id_at(i, NULL, NULL, &lk);
  fprintf(stderr, "[xlive] category: %d (%d channels)\n", i, X.nlist); if (lk) { X.zone = 0; ask_pin(i); return; } X.zone = X.nlist ? 1 : 0; sound_play(SND_TAB); }
static int key(int k) {
  if (X.pinOn) { if (k == K_BACK) { X.pinOn = 0; return 1; }
    if (k == K_OK) { if (xt_pin_ok(X.pin)) { X.pinOn = 0; X.listCat[0] = 0; list_make(); toast(T("Adult categories open until the app closes"), 2200, NULL); } else { X.pinBad = app_now(); X.pin[0] = 0; } return 1; }
    return 1; }
  if (k == K_YELLOW || k == K_LAST) { if (prevSid) xlive_play_sid(prevSid, 0); return 1; }
  if (!xt_has()) { if (k == K_OK) { settings_open_live(); return 1; } if (k == K_UP) { topnav_focus(); return 1; } return k != K_BACK ? 1 : 0; }
  if (X.mode == M_HUB) {
    if (k == K_UP) { topnav_focus(); return 1; }
    if (k == K_DOWN) return 1;
    if (k == K_LEFT || k == K_RIGHT) { int d = k == K_RIGHT ? 1 : -1; int c = X.hubCol + d; if (c >= 0 && c < 3) { X.hubCol = c; sound_focus(); } return 1; }
    if (k == K_OK) { if (X.hubCol == 0) to_channels(); else open_board(X.hubCol == 1 ? XT_VOD : XT_SER); return 1; }
    return 0; }
  if (X.mode == M_GUIDE) {
    if (k == K_BACK) { X.mode = M_CH; X.zone = 2; return 1; }
    if (k == K_UP) { if (X.gRow > 0) { X.gRow--; X.gCol = gfirst(X.gRow); sound_focus(); } return 1; }
    if (k == K_DOWN) { if (X.gRow + 1 < X.nlist) { X.gRow++; X.gCol = gfirst(X.gRow); sound_focus(); } return 1; }
    if (k == K_LEFT || k == K_RIGHT) { int d = k == K_RIGHT ? 1 : -1; const XtEpg *e = X.gRow < X.nlist ? xt_epg(xt_ch(X.list[X.gRow])->sid) : NULL; int n = e && e->state == 1 ? e->n : 1; int c = X.gCol + d; while (e && e->state == 1 && c >= 0 && c < n && !gvis(e, c, NULL, NULL)) c += d; if (c >= 0 && c < n) { X.gCol = c; sound_focus(); } return 1; } /* (past a programme under another) */
    if (k == K_OK) { if (X.gRow < X.nlist) play_list(X.list, X.nlist, X.gRow); return 1; }
    return 1; }
  /* the channels */
  if (X.panOn) { /* the categories' list (OK on the category's title) */
    if (k == K_BACK) { X.panOn = 0; sound_focus(); return 1; }
    if (k == K_UP || k == K_DOWN) { int c = X.panIdx + (k == K_DOWN ? 1 : -1); if (c >= 0 && c < ncats()) { X.panIdx = c; sound_focus(); } return 1; }
    if (k == K_OK) { X.panOn = 0; cat_pick(X.panIdx); return 1; }
    return 1; }
  if (k == K_BACK) { if (X.zone != 1) { X.zone = 1; return 1; } X.mode = M_HUB; return 1; }
  if (X.zone == 2) { /* the header's buttons: the guide, search */
    if (k == K_DOWN) { X.zone = 0; sound_focus(); return 1; }
    if (k == K_LEFT || k == K_RIGHT) { int c = X.hdrIdx + (k == K_RIGHT ? -1 : 1); if (c >= 0 && c < 2) { X.hdrIdx = c; sound_focus(); } return 1; } /* (they read from the far side) */
    if (k == K_OK) { if (X.hdrIdx == 0) { X.mode = M_GUIDE; X.gRow = X.chIdx; X.gCol = gfirst(X.chIdx); fprintf(stderr, "[xlive] the TV guide opened (%d channels)\n", X.nlist); } else app_go(SCR_SEARCH, NULL, 0); sound_play(SND_TAB); return 1; }
    if (k == K_UP) { topnav_focus(); return 1; }
    return 1; }
  if (X.zone == 0) { /* the category's title over the list: Left / Right the one before / after, OK all of them */
    if (k == K_UP) { X.zone = 2; sound_focus(); return 1; }
    if (k == K_DOWN) { if (X.nlist) { X.zone = 1; sound_focus(); } return 1; }
    if (k == K_LEFT || k == K_RIGHT) { int c = X.catIdx + (k == K_RIGHT ? 1 : -1); if (c >= 0 && c < ncats()) { X.catIdx = c; list_make(); sound_focus(); fprintf(stderr, "[xlive] category: %d (%d channels)\n", c, X.nlist); } return 1; }
    if (k == K_OK) { int lk = 0; cat_id_at(X.catIdx, NULL, NULL, &lk); if (lk) ask_pin(X.catIdx); else { X.panOn = 1; X.panIdx = X.catIdx; sound_play(SND_TAB); fprintf(stderr, "[xlive] the categories opened (%d)\n", ncats()); } return 1; }
    return 1; }
  if (X.zone == 3) { /* the chosen channel's buttons: play, favourite */
    if (k == K_LEFT) { X.zone = 1; sound_focus(); return 1; }
    if (k == K_UP || k == K_DOWN) { int c = X.btnIdx + (k == K_DOWN ? 1 : -1); if (c >= 0 && c < 2) { X.btnIdx = c; sound_focus(); } return 1; }
    if (k == K_OK) { const XtCh *c = cur_ch(); if (!c) return 1; if (X.btnIdx == 0) play_list(X.list, X.nlist, X.chIdx);
      else { int on = !xt_fav(c->sid); xt_fav_set(c->sid, on); sound_play(SND_TOGGLE); fprintf(stderr, "[xlive] favourite %s\n", on ? "on" : "off"); toast(on ? T("Added to favorites") : T("Removed from favorites"), 1800, NULL); }
      return 1; }
    return 1; }
  if (k == K_LEFT) { X.zone = 0; sound_focus(); return 1; } /* (back toward the start: the category's title) */
  if (k == K_RIGHT) { if (cur_ch()) { X.zone = 3; X.btnIdx = 0; sound_focus(); } return 1; } /* (on: the chosen channel's buttons) */
  if (k == K_UP || k == K_DOWN) { int d = k == K_DOWN ? 1 : -1;
    int c = X.chIdx + d; if (c < 0) { X.zone = 0; sound_focus(); return 1; } if (c < X.nlist) { X.chIdx = c; sound_focus(); } return 1; }
  if (k == K_OK) { if (cur_ch()) { X.okPending = 1; X.okAt = app_now(); } return 1; }
  return 1; }

/* ---- drawing ---- */
static void page_bg(float glowX) {
  gfx_rect(0, 0, SB_W, SB_H, RGB(11, 11, 16));
  gfx_shadow(glowX - 420, -260, 840, 760, 420, 260, RGBA(150, 12, 20, 120)); /* the red glow behind the title */
  gfx_rrect_v(0, SB_H - 420, SB_W, 420, 0, RGBA(10, 12, 30, 0), RGBA(14, 18, 44, 140)); }
static void pill(const char *t, float x, float y, float h, uint32_t bg, uint32_t fg, int px, float *outW, int dot) {
  float w = text_width(t, px, 600, 0) + 2 * 22 + (dot ? 22 : 0); if (outW) *outW = w; float X0 = rtl() ? x - w : x;
  gfx_rrect(X0, y, w, h, h / 2, bg); gfx_ring(X0, y, w, h, h / 2, 1.5f, WHITE_A(26));
  if (dot) gfx_circle(rtl() ? X0 + w - 24 : X0 + 24, y + h / 2, 6, RGB(46, 204, 113));
  text_draw(t, rtl() ? X0 + w - 22 - (dot ? 22 : 0) : X0 + 22 + (dot ? 22 : 0), y + h / 2 - text_line_height(px) / 2.0f, px, 600, fg, 0, 0, rtl() ? ALIGN_RIGHT : ALIGN_LEFT); }
static void live_tag(float x, float y) { const char *t = T("Live"); float w = text_width(t, 20, 700, 0) + 24; gfx_rrect(x, y, w, 30, 6, RGB(229, 9, 20)); text_draw(t, x + w / 2, y + 15 - text_line_height(20) / 2.0f, 20, 700, WHITE_A(255), 0, 0, ALIGN_CENTER); }

static void draw_card(int i, float x, float y, float w, float h, int focused, float fk) {
  static const uint32_t A[3] = { 0xffe8262e, 0xff3b5bf0, 0xff9b2bc4 }, B[3] = { 0xff8d0a12, 0xff151d6e, 0xff3a0f6e };
  static const char *const IC[3] = { "xt_tv", "xt_film", "xt_series" };
  float s = 1 + 0.035f * fk; gfx_scale_push(s, s, x + w / 2, y + h / 2);
  if (fk > 0.01f) gfx_shadow(x, y + 14, w, h, 30, 50, BLACK_A((int)(150 * fk)));
  gfx_rrect_h(x, y, w, h, 30, rtl() ? B[i] : A[i], rtl() ? A[i] : B[i]);
  gfx_rrect_v(x, y, w, h, 30, BLACK_A(0), BLACK_A(70));
  gfx_glare(x, y, w, h, 30, 0.75f, WHITE_A(18));
  float ib = 96, ix = rtl() ? x + w - 44 - ib : x + 44, iy = y + 44; gfx_rrect(ix, iy, ib, ib, 24, WHITE_A(38)); icon_draw(IC[i], ix + 20, iy + 20, ib - 40, WHITE_A(255));
  if (i == 0) live_tag(rtl() ? x + 46 : x + w - 46 - 70, y + 50);
  static const char *const TT[3] = { "Channels", "Films", "Series" }; const char *title = T(TT[i]);
  char sub[120], n1[32], n2[32]; int cnt = xt_count(i == 0 ? XT_LIVE : i == 1 ? XT_VOD : XT_SER); numx(cnt, n1, sizeof n1);
  if (i == 0) { numx(xt_ncat(XT_LIVE), n2, sizeof n2); snprintf(sub, sizeof sub, "%s", T2("{n} channels \xe2\x80\xa2 {c} categories", "n", n1, "c", n2)); }
  else if (cnt < 0) { numx(xt_ncat(i == 1 ? XT_VOD : XT_SER), n2, sizeof n2); snprintf(sub, sizeof sub, "%s", T1("{n} categories", "n", n2)); } /* (the full list still on its way: counted once it is on the TV) */
  else if (i == 1) snprintf(sub, sizeof sub, "%s", T1("{n} films \xe2\x80\xa2 updated today", "n", n1)); else snprintf(sub, sizeof sub, "%s", T1("{n} series", "n", n1));
  float tx = rtl() ? x + w - 46 : x + 46; int al = rtl() ? ALIGN_RIGHT : ALIGN_LEFT;
  text_draw(title, tx, y + h - 168, 66, 800, WHITE_A(255), -0.5f, w - 92, al);
  text_draw(sub, tx, y + h - 74, 27, 600, WHITE_A(220), 0, w - 92, al);
  if (focused) gfx_ring_out(x - 2, y - 2, w + 4, h + 4, 32, 5 * fk, WHITE_A((int)(255 * fk)));
  gfx_scale_pop(); }
static void ar_count(long v, const char *one, const char *two, const char *few, const char *many, char *out, size_t cap) { /* Arabic: دقيقة، دقيقتين، ٣ دقائق، ١١ دقيقة */
  char n[24], m[24]; snprintf(n, sizeof n, "%ld", v); sx(n, m, sizeof m);
  if (v == 1) snprintf(out, cap, "%s", one); else if (v == 2) snprintf(out, cap, "%s", two); else if (v <= 10) snprintf(out, cap, "%s %s", m, few); else snprintf(out, cap, "%s %s", m, many); }
static void ago(time_t t, char *out, size_t cap) {
  long d = (long)(time(NULL) - t); char n[24], w[64];
  if (t <= 0) { snprintf(out, cap, "%s", T("not yet")); return; }
  if (d < 60) { snprintf(out, cap, "%s", T("just now")); return; }
  long v = d < 3600 ? d / 60 : d < 86400 ? d / 3600 : d / 86400; int u = d < 3600 ? 0 : d < 86400 ? 1 : 2;
  if (rtl()) { static const char *const W[3][4] = { { "\xd8\xaf\xd9\x82\xd9\x8a\xd9\x82\xd8\xa9", "\xd8\xaf\xd9\x82\xd9\x8a\xd9\x82\xd8\xaa\xd9\x8a\xd9\x86", "\xd8\xaf\xd9\x82\xd8\xa7\xd8\xa6\xd9\x82", "\xd8\xaf\xd9\x82\xd9\x8a\xd9\x82\xd8\xa9" },
      { "\xd8\xb3\xd8\xa7\xd8\xb9\xd8\xa9", "\xd8\xb3\xd8\xa7\xd8\xb9\xd8\xaa\xd9\x8a\xd9\x86", "\xd8\xb3\xd8\xa7\xd8\xb9\xd8\xa7\xd8\xaa", "\xd8\xb3\xd8\xa7\xd8\xb9\xd8\xa9" }, { "\xd9\x8a\xd9\x88\xd9\x85", "\xd9\x8a\xd9\x88\xd9\x85\xd9\x8a\xd9\x86", "\xd8\xa3\xd9\x8a\xd8\xa7\xd9\x85", "\xd9\x8a\xd9\x88\xd9\x85\xd8\xa7\xd9\x8b" } }; /* دقيقة … يوماً */
    ar_count(v, W[u][0], W[u][1], W[u][2], W[u][3], w, sizeof w); snprintf(out, cap, "\xd9\x82\xd8\xa8\xd9\x84 %s", w); return; } /* قبل … */
  snprintf(n, sizeof n, "%ld", v); snprintf(out, cap, "%s", T1(u == 0 ? "{n} min ago" : u == 1 ? "{n} h ago" : "{n} days ago", "n", n)); }
static void draw_hub(void) {
  page_bg(rtl() ? SB_W - 420 : 420); int al = rtl() ? ALIGN_RIGHT : ALIGN_LEFT; float tx = rtl() ? SB_W - 74 : 74;
  text_draw(T("Live TV"), tx, 150, 84, 800, WHITE_A(255), -0.8f, 0, al);
  text_draw(T("Your channels, films and series from your subscription, in one place"), tx, 256, 30, 500, WHITE_A(190), 0, 0, al);
  if (!xt_has()) { float w = 900, h = 300, x = (SB_W - w) / 2, y = 380; gfx_rrect(x, y, w, h, 30, RGBA(255, 255, 255, 16)); gfx_ring(x, y, w, h, 30, 2, WHITE_A(40));
    text_draw(T("Add your account"), x + w / 2, y + 60, 44, 800, WHITE_A(255), 0, w - 80, ALIGN_CENTER);
    text_draw_wrapped(T("Live TV plays your own Xtream Codes subscription. Add it from your phone in Settings \xe2\x80\xba Live TV: the server, your user name and your password."), x + w / 2, y + 130, w - 120, 3, 28, 500, WHITE_A(200), 0, ALIGN_CENTER, 40);
    float bw = 360, bx = x + (w - bw) / 2; gfx_rrect(bx, y + h - 20, bw, 70, 35, WHITE_A(255)); text_draw(T("Open Settings"), bx + bw / 2, y + h - 20 + 35 - text_line_height(28) / 2.0f, 28, 700, RGB(20, 20, 20), 0, 0, ALIGN_CENTER); return; }
  if (!xt_ready()) { text_draw(T("Loading your channels\xe2\x80\xa6"), SB_W / 2, 520, 34, 600, WHITE_A(200), 0, 0, ALIGN_CENTER); return; }
  static Tween fk[3]; float W = 562, H = 400, G = 44, y = 330;
  for (int i = 0; i < 3; i++) { int f = X.hubRow == 0 && X.hubCol == i; tween_to(&fk[i], f ? 1 : 0, 0.22f, EASE_CSS_EASE); tween_tick(&fk[i], app_dt()); float x = RX(74 + i * (W + G), W); draw_card(i, x, y, W, H, f, fk[i].v); }
  /* the account's facts, under the cards */
  XtInfo in; xt_info(&in); char t[160], n[32], m[32], a1[40]; float cx = rtl() ? SB_W - 74 : 74, py = 750, w = 0;
  #define CHIP(S, D) do { pill(S, cx, py, 54, RGBA(255, 255, 255, 18), WHITE_A(225), 25, &w, D); cx += rtl() ? -(w + 18) : w + 18; } while (0)
  /* (no account chip: never the server's address, Majid; its end and its devices only) */
  if (in.days >= 0) { snprintf(n, sizeof n, "%d", in.days); sx(n, m, sizeof m); snprintf(t, sizeof t, "%s", T1("Ends in {n} days", "n", m)); } else snprintf(t, sizeof t, "%s", T("No end date")); CHIP(t, 0);
  if (in.maxc > 0) { snprintf(n, sizeof n, "%d", in.active); sx(n, m, sizeof m); snprintf(a1, sizeof a1, "%d", in.maxc); char a2[40]; sx(a1, a2, sizeof a2); snprintf(t, sizeof t, "%s", T2("Devices: {n} of {m}", "n", m, "m", a2)); CHIP(t, 0); }
  { char ag[80]; ago(in.updated, ag, sizeof ag); snprintf(t, sizeof t, "%s", T1("Last update: {t}", "t", ag)); CHIP(t, 0); }
  #undef CHIP
  /* (no "Recently watched" row here: the owner's call, Channels has it) */ }

static void draw_header(const char *title) {
  if (topNav.active) return; /* (Majid: the app's tabs up: this header not drawn under them) */
  float asp = 0; char wm[600]; snprintf(wm, sizeof wm, "file://%s/wordmark.png", plat_asset_dir()); GLuint t = img_get(wm, 360, 70, &asp); float wh = 46, ww = asp > 0 ? wh * asp : 240;
  float x = rtl() ? SB_W - 74 - ww : 74; if (t) gfx_image(t, x, 50, ww, wh, 0, WHITE_A(255), 0, 0, 1, 1);
  float tx = rtl() ? x - 34 : x + ww + 34; float tw = text_width(title, 50, 800, 0); text_draw(title, tx, 44, 50, 800, WHITE_A(255), 0, 0, rtl() ? ALIGN_RIGHT : ALIGN_LEFT);
  live_tag(rtl() ? tx - tw - 28 - 72 : tx + tw + 28, 60);
  /* the guide and search, at the far end */
  const char *bt[2] = { T("TV guide"), T("Search a channel") }; static const char *const bi[2] = { "xt_cal", "nav_search" }; float bxp = rtl() ? 74 : SB_W - 74;
  for (int i = 0; i < 2; i++) { float w = text_width(bt[i], 26, 600, 0) + 92, bx = rtl() ? bxp : bxp - w; int f = X.mode == M_CH && X.zone == 2 && X.hdrIdx == i;
    gfx_rrect(bx, 44, w, 64, 32, f ? WHITE_A(255) : RGBA(255, 255, 255, 18)); gfx_ring(bx, 44, w, 64, 32, 1.5f, WHITE_A(f ? 0 : 30)); uint32_t fg = f ? RGB(20, 20, 20) : WHITE_A(235);
    icon_draw(bi[i], rtl() ? bx + w - 58 : bx + 24, 60, 32, fg); text_draw(bt[i], rtl() ? bx + w - 66 : bx + 66, 76 - text_line_height(26) / 2.0f, 26, 600, fg, 0, 0, rtl() ? ALIGN_RIGHT : ALIGN_LEFT);
    bxp += rtl() ? w + 22 : -(w + 22); } }
static const char *cat_icon(int i, const char *name) {
  if (i == 0) return "star"; if (i == 1) return "restart"; char l[96]; size_t k = 0; for (; name[k] && k + 1 < sizeof l; k++) l[k] = (char)tolower((unsigned char)name[k]); l[k] = 0;
  static const struct { const char *w, *ic; } M[] = { { "sport", "xt_ball" }, { "\xd8\xb1\xd9\x8a\xd8\xa7\xd8\xb6", "xt_ball" }, { "news", "xt_news" }, { "\xd8\xa3\xd8\xae\xd8\xa8\xd8\xa7\xd8\xb1", "xt_news" }, { "movie", "xt_film" }, { "film", "xt_film" }, { "\xd8\xa3\xd9\x81\xd9\x84\xd8\xa7\xd9\x85", "xt_film" },
    { "series", "xt_tv" }, { "\xd9\x85\xd8\xb3\xd9\x84\xd8\xb3\xd9\x84", "xt_tv" }, { "kid", "xt_kids" }, { "child", "xt_kids" }, { "cartoon", "xt_kids" }, { "\xd8\xa3\xd8\xb7\xd9\x81\xd8\xa7\xd9\x84", "xt_kids" }, { "relig", "xt_mosque" }, { "islam", "xt_mosque" }, { "quran", "xt_mosque" }, { "\xd8\xaf\xd9\x8a\xd9\x86", "xt_mosque" },
    { "music", "xt_music" }, { "\xd9\x85\xd9\x86\xd9\x88\xd8\xb9", "xt_music" }, { "\xd9\x85\xd9\x88\xd8\xb3\xd9\x8a\xd9\x82", "xt_music" } }; /* رياض، أخبار، أفلام، مسلسل، أطفال، دين، منوع، موسيق */
  for (size_t q = 0; q < sizeof M / sizeof M[0]; q++) if (strstr(l, M[q].w)) return M[q].ic; return "xt_tv"; }
/* the channels (OUSWISFLIX, Majid: the app's own colours, the gold is Private Cinema's only: the logo's red for the focus,
   the buttons and the badges, black and dark grey grounds, clear white words): the list on the reading side under its category's
   title, the chosen channel in the middle with «تشغيل فوري» and «أضف للمفضلة», its live picture and the guide on the
   far side; at the foot the remote's keys and the subscription's end and last update only (never the server) */
#define LRED RGB(229, 9, 20) /* (the logo's red) */
#define LRED_A(a) RGBA(229, 9, 20, a)
static void panel_box(float x, float y, float w, float h, float r) { gfx_rrect_v(x, y, w, h, r, RGB(28, 28, 32), RGB(19, 19, 22)); gfx_ring(x, y, w, h, r, 1.5f, WHITE_A(22)); }
static void red_focus(float x, float y, float w, float h, float r) { gfx_shadow(x, y, w, h, r, 28, LRED_A(80)); gfx_rrect_v(x, y, w, h, r, RGB(58, 20, 22), RGB(36, 14, 16)); gfx_ring(x, y, w, h, r, 3, LRED); }
static float q_badge(int q, float xEnd, float y, int R) { /* 8K / 4K at the row's far end: its width */
  char t[8]; snprintf(t, sizeof t, "%dK", q); float w = text_width(t, 20, 800, 0) + 22, x = R ? xEnd : xEnd - w;
  gfx_rrect(x, y, w, 34, 8, LRED); text_draw(t, x + w / 2, y + 17 - text_line_height(20) / 2.0f, 20, 800, WHITE_A(255), 0, 0, ALIGN_CENTER); return w; } /* (red, white words) */
static float bak_tag(int n, float xEnd, float y, int R) { /* «احتياطي ١» */
  char a[16], b[24]; snprintf(a, sizeof a, "%d", n); sx(a, b, sizeof b); const char *t = T1("Backup {n}", "n", b); float w = text_width(t, 19, 700, 0) + 22, x = R ? xEnd : xEnd - w;
  gfx_rrect(x, y, w, 34, 17, RGBA(255, 255, 255, 26)); gfx_ring(x, y, w, 34, 17, 1.2f, WHITE_A(60)); text_draw(t, x + w / 2, y + 17 - text_line_height(19) / 2.0f, 19, 700, WHITE_A(230), 0, 0, ALIGN_CENTER); return w; }
static const char *desc_fit(const char *d, float w, int maxL) { /* (Majid: a story cut where its lines end shows «…») */
  static char out[1400]; static unsigned long long key; static int kL; static float kW; unsigned long long h = 1469598103934665603ULL; for (const char *c = d; *c; c++) { h ^= (unsigned char)*c; h *= 1099511628211ULL; }
  if (h == key && kL == maxL && kW == w) return out; key = h; kL = maxL; kW = w; snprintf(out, sizeof out, "%s", d);
  if (text_wrap_count(d, w, 12, 24, 500, 0) <= maxL) return out;
  size_t L = strlen(out); while (L > 0) { while (L > 0 && out[L - 1] != ' ') L--; while (L > 0 && (out[L - 1] == ' ' || out[L - 1] == ',' || out[L - 1] == '.' || (unsigned char)out[L - 1] == 0x8c)) L--; /* (a word off, and the comma or stop before it) */
    if (!L) break; if ((unsigned char)out[L - 1] == 0xd8) L--; /* (the «،» whole) */
    snprintf(out + L, sizeof out - L, "\xe2\x80\xa6"); if (text_wrap_count(out, w, 12, 24, 500, 0) <= maxL) return out; }
  snprintf(out, sizeof out, "%s", d); return out; }
static void fit_text(const char *t, float x, float y, float w, float h, int px, int minPx, int weight, uint32_t c, int al) { /* the whole text: smaller, then on two lines */
  int s = px; while (s > minPx && text_width(t, s, weight, 0) > w) s--;
  if (text_width(t, s, weight, 0) <= w) { text_draw(t, x, y + (h - text_line_height(s)) / 2, s, weight, c, 0, 0, al); return; }
  float lh = text_line_height(minPx) * 1.05f; text_draw_wrapped(t, x, y + (h - 2 * lh) / 2, w, 2, minPx, weight, c, 0, al, lh); }
static void draw_channels(void) {
  int R = rtl(), al = R ? ALIGN_RIGHT : ALIGN_LEFT; float dt = app_dt();
  gfx_rect(0, 0, SB_W, SB_H, RGB(11, 11, 13));
  gfx_shadow(R ? SB_W - 1500 : 400, -400, 1100, 800, 500, 300, RGBA(150, 12, 20, 50)); /* (a faint red glow, as the hub) */
  draw_header(T("Channels")); list_make();
  /* the list, on the reading side */
  float lw = 640, lx = RX(80, lw), top = 158;
  { const char *nm = ""; int cnt = 0, lk = 0; cat_id_at(X.catIdx, &nm, &cnt, &lk); int f = X.zone == 0 && !X.panOn;
    if (f) red_focus(lx, top, lw, 70, 18); else panel_box(lx, top, lw, 70, 18);
    float ix = R ? lx + lw - 24 - 34 : lx + 24; icon_draw(lk ? "pf_lock" : cat_icon(X.catIdx, nm), ix, top + 18, 34, X.catIdx == 0 ? RGB(255, 200, 40) : WHITE_A(235));
    int first = X.catIdx == 0, last = X.catIdx + 1 >= ncats(); float nx = R ? ix - 16 : ix + 50;
    if (!first) text_draw(R ? "\xe2\x80\xba" : "\xe2\x80\xb9", nx, top + 35 - text_line_height(30) / 2.0f, 30, 800, LRED, 0, 0, al); /* (the one before: toward the start) */
    nm = cat_name(nm); int tp = 30; while (tp > 22 && text_width(nm, tp, 800, 0) > lw - 300) tp--; /* (Majid: cleaned as the channels, whole) */
    float tx = R ? nx - 26 : nx + 26; float nw = text_width(nm, tp, 800, 0); if (nw > lw - 300) nw = lw - 300; text_draw(nm, tx, top + 35 - text_line_height(tp) / 2.0f, tp, 800, WHITE_A(255), 0, lw - 300, al);
    if (!last) text_draw(R ? "\xe2\x80\xb9" : "\xe2\x80\xba", R ? tx - nw - 16 : tx + nw + 16, top + 35 - text_line_height(30) / 2.0f, 30, 800, LRED, 0, 0, al); /* (the one after) */
    char c1[96]; if (R) ar_count(cnt, "\xd9\x82\xd9\x86\xd8\xa7\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9", "\xd9\x82\xd9\x86\xd8\xa7\xd8\xaa\xd8\xa7\xd9\x86", "\xd9\x82\xd9\x86\xd9\x88\xd8\xa7\xd8\xaa", "\xd9\x82\xd9\x86\xd8\xa7\xd8\xa9", c1, sizeof c1); else snprintf(c1, sizeof c1, "%d %s", cnt, cnt == 1 ? "channel" : "channels"); /* قناة واحدة، قناتان، قنوات، قناة */
    float cw = text_width(c1, 24, 600, 0), cx = R ? lx + 24 : lx + lw - 24 - cw; text_draw(c1, cx, top + 35 - text_line_height(24) / 2.0f, 24, 600, WHITE_A(160), 0, 0, ALIGN_LEFT); gfx_circle(R ? cx + cw + 14 : cx - 14, top + 35, 5, LRED); }
  float rh = 88, rg = 12, ly = top + 88; float wantL = X.chIdx * (rh + rg) - 3 * (rh + rg); if (wantL < 0) wantL = 0; X.chOff += (wantL - X.chOff) * fminf(1, dt * 10);
  { int lk = 0; cat_id_at(X.catIdx, NULL, NULL, &lk); if (lk) { text_draw(T("This category is locked"), lx + lw / 2, ly + 120, 32, 700, WHITE_A(230), 0, lw, ALIGN_CENTER); text_draw(T("OK on it, then the code"), lx + lw / 2, ly + 170, 24, 500, WHITE_A(150), 0, lw, ALIGN_CENTER); }
    else if (!X.nlist) text_draw(X.catIdx == 0 ? T("Hold OK on a channel to add it here") : T("No channels here yet"), lx + lw / 2, ly + 120, 28, 600, WHITE_A(170), 0, lw, ALIGN_CENTER); }
  gfx_clip_push(lx - 20, ly - 10, lw + 40, 962 - ly + 10);
  for (int i = 0; i < X.nlist; i++) { float y = ly + i * (rh + rg) - X.chOff; if (y < ly - rh - rg || y > 962) continue; const XtCh *c = xt_ch(X.list[i]); int f = X.chIdx == i && X.zone == 1 && !X.panOn, sel = X.chIdx == i;
    if (f) red_focus(lx, y, lw, rh, 18); else { gfx_rrect(lx, y, lw, rh, 18, sel ? RGBA(255, 255, 255, 20) : RGBA(255, 255, 255, 11)); gfx_ring(lx, y, lw, rh, 18, 1.5f, sel ? WHITE_A(70) : WHITE_A(20)); }
    char n1[16]; snprintf(n1, sizeof n1, "%d", c->num); text_draw(n1, R ? lx + lw - 50 : lx + 50, y + rh / 2 - text_line_height(26) / 2.0f, 26, 700, WHITE_A(f ? 240 : 190), 0, 0, ALIGN_CENTER);
    float ls = 60, lgx = R ? lx + lw - 92 - ls : lx + 92; logo_box(c, lgx, y + (rh - ls) / 2, ls, 12, 1);
    char nm[256]; int q = 0; ch_name(c->name, nm, sizeof nm, &q); float endX = R ? lx + 22 : lx + lw - 22, bw = 0;
    if (q) bw = q_badge(q, endX, y + rh / 2 - 17, R) + 16; if (xt_fav(c->sid)) { icon_draw("star", R ? endX + bw : endX - bw - 28, y + rh / 2 - 14, 28, RGB(243, 194, 60)); bw += 40; }
    if (X.bak[i]) bw += bak_tag(X.bak[i], R ? endX + bw : endX - bw, y + rh / 2 - 17, R) + 14; /* («احتياطي ١»: the same name again) */
    float tx = R ? lgx - 18 : lgx + ls + 18, tw = lw - 92 - ls - 18 - 22 - bw; fit_text(nm, tx, y, tw, rh, 27, 20, 800, WHITE_A(255), al); }
  gfx_clip_pop();
  if (X.panOn) { /* the categories' list, over the channels */
    float px = lx, py = top + 82, pw = lw, ph = 962 - py, prh = 76; int nc = ncats();
    gfx_shadow(px, py, pw, ph, 22, 60, BLACK_A(200)); gfx_rrect_v(px, py, pw, ph, 22, RGB(30, 30, 34), RGB(18, 18, 21)); gfx_ring(px, py, pw, ph, 22, 1.5f, LRED_A(110));
    text_draw(T("Categories"), R ? px + pw - 30 : px + 30, py + 18, 24, 600, WHITE_A(150), 0, 0, al);
    float want = X.panIdx * (prh + 6) - 3 * (prh + 6); if (want < 0) want = 0; X.panOff += (want - X.panOff) * fminf(1, dt * 12);
    gfx_clip_push(px, py + 62, pw, ph - 72);
    for (int i = 0; i < nc; i++) { float y = py + 66 + i * (prh + 6) - X.panOff; if (y < py - prh || y > py + ph) continue; const char *nm = ""; int cnt = 0, lk = 0; cat_id_at(i, &nm, &cnt, &lk);
      float rx = px + 18, rw = pw - 36; if (i == X.panIdx) red_focus(rx, y, rw, prh, 14);
      float ix = R ? rx + rw - 22 - 34 : rx + 22; icon_draw(lk ? "pf_lock" : cat_icon(i, nm), ix, y + 21, 34, i == 0 ? RGB(255, 200, 40) : WHITE_A(235));
      nm = cat_name(nm); int tp = 29; while (tp > 22 && text_width(nm, tp, 800, 0) > rw - 180) tp--; text_draw(nm, R ? ix - 18 : ix + 52, y + prh / 2 - text_line_height(tp) / 2.0f, tp, 800, WHITE_A(250), 0, rw - 180, al);
      char c1[24], c2[24]; snprintf(c1, sizeof c1, "%d", cnt); sx(c1, c2, sizeof c2); text_draw(c2, R ? rx + 24 : rx + rw - 24, y + prh / 2 - text_line_height(24) / 2.0f, 24, 600, WHITE_A(150), 0, 0, R ? ALIGN_LEFT : ALIGN_RIGHT); }
    gfx_clip_pop(); }
  const XtCh *c = cur_ch(); float pr = 0; const XtProg *p = c ? xt_now(c->sid, &pr) : NULL, *nx = c ? xt_next(c->sid) : NULL;
  /* the chosen channel, in the middle */
  float mw = 440, mx = RX(760, mw), my = top, mh = 790, m0 = R ? mx + mw - 34 : mx + 34, miw = mw - 68; panel_box(mx, my, mw, mh, 22);
  if (c) { char nm[256]; int q = 0; ch_name(c->name, nm, sizeof nm, &q); char n1[16], ln[64]; snprintf(n1, sizeof n1, "%d", c->num); snprintf(ln, sizeof ln, "%s", T1("Channel {n}", "n", n1));
    text_draw(ln, m0, my + 34, 25, 600, WHITE_A(165), 0, miw, al); { float e = R ? mx + 34 : mx + mw - 34, qb = q ? q_badge(q, e, my + 36, R) + 12 : 0; if (X.bak[X.chIdx]) bak_tag(X.bak[X.chIdx], R ? e + qb : e - qb, my + 36, R); }
    fit_text(nm, m0, my + 80, miw, 110, 40, 28, 900, WHITE_A(255), al);
    gfx_rect(mx + 30, my + 210, mw - 60, 1.5f, WHITE_A(30));
    float y = my + 236;
    if (p) { float lh = text_line_height(34) * 1.15f; int nl = text_draw_wrapped(xtg_ar(p->title), m0, y, miw, 2, 34, 800, WHITE_A(255), 0, al, lh); y += (nl > 0 ? nl : 1) * lh + 14;
      float btnTop = my + mh - 196, room = btnTop - 30 - 104 - y; int maxL = (int)(room / 38); if (maxL > 4) maxL = 4; /* (Majid: «مباشر الآن» and its progress clear above «تشغيل فوري») */
      if (p->desc[0] && maxL > 0) { int dl = text_draw_wrapped(desc_fit(xtg_ar(p->desc), miw, maxL), m0, y, miw, maxL, 24, 500, WHITE_A(195), 0, al, 38); y += (dl > 0 ? dl : 1) * 38 + 14; }
      char a[32], b[32], tm[96]; hm(p->st, a, sizeof a); hm(p->en, b, sizeof b); snprintf(tm, sizeof tm, " \xe2\x80\xa2 %s \xe2\x80\x93 %s", a, b); const char *lv = T("Live now"); float lvw = text_width(lv, 24, 800, 0);
      gfx_circle(R ? m0 - 6 : m0 + 6, y + text_line_height(24) / 2.0f, 6, RGB(255, 77, 77)); text_draw(lv, R ? m0 - 20 : m0 + 20, y, 24, 800, RGB(255, 77, 77), 0, 0, al); text_draw(tm, R ? m0 - 20 - lvw : m0 + 20 + lvw, y, 24, 500, WHITE_A(190), 0, miw - lvw - 20, al);
      float by = y + 48, bx0 = mx + 34; gfx_rrect(bx0, by, miw, 10, 5, WHITE_A(30)); float fill = miw * pr; gfx_rrect_h(R ? bx0 + miw - fill : bx0, by, fill, 10, 5, RGB(229, 9, 20), RGB(229, 9, 20)); /* (its progress) */
      char pc[24], pd[32], en[96]; snprintf(pc, sizeof pc, "%d", (int)(pr * 100 + 0.5f)); sx(pc, pd, sizeof pd); snprintf(pc, sizeof pc, R ? "%s\xd9\xaa" : "%s%%", pd); snprintf(en, sizeof en, "%s", T1("Ends {t}", "t", b));
      text_draw(pc, R ? mx + 34 : mx + mw - 34, by + 20, 21, 600, WHITE_A(160), 0, 0, R ? ALIGN_LEFT : ALIGN_RIGHT); text_draw(en, m0, by + 20, 21, 600, WHITE_A(160), 0, 0, al); }
    else text_draw_wrapped(T("No guide for this channel"), m0, y, miw, 2, 26, 600, WHITE_A(160), 0, al, 38);
    /* «تشغيل فوري», «أضف للمفضلة» */
    float bw = 330, bx = mx + (mw - bw) / 2, by = my + mh - 196; int f0 = X.zone == 3 && X.btnIdx == 0 && !X.panOn, f1 = X.zone == 3 && X.btnIdx == 1 && !X.panOn;
    if (f0) gfx_shadow(bx, by, bw, 78, 16, 30, LRED_A(150)); gfx_rrect_v(bx, by, bw, 78, 16, RGB(240, 30, 40), RGB(200, 8, 18)); if (f0) gfx_ring(bx - 4, by - 4, bw + 8, 86, 20, 3, WHITE_A(255));
    { const char *t = T("Play instantly"); float tw = text_width(t, 30, 900, 0), gx = bx + (bw - tw - 40) / 2; icon_draw("play", R ? gx + tw + 8 : gx, by + 23, 32, WHITE_A(255)); text_draw(t, R ? gx : gx + 40, by + 39 - text_line_height(30) / 2.0f, 30, 900, WHITE_A(255), 0, 0, ALIGN_LEFT); }
    float fy = by + 100; int fav = xt_fav(c->sid); if (f1) red_focus(bx, fy, bw, 64, 14); else gfx_ring(bx, fy, bw, 64, 14, 1.5f, WHITE_A(40));
    { const char *t = fav ? T("In favorites") : T("Add to my favorites"); float tw = text_width(t, 26, 700, 0), gx = bx + (bw - tw - 38) / 2; icon_draw("star", R ? gx + tw + 8 : gx, fy + 17, 30, fav ? RGB(243, 194, 60) : WHITE_A(220)); text_draw(t, R ? gx : gx + 38, fy + 32 - text_line_height(26) / 2.0f, 26, 700, WHITE_A(240), 0, 0, ALIGN_LEFT); } }
  /* its live picture and the guide, on the far side */
  float pw = 600, ph = 338, px = RX(1240, pw), py = top; /* (Majid: 40 apart from the middle card) */
  if (c) { Item it; xt_ch_item(c, &it);
    /* its picture only once the remote has rested on it a second (moving down the list, none starts: no load, no
       black between channels); until then its logo on a calm ground, over the last picture as that one fades */
    static int dwSid; static double dwAt; if (c->sid != dwSid) { dwSid = c->sid; dwAt = app_now(); }
    int rested = app_now() - dwAt >= 1.0 && app_idle() >= 0.9; static int keepSid; if (rested) keepSid = c->sid; /* (Majid: on «تشغيل فوري» it plays on, the same channel) */
    if ((rested || keepSid == c->sid) && !app_overlay && !topNav.active && X.mode == M_CH) lpk_want(&it, px, py, pw, ph);
    lpk_draw(it.id, "", px, py, pw, ph, 22, 1, RGB(34, 30, 24), RGB(18, 16, 13));
    { static float la; float want = lpk_state(it.id, NULL, 0) == 2 ? 0 : 1; la += (want - la) * fminf(1, app_dt() * (want > la ? 14 : 5)); /* (the logo leaves as the picture comes in, comes back at once on a move) */
      if (la > 0.01f) { float ls = 150; gfx_opacity_push(la); logo_box(c, px + (pw - ls) / 2, py + (ph - ls) / 2, ls, 30, 1); gfx_opacity_pop(); } }
    gfx_ring(px, py, pw, ph, 22, 1.5f, WHITE_A(40));
    float tgx = R ? px + pw - 22 - 70 : px + 22; live_tag(tgx, py + 20); char q[24] = ""; if (lpk_state(it.id, q, sizeof q) == 2 && q[0]) { float qw = text_width(q, 20, 800, 0) + 22, qx = R ? tgx - 12 - qw : tgx + 82; gfx_rrect(qx, py + 20, qw, 30, 6, BLACK_A(160)); text_draw(q, qx + qw / 2, py + 35 - text_line_height(20) / 2.0f, 20, 800, WHITE_A(255), 0, 0, ALIGN_CENTER); }
    float ey = py + ph + 24, room = my + mh - ey, e0 = R ? px + pw - 28 : px + 28, ew = pw - 56; /* (Majid: what comes next only, the box as big as it) */
    const XtEpg *e = xt_epg(c->sid); const XtProg *up[16]; int nu = 0; time_t from = p ? p->en : time(NULL); for (int q2 = 0; e && e->state == 1 && q2 < e->n && nu < 16; q2++) if (e->p[q2].st >= from) up[nu++] = &e->p[q2];
    if (!nu && nx) up[nu++] = nx;
    int fits = (int)((room - 76) / 64); if (nu > fits) nu = fits; float eh = nu ? 66 + nu * 64 + 8 : 130; panel_box(px, ey, pw, eh, 18);
    text_draw(T("Next:"), e0, ey + 18, 26, 800, LRED, 0, 0, al);
    for (int r = 0; r < nu; r++) { float yy = ey + 62 + r * 64; if (r) gfx_rect(px + 28, yy, ew, 1.5f, WHITE_A(20)); char t1[32]; hm(up[r]->st, t1, sizeof t1); float t1w = text_width(t1, 26, 600, 0);
      text_draw(t1, R ? px + 28 : px + pw - 28, yy + 32 - text_line_height(26) / 2.0f, 26, 600, r ? WHITE_A(170) : WHITE_A(245), 0, 0, R ? ALIGN_LEFT : ALIGN_RIGHT);
      text_draw(xtg_ar(up[r]->title), e0, yy + 32 - text_line_height(28) / 2.0f, 28, 700, WHITE_A(r ? 225 : 250), 0, ew - t1w - 24, al); }
    if (!nu) text_draw(p ? T("Nothing more in the guide") : T("No guide for this channel"), e0, ey + 70, 26, 600, WHITE_A(150), 0, ew, al); }
  /* the foot: the remote's keys, the subscription's end and the last update (never the server) */
  gfx_rect(0, 982, SB_W, SB_H - 982, RGBA(8, 7, 5, 190)); gfx_rect(0, 982, SB_W, 1.5f, WHITE_A(26));
  { XtInfo in; xt_info(&in); char t[200], n[32], m[32], ag[80], d1[120]; if (in.days >= 0) { snprintf(n, sizeof n, "%d", in.days); sx(n, m, sizeof m); snprintf(d1, sizeof d1, "%s", T1("Ends in {n} days", "n", m)); } else snprintf(d1, sizeof d1, "%s", T("No end date"));
    ago(in.updated, ag, sizeof ag); snprintf(t, sizeof t, "%s \xe2\x80\xa2 %s", d1, T1("Last update: {t}", "t", ag));
    float w = text_width(t, 23, 500, 0) + 70, x = RX(80, w); gfx_ring(x, 1006, w, 50, 25, 1.5f, WHITE_A(40)); gfx_circle(R ? x + w - 28 : x + 28, 1031, 5, LRED); text_draw(t, R ? x + w - 46 : x + 46, 1031 - text_line_height(23) / 2.0f, 23, 500, WHITE_A(205), 0, 0, al); }
  static const char *const KK[5][2] = { { "OK", "Full screen" }, { "\xe2\x96\xb2\xe2\x96\xbc", "Switch" }, { "\xe2\x80\xb9 \xe2\x80\xba", "Categories" }, { "Long press", "Favorite" }, { "0-9", "Channel number" } };
  float kx = R ? 80 : SB_W - 80; /* (from the far end, toward the middle) */
  for (int i = 4; i >= 0; i--) { const char *kk = i == 3 ? T(KK[i][0]) : KK[i][0]; char kd[24]; if (i == 4) sx(kk, kd, sizeof kd); else snprintf(kd, sizeof kd, "%s", kk); const char *lb = T(KK[i][1]);
    float kw = text_width(kd, 20, 800, 0) + 22, lbw = text_width(lb, 22, 500, 0), tot = kw + 10 + lbw; float x0 = R ? kx : kx - tot;
    float kxp = R ? x0 + tot - kw : x0; gfx_ring(kxp, 1013, kw, 36, 8, 1.5f, WHITE_A(70)); text_draw(kd, kxp + kw / 2, 1031 - text_line_height(20) / 2.0f, 20, 800, WHITE_A(240), 0, 0, ALIGN_CENTER);
    text_draw(lb, R ? kxp - 10 : kxp + kw + 10, 1031 - text_line_height(22) / 2.0f, 22, 500, WHITE_A(170), 0, 0, al); kx += R ? tot + 30 : -(tot + 30); } }
#undef LRED
#undef GOLD_A

static void draw_guide(void) {
  gfx_rect(0, 0, SB_W, SB_H, RGB(11, 11, 16)); draw_header(T("TV guide")); list_make(); int al = rtl() ? ALIGN_RIGHT : ALIGN_LEFT;
  time_t now = time(NULL), t0 = now - now % 1800; float colW = 300, chW = 360, top = 210, rh = 96; int slots = (int)((SB_W - 144 - chW) / colW);
  float gx = rtl() ? 72 : 72 + chW, gw = SB_W - 144 - chW; double span = slots * 1800.0;
  for (int s = 0; s <= slots; s++) { char a[32]; hm(t0 + s * 1800, a, sizeof a); float x = rtl() ? gx + gw - s * colW : gx + s * colW; text_draw(a, x, 150, 22, 600, WHITE_A(170), 0, 0, rtl() ? ALIGN_RIGHT : ALIGN_LEFT); gfx_rect(x, 186, 1.5f, SB_H - 280, WHITE_A(24)); }
  { float nx = (float)((now - t0) / span) * gw; float x = rtl() ? gx + gw - nx : gx + nx; gfx_rect(x - 1.5f, 186, 3, SB_H - 280, RGB(229, 9, 20)); }
  int first = X.gRow - 3; if (first < 0) first = 0;
  for (int r = 0; r < 8 && first + r < X.nlist; r++) { int i = first + r; const XtCh *c = xt_ch(X.list[i]); float y = top + r * (rh + 10); int fr = i == X.gRow;
    float cxp = rtl() ? SB_W - 72 - chW : 72; gfx_rrect(cxp, y, chW - 16, rh, 14, fr ? RGBA(255, 255, 255, 34) : RGBA(255, 255, 255, 12)); logo_box(c, rtl() ? cxp + chW - 16 - 16 - 64 : cxp + 16, y + 16, 64, 12, 1);
    { char nm[256]; int q = 0; ch_name(c->name, nm, sizeof nm, &q); float nw = chW - 130, bw2 = 0; /* (Majid: the name as on the channels page, whole) */
      if (q) { char qt[8]; snprintf(qt, sizeof qt, "%dK", q); bw2 = text_width(qt, 17, 800, 0) + 16; float qx = rtl() ? cxp + 14 : cxp + chW - 16 - 14 - bw2; gfx_rrect(qx, y + rh / 2 - 14, bw2, 28, 7, RGB(229, 9, 20)); text_draw(qt, qx + bw2 / 2, y + rh / 2 - text_line_height(17) / 2.0f, 17, 800, WHITE_A(255), 0, 0, ALIGN_CENTER); nw -= bw2 + 10; }
      fit_text(nm, rtl() ? cxp + chW - 16 - 96 : cxp + 96, y, nw, rh, 26, 19, 700, WHITE_A(240), al); }
    const XtEpg *e = xt_epg(c->sid); if (!e || e->state != 1) { gfx_rrect(gx, y, gw, rh, 14, RGBA(255, 255, 255, 8)); text_draw(e && e->state == 0 ? T("Loading\xe2\x80\xa6") : T("No guide"), rtl() ? gx + gw - 20 : gx + 20, y + rh / 2 - text_line_height(22) / 2.0f, 22, 500, WHITE_A(130), 0, 0, al); continue; }
    for (int q = 0; q < e->n; q++) { const XtProg *p = &e->p[q]; time_t vs, ve; if (!gvis(e, q, &vs, &ve)) continue; double a = difftime(vs, t0), b = difftime(ve, t0); if (b <= 0 || a >= span) continue; if (a < 0) a = 0; if (b > span) b = span;
      float x0 = (float)(a / span) * gw, x1 = (float)(b / span) * gw, bx = rtl() ? gx + gw - x1 : gx + x0, bw = x1 - x0 - 6; int f = fr && q == X.gCol; if (bw < 8) continue;
      if (f) { gfx_rrect(bx, y, bw, rh, 12, RGB(58, 20, 22)); gfx_ring(bx, y, bw, rh, 12, 3, RGB(229, 9, 20)); } else gfx_rrect(bx, y, bw, rh, 12, p->st <= now && now < p->en ? RGBA(229, 9, 20, 70) : RGBA(255, 255, 255, 20)); /* (Majid: the red focus, its words white and whole on the TV) */
      char a1[32]; hm(vs, a1, sizeof a1); uint32_t fg = WHITE_A(f ? 255 : 240);
      text_draw(xtg_ar(p->title), rtl() ? bx + bw - 14 : bx + 14, y + 18, 24, 700, fg, 0, bw - 28, al); text_draw(a1, rtl() ? bx + bw - 14 : bx + 14, y + 54, 20, 500, WHITE_A(f ? 200 : 150), 0, bw - 28, al); } } }

static void draw_pin(void) {
  if (!X.pinOn) return; gfx_rect(0, 0, SB_W, SB_H, BLACK_A(190)); float w = 720, h = 360, x = (SB_W - w) / 2, y = (SB_H - h) / 2;
  gfx_rrect(x, y, w, h, 28, RGB(26, 26, 34)); icon_draw("pf_lock", x + w / 2 - 28, y + 34, 56, WHITE_A(255));
  text_draw(T("Enter the code"), x + w / 2, y + 108, 36, 800, WHITE_A(255), 0, w - 60, ALIGN_CENTER);
  size_t n = strlen(X.pin); for (int i = 0; i < 6; i++) { float cx = x + w / 2 + (i - 2.5f) * 56; gfx_circle(cx, y + 210, 14, (size_t)i < n ? WHITE_A(255) : WHITE_A(50)); }
  int bad = X.pinBad > 0 && app_now() - X.pinBad < 2.5; text_draw(bad ? T("Wrong code") : T("Type it with the number keys, then OK"), x + w / 2, y + 270, 24, 500, bad ? RGB(255, 90, 90) : WHITE_A(170), 0, w - 60, ALIGN_CENTER); }
static void draw_digits(void) {
  if (!X.digits[0]) return; char d[24]; sx(X.digits, d, sizeof d); float w = text_width(d, 64, 800, 0) + 70, x = rtl() ? 72 : SB_W - 72 - w; gfx_rrect(x, 130, w, 110, 22, BLACK_A(200)); gfx_ring(x, 130, w, 110, 22, 2, WHITE_A(60));
  text_draw(d, x + w / 2, 185 - text_line_height(64) / 2.0f, 64, 800, WHITE_A(255), 0, 0, ALIGN_CENTER); }
static void draw(void) {
  if (X.mode == M_HUB) draw_hub(); else if (X.mode == M_CH) draw_channels(); else draw_guide();
  draw_digits(); draw_pin(); }
static void tick(float dt) {
  (void)dt;
  { static int done; const char *dc = getenv("SB_XLIVE_CAT"); if (dc && !done && xt_ready() && X.mode == M_HUB) { for (int i = 0; i < xt_ncat(XT_LIVE); i++) if (!strcmp(xt_cat(XT_LIVE, i)->id, dc)) { done = 1; X.mode = M_CH; X.zone = 1; X.catIdx = 2 + i; X.listCat[0] = 0; list_make(); fprintf(stderr, "[xlive] development: a category's channels opened (%d channels)\n", X.nlist); break; } } } /* (tests only) */
  { static int was; static double offAt; int po = player_open(); if (po) { was = 1; offAt = 0; } else if (was) { if (!offAt) offAt = app_now(); else if (app_now() - offAt > 0.5) { was = 0; fprintf(stderr, "[xlive] back from the player\n"); } } } /* (the page itself again, the player gone half a second) */
  if (X.okPending) { if (!app_ok_down()) { X.okPending = 0; if (cur_ch() && X.mode == M_CH) play_list(X.list, X.nlist, X.chIdx); }
    else if (app_now() - X.okAt > 0.6) { X.okPending = 0; const XtCh *c = cur_ch(); if (c) { int on = !xt_fav(c->sid); xt_fav_set(c->sid, on); sound_play(SND_TOGGLE); fprintf(stderr, "[xlive] favourite %s\n", on ? "on" : "off"); toast(on ? T("Added to favorites") : T("Removed from favorites"), 1800, NULL); } } } }
void xlive_ok_held(void) { if (!X.okPending) return; X.okPending = 0; const XtCh *c = cur_ch(); if (!c) return; int on = !xt_fav(c->sid); xt_fav_set(c->sid, on); sound_play(SND_TOGGLE); fprintf(stderr, "[xlive] favourite %s\n", on ? "on" : "off"); toast(on ? T("Added to favorites") : T("Removed from favorites"), 1800, NULL); }
static void enter(const void *p) { (void)p; xt_watch_frames(); xt_want(); if (!app_came_back()) { X.mode = M_HUB; X.hubRow = 0; X.hubCol = 0; } X.enterAt = app_now(); X.pinOn = 0; board_home_set_type(""); }
static void leave(void) { X.okPending = 0; X.digits[0] = 0; X.panOn = 0; }
int xlive_bar_hidden(void) { return SCR == SCR_LIVE && X.mode != M_HUB; }
/* a channel number typed: it opens 1.6 s after the last digit, over a channel playing full screen too (the page's own tick rests then) */
void xlive_digits_tick(void) { if (X.digits[0] && app_now() - X.digitsAt > 1.6) open_digits(); }
int xlive_key_digit(const char *t) { text_in(t); return 1; }
Screen xliveScreen = { enter, leave, key, tick, draw, NULL, NULL, text_in, NULL, NULL };
