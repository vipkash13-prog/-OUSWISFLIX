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
  int zone, catIdx, chIdx, hdrIdx; /* zone 0 categories, 1 channels, 2 the header's buttons */
  int list[MAXL], nlist; char listCat[24]; unsigned listGen;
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
  if (app_rtl()) { char r[64]; size_t q = 0; for (size_t i = 0; g[i] && q + 3 < sizeof r; i++) { if (g[i] == ',') { r[q++] = (char)0xd9; r[q++] = (char)0xac; } else { r[q++] = (char)0xd9; r[q++] = (char)(0xa0 + (g[i] - '0')); } } r[q] = 0; snprintf(out, cap, "%s", r); } else snprintf(out, cap, "%s", g); }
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
static int hub_nrec(int *out, int max) { return xt_ch_in_cat("__rec", out, max); }
static void ask_pin(int cat) { if (!xt_pin_set()) { toast(T("Set a code for the adult categories in Settings \xe2\x80\xba Live TV"), 3000, NULL); return; } X.pinOn = 1; X.pin[0] = 0; X.pinCat = cat; X.pinBad = 0; }
static void open_digits(void) {
  int num = atoi(X.digits); X.digits[0] = 0; if (num <= 0) { if (prevSid) xlive_play_sid(prevSid, player_open()); return; } /* (0 alone: the last channel) */
  int i = xt_ch_by_num(num); if (i < 0) { toast(T("No channel with that number"), 1800, NULL); return; } xlive_play_sid(xt_ch(i)->sid, player_open()); }
static void text_in(const char *t) {
  if (X.pinOn) { for (const char *p = t; *p; p++) if (*p >= '0' && *p <= '9' && strlen(X.pin) < 8) { size_t n = strlen(X.pin); X.pin[n] = *p; X.pin[n + 1] = 0; } else if (*p == '\b' && X.pin[0]) X.pin[strlen(X.pin) - 1] = 0; return; }
  if (X.mode == M_HUB && !xt_ready()) return;
  for (const char *p = t; *p; p++) if (*p >= '0' && *p <= '9' && strlen(X.digits) < 5) { size_t n = strlen(X.digits); X.digits[n] = *p; X.digits[n + 1] = 0; X.digitsAt = app_now(); } }
static int key(int k) {
  if (X.pinOn) { if (k == K_BACK) { X.pinOn = 0; return 1; }
    if (k == K_OK) { if (xt_pin_ok(X.pin)) { X.pinOn = 0; X.listCat[0] = 0; list_make(); toast(T("Adult categories open until the app closes"), 2200, NULL); } else { X.pinBad = app_now(); X.pin[0] = 0; } return 1; }
    return 1; }
  if (k == K_YELLOW || k == K_LAST) { if (prevSid) xlive_play_sid(prevSid, 0); return 1; }
  if (!xt_has()) { if (k == K_OK) { settings_open_live(); return 1; } if (k == K_UP) { topnav_focus(); return 1; } return k != K_BACK ? 1 : 0; }
  if (X.mode == M_HUB) {
    int rec[30]; int nr = hub_nrec(rec, 30);
    if (k == K_UP) { if (X.hubRow == 1) { X.hubRow = 0; sound_focus(); } else topnav_focus(); return 1; }
    if (k == K_DOWN) { if (X.hubRow == 0 && nr) { X.hubRow = 1; if (X.recCol >= nr) X.recCol = nr - 1; sound_focus(); } return 1; }
    if (k == K_LEFT || k == K_RIGHT) { int d = k == K_RIGHT ? 1 : -1; if (X.hubRow == 0) { int c = X.hubCol + d; if (c >= 0 && c < 3) { X.hubCol = c; sound_focus(); } } else { int c = X.recCol + d; if (c >= 0 && c < (nr < 5 ? nr : 5)) { X.recCol = c; sound_focus(); } } return 1; }
    if (k == K_OK) { if (X.hubRow == 0) { if (X.hubCol == 0) to_channels(); else open_board(X.hubCol == 1 ? XT_VOD : XT_SER); } else if (X.recCol < nr) play_list(rec, nr, X.recCol); return 1; }
    return 0; }
  if (X.mode == M_GUIDE) {
    if (k == K_BACK) { X.mode = M_CH; X.zone = 2; return 1; }
    if (k == K_UP) { if (X.gRow > 0) { X.gRow--; X.gCol = 0; sound_focus(); } return 1; }
    if (k == K_DOWN) { if (X.gRow + 1 < X.nlist) { X.gRow++; X.gCol = 0; sound_focus(); } return 1; }
    if (k == K_LEFT || k == K_RIGHT) { int d = k == K_RIGHT ? 1 : -1; const XtEpg *e = X.gRow < X.nlist ? xt_epg(xt_ch(X.list[X.gRow])->sid) : NULL; int n = e && e->state == 1 ? e->n : 1; int c = X.gCol + d; if (c >= 0 && c < n) { X.gCol = c; sound_focus(); } return 1; }
    if (k == K_OK) { if (X.gRow < X.nlist) play_list(X.list, X.nlist, X.gRow); return 1; }
    return 1; }
  /* the channels */
  if (k == K_BACK) { if (X.zone != 1) { X.zone = 1; return 1; } X.mode = M_HUB; return 1; }
  if (X.zone == 2) { /* the header's buttons: the guide, search */
    if (k == K_DOWN) { X.zone = 1; sound_focus(); return 1; }
    if (k == K_LEFT || k == K_RIGHT) { int c = X.hdrIdx + (k == K_RIGHT ? -1 : 1); if (c >= 0 && c < 2) { X.hdrIdx = c; sound_focus(); } return 1; } /* (they read from the far side) */
    if (k == K_OK) { if (X.hdrIdx == 0) { X.mode = M_GUIDE; X.gRow = X.chIdx; X.gCol = 0; } else app_go(SCR_SEARCH, NULL, 0); sound_play(SND_TAB); return 1; }
    if (k == K_UP) { topnav_focus(); return 1; }
    return 1; }
  if (k == K_LEFT) { if (X.zone == 1) { X.zone = 0; sound_focus(); } return 1; } /* (the keys come in reading order: the categories are at its start, back from the channels) */
  if (k == K_RIGHT) { if (X.zone == 0) { X.zone = 1; sound_focus(); } return 1; }
  if (k == K_UP || k == K_DOWN) { int d = k == K_DOWN ? 1 : -1;
    if (X.zone == 0) { int c = X.catIdx + d; if (c < 0) { X.zone = 2; sound_focus(); return 1; } if (c < ncats()) { X.catIdx = c; list_make(); sound_focus(); } return 1; }
    int c = X.chIdx + d; if (c < 0) { X.zone = 2; sound_focus(); return 1; } if (c < X.nlist) { X.chIdx = c; sound_focus(); } return 1; }
  if (k == K_OK) { if (X.zone == 0) { int lk = 0; cat_id_at(X.catIdx, NULL, NULL, &lk); if (lk) ask_pin(X.catIdx); else { X.zone = 1; sound_focus(); } return 1; }
    if (cur_ch()) { X.okPending = 1; X.okAt = app_now(); } return 1; }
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
  snprintf(t, sizeof t, "%s", T1("Account: {n}", "n", in.name)); CHIP(t, !strcasecmp(in.status, "Active") || !in.status[0]);
  if (in.days >= 0) { snprintf(n, sizeof n, "%d", in.days); sx(n, m, sizeof m); snprintf(t, sizeof t, "%s", T1("Ends in {n} days", "n", m)); } else snprintf(t, sizeof t, "%s", T("No end date")); CHIP(t, 0);
  if (in.maxc > 0) { snprintf(n, sizeof n, "%d", in.active); sx(n, m, sizeof m); snprintf(a1, sizeof a1, "%d", in.maxc); char a2[40]; sx(a1, a2, sizeof a2); snprintf(t, sizeof t, "%s", T2("Devices: {n} of {m}", "n", m, "m", a2)); CHIP(t, 0); }
  { char ag[80]; ago(in.updated, ag, sizeof ag); snprintf(t, sizeof t, "%s", T1("Last update: {t}", "t", ag)); CHIP(t, 0); }
  #undef CHIP
  /* watched lately */
  int rec[30]; int nr = hub_nrec(rec, 30); if (!nr) return; if (nr > 5) nr = 5;
  text_draw(T("Recently watched"), tx, 860, 38, 800, WHITE_A(255), 0, 0, al);
  float cw = 300, ch = 128, cg = 26; for (int i = 0; i < nr; i++) { const XtCh *c = xt_ch(rec[i]); float x = RX(74 + i * (cw + cg), cw), yy = 926; int f = X.hubRow == 1 && X.recCol == i;
    gfx_rrect(x, yy, cw, ch, 18, f ? RGB(255, 255, 255) : RGB(28, 28, 36)); gfx_ring(x, yy, cw, ch, 18, 1.5f, WHITE_A(f ? 0 : 22));
    float ls = 84, lx = rtl() ? x + cw - 22 - ls : x + 22; logo_box(c, lx, yy + 22, ls, 16, 1);
    float tx2 = rtl() ? lx - 18 : lx + ls + 18, tw = cw - ls - 62; int ta = rtl() ? ALIGN_RIGHT : ALIGN_LEFT; uint32_t fg = f ? RGB(20, 20, 20) : WHITE_A(255), sg = f ? RGB(90, 90, 90) : WHITE_A(150);
    text_draw_wrapped(c->name, tx2, yy + 12, tw, 2, 23, 700, fg, 0, ta, 28); float pr = 0; const XtProg *p = xt_now(c->sid, &pr); text_draw(p ? p->title : "", tx2, yy + 70, 19, 500, sg, 0, tw, ta); /* (a long name on two lines: "8K: beIN SPORTS 1" whole) */
    float bx = rtl() ? tx2 - tw : tx2; gfx_rrect(bx, yy + 104, tw, 5, 2.5f, f ? RGBA(0, 0, 0, 40) : WHITE_A(40)); if (pr > 0) gfx_rrect(rtl() ? bx + tw * (1 - pr) : bx, yy + 104, tw * pr, 5, 2.5f, f ? RGB(229, 9, 20) : WHITE_A(230)); } }

static void draw_header(const char *title) {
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
static void draw_channels(void) {
  gfx_rect(0, 0, SB_W, SB_H, RGB(11, 11, 16)); draw_header(T("Channels")); list_make(); float dt = app_dt(); int al = rtl() ? ALIGN_RIGHT : ALIGN_LEFT;
  /* the categories, on the reading side */
  float cxw = 330, cx = RX(1534 - (rtl() ? 0 : 0), cxw); if (!rtl()) cx = 56; else cx = SB_W - 56 - cxw; float rowH = 78, top = 136;
  int nc = ncats(); float wantC = X.catIdx * rowH - 3 * rowH; if (wantC < 0) wantC = 0; X.catOff += (wantC - X.catOff) * fminf(1, dt * 10);
  gfx_clip_push(cx - 10, top - 6, cxw + 20, SB_H - top - 90);
  for (int i = 0; i < nc; i++) { float y = top + i * rowH - X.catOff; if (y < top - rowH || y > SB_H) continue; const char *nm = ""; int cnt = 0, lk = 0; cat_id_at(i, &nm, &cnt, &lk); int f = X.catIdx == i;
    if (f) gfx_rrect(cx, y, cxw, 68, 16, X.zone == 0 ? WHITE_A(255) : RGBA(255, 255, 255, 26)); uint32_t fg = f && X.zone == 0 ? RGB(20, 20, 20) : WHITE_A(f ? 255 : 215), sg = f && X.zone == 0 ? RGB(110, 110, 110) : WHITE_A(120);
    float ix = rtl() ? cx + cxw - 58 : cx + 22; icon_draw(lk ? "pf_lock" : cat_icon(i, nm), ix, y + 17, 36, i == 0 ? RGB(255, 200, 40) : fg);
    text_draw(nm, rtl() ? ix - 18 : ix + 54, y + 34 - text_line_height(28) / 2.0f, 28, 700, fg, 0, cxw - 150, al);
    char c1[24], c2[24]; snprintf(c1, sizeof c1, "%d", cnt); sx(c1, c2, sizeof c2); text_draw(c2, rtl() ? cx + 24 : cx + cxw - 24, y + 34 - text_line_height(22) / 2.0f, 22, 500, sg, 0, 0, rtl() ? ALIGN_LEFT : ALIGN_RIGHT); }
  gfx_clip_pop();
  /* the channels, in the middle */
  float lw = 650, lx = rtl() ? cx - 34 - lw : cx + cxw + 34, rh = 104, rg = 12; float wantL = X.chIdx * (rh + rg) - 2 * (rh + rg); if (wantL < 0) wantL = 0; X.chOff += (wantL - X.chOff) * fminf(1, dt * 10);
  { int lk = 0; cat_id_at(X.catIdx, NULL, NULL, &lk); if (lk) { text_draw(T("This category is locked"), lx + lw / 2, 300, 32, 700, WHITE_A(230), 0, lw, ALIGN_CENTER); text_draw(T("OK on it, then the code"), lx + lw / 2, 350, 24, 500, WHITE_A(150), 0, lw, ALIGN_CENTER); }
    else if (!X.nlist) text_draw(X.catIdx == 0 ? T("Hold OK on a channel to add it here") : T("No channels here yet"), lx + lw / 2, 300, 28, 600, WHITE_A(170), 0, lw, ALIGN_CENTER); }
  gfx_clip_push(lx - 14, top - 8, lw + 28, SB_H - top - 90);
  for (int i = 0; i < X.nlist; i++) { float y = top + i * (rh + rg) - X.chOff; if (y < top - rh - rg || y > SB_H - 80) continue; const XtCh *c = xt_ch(X.list[i]); int f = X.chIdx == i && X.zone == 1;
    float rx = lx, rw = lw; if (f) { rx -= 10; rw += 20; } gfx_rrect(rx, y - (f ? 6 : 0), rw, rh + (f ? 12 : 0), 18, f ? WHITE_A(255) : RGBA(255, 255, 255, 14));
    uint32_t fg = f ? RGB(18, 18, 18) : WHITE_A(250), sg = f ? RGB(90, 90, 90) : WHITE_A(140);
    char n1[16], n2[24]; snprintf(n1, sizeof n1, "%d", c->num); sx(n1, n2, sizeof n2); text_draw(n2, rtl() ? rx + rw - 30 : rx + 30, y + rh / 2 - text_line_height(24) / 2.0f, 24, 600, sg, 0, 0, al);
    float ls = 76, lgx = rtl() ? rx + rw - 120 - ls : rx + 120; logo_box(c, lgx, y + (rh - ls) / 2, ls, 16, 1);
    float tx = rtl() ? lgx - 22 : lgx + ls + 22, tw = rw - 120 - ls - 22 - 70; text_draw(c->name, tx, y + 18, 28, 800, fg, 0, tw, al);
    float pr = 0; const XtProg *p = xt_now(c->sid, &pr); text_draw(p ? p->title : "", tx, y + 52, 22, 500, sg, 0, tw, al);
    float bw = tw, bx = rtl() ? tx - bw : tx; gfx_rrect(bx, y + rh - 22, bw, 5, 2.5f, f ? RGBA(0, 0, 0, 30) : WHITE_A(36)); if (pr > 0) gfx_rrect(rtl() ? bx + bw * (1 - pr) : bx, y + rh - 22, bw * pr, 5, 2.5f, f ? RGB(229, 9, 20) : WHITE_A(220));
    if (xt_fav(c->sid)) icon_draw("star", rtl() ? rx + 26 : rx + rw - 26 - 30, y + rh / 2 - 15, 30, RGB(255, 196, 0)); }
  gfx_clip_pop();
  /* the focused channel: its picture and what is on, on the far side */
  const XtCh *c = cur_ch(); float pw = 720, ph = 405, px = rtl() ? 72 : SB_W - 72 - pw, py = 140;
  if (c) { Item it; xt_ch_item(c, &it);
    /* its picture only once the remote has rested on it a second (moving down the list, none starts: no load, no
       black between channels); until then its logo on a calm ground, over the last picture as that one fades */
    static int dwSid; static double dwAt; if (c->sid != dwSid) { dwSid = c->sid; dwAt = app_now(); }
    int rested = app_now() - dwAt >= 1.0 && app_idle() >= 0.9;
    if (rested && !app_overlay && !topNav.active && X.mode == M_CH) lpk_want(&it, px, py, pw, ph);
    lpk_draw(it.id, "", px, py, pw, ph, 26, 1, RGB(34, 37, 50), RGB(18, 20, 28));
    { static float la; float want = lpk_state(it.id, NULL, 0) == 2 ? 0 : 1; la += (want - la) * fminf(1, app_dt() * (want > la ? 14 : 5)); /* (the logo leaves as the picture comes in, comes back at once on a move) */
      if (la > 0.01f) { float ls = 168; gfx_opacity_push(la); logo_box(c, px + (pw - ls) / 2, py + (ph - ls) / 2 - 10, ls, 34, 1); gfx_opacity_pop(); } }
    gfx_ring(px, py, pw, ph, 26, 2, WHITE_A(46));
    float tgx = rtl() ? px + pw - 26 - 70 : px + 26; live_tag(tgx, py + 24); char q[16] = ""; if (lpk_state(it.id, q, sizeof q) == 2 && q[0]) { float qw = text_width(q, 20, 800, 0) + 22, qx = rtl() ? tgx - 12 - qw : tgx + 82; gfx_rrect(qx, py + 24, qw, 30, 6, BLACK_A(160)); text_draw(q, qx + qw / 2, py + 39 - text_line_height(20) / 2.0f, 20, 800, WHITE_A(255), 0, 0, ALIGN_CENTER); }
    float pr = 0; const XtProg *p = xt_now(c->sid, &pr), *nx = xt_next(c->sid);
    if (p) { float ow = text_width(p->title, 26, 700, 0) + 40; if (ow > pw - 60) ow = pw - 60; float ox = rtl() ? px + pw - 24 - ow : px + 24; gfx_rrect(ox, py + ph - 76, ow, 52, 12, BLACK_A(170)); text_draw(p->title, ox + ow / 2, py + ph - 50 - text_line_height(26) / 2.0f, 26, 700, WHITE_A(255), 0, ow - 30, ALIGN_CENTER); }
    float iy = py + ph + 30, ix = rtl() ? px + pw : px; float ls = 52; logo_box(c, rtl() ? ix - ls : ix, iy, ls, 12, 1);
    char n1[16], n2[24], ln[200]; snprintf(n1, sizeof n1, "%d", c->num); sx(n1, n2, sizeof n2); snprintf(ln, sizeof ln, "%s \xc2\xb7 %s", c->name, n2);
    text_draw(ln, rtl() ? ix - ls - 16 : ix + ls + 16, iy + 26 - text_line_height(26) / 2.0f, 26, 600, WHITE_A(200), 0, pw - ls - 20, al);
    text_draw(p ? p->title : c->name, rtl() ? ix : ix, iy + 72, 46, 800, WHITE_A(255), -0.3f, pw, al);
    if (p) { char a[32], b[32]; hm(p->st, a, sizeof a); hm(p->en, b, sizeof b); float ty = iy + 152; float aw = text_width(a, 22, 500, 0), bw = text_width(b, 22, 500, 0);
      text_draw(a, rtl() ? ix : ix, ty, 22, 500, WHITE_A(200), 0, 0, al); text_draw(b, rtl() ? px : px + pw, ty, 22, 500, WHITE_A(200), 0, 0, rtl() ? ALIGN_LEFT : ALIGN_RIGHT);
      float bx0 = px + (rtl() ? bw + 20 : aw + 20), bx1 = px + pw - (rtl() ? aw + 20 : bw + 20), by = ty + text_line_height(22) / 2.0f - 3; gfx_rrect(bx0, by, bx1 - bx0, 6, 3, WHITE_A(50)); float fill = (bx1 - bx0) * pr; gfx_rrect(rtl() ? bx1 - fill : bx0, by, fill, 6, 3, RGB(229, 9, 20));
      if (p->desc[0]) text_draw_wrapped(p->desc, rtl() ? ix : ix, ty + 46, pw, 2, 24, 500, WHITE_A(190), 0, al, 36); }
    else text_draw(T("No guide for this channel"), ix, iy + 152, 24, 500, WHITE_A(150), 0, pw, al);
    float ny = iy + 270; gfx_rrect(px, ny, pw, 120, 18, RGBA(255, 255, 255, 14));
    if (nx) { char a[32], ln2[220]; hm(nx->st, a, sizeof a); snprintf(ln2, sizeof ln2, "%s %s", T("Next:"), nx->title); text_draw(ln2, rtl() ? px + pw - 26 : px + 26, ny + 22, 26, 800, WHITE_A(240), 0, pw - 200, al); text_draw(a, rtl() ? px + 26 : px + pw - 26, ny + 24, 22, 500, WHITE_A(170), 0, 0, rtl() ? ALIGN_LEFT : ALIGN_RIGHT);
      const XtEpg *e = xt_epg(c->sid); const XtProg *n2p = NULL; for (int q = 0; e && q < e->n; q++) if (e->p[q].st > nx->st) { n2p = &e->p[q]; break; }
      if (n2p) { hm(n2p->st, a, sizeof a); text_draw(n2p->title, rtl() ? px + pw - 26 : px + 26, ny + 68, 24, 600, WHITE_A(200), 0, pw - 200, al); text_draw(a, rtl() ? px + 26 : px + pw - 26, ny + 70, 22, 500, WHITE_A(150), 0, 0, rtl() ? ALIGN_LEFT : ALIGN_RIGHT); } }
    else text_draw(T("Nothing more in the guide"), rtl() ? px + pw - 26 : px + 26, ny + 44, 24, 500, WHITE_A(150), 0, pw - 52, al); }
  /* the keys, at the foot */
  static const char *const KK[4][2] = { { "OK", "Full screen" }, { "\xe2\x96\xb2\xe2\x96\xbc", "Switch" }, { "Long press", "Favorite" }, { "0-9", "Channel number" } };
  float fx = rtl() ? SB_W - 72 : 72; (void)fx; float hx = rtl() ? 72 + 0 : SB_W - 72; (void)hx; float kx = rtl() ? px + pw : px;
  for (int i = 0; i < 4; i++) { const char *kk = i == 2 ? T(KK[i][0]) : KK[i][0]; char kd[24]; if (i == 3) sx(kk, kd, sizeof kd); else snprintf(kd, sizeof kd, "%s", kk); const char *lb = T(KK[i][1]);
    float kw = text_width(kd, 19, 700, 0) + 20, lbw = text_width(lb, 20, 500, 0), tot = kw + 10 + lbw; float x0 = rtl() ? kx - tot : kx;
    float kxp = rtl() ? x0 + tot - kw : x0; gfx_rrect(kxp, SB_H - 64, kw, 34, 8, WHITE_A(30)); gfx_ring(kxp, SB_H - 64, kw, 34, 8, 1.5f, WHITE_A(60)); text_draw(kd, kxp + kw / 2, SB_H - 47 - text_line_height(19) / 2.0f, 19, 700, WHITE_A(230), 0, 0, ALIGN_CENTER);
    text_draw(lb, rtl() ? kxp - 10 : kxp + kw + 10, SB_H - 47 - text_line_height(20) / 2.0f, 20, 500, WHITE_A(160), 0, 0, al); kx += rtl() ? -(tot + 24) : tot + 24; } }

static void draw_guide(void) {
  gfx_rect(0, 0, SB_W, SB_H, RGB(11, 11, 16)); draw_header(T("TV guide")); list_make(); int al = rtl() ? ALIGN_RIGHT : ALIGN_LEFT;
  time_t now = time(NULL), t0 = now - now % 1800; float colW = 300, chW = 360, top = 210, rh = 96; int slots = (int)((SB_W - 144 - chW) / colW);
  float gx = rtl() ? 72 : 72 + chW, gw = SB_W - 144 - chW; double span = slots * 1800.0;
  for (int s = 0; s <= slots; s++) { char a[32]; hm(t0 + s * 1800, a, sizeof a); float x = rtl() ? gx + gw - s * colW : gx + s * colW; text_draw(a, x, 150, 22, 600, WHITE_A(170), 0, 0, rtl() ? ALIGN_RIGHT : ALIGN_LEFT); gfx_rect(x, 186, 1.5f, SB_H - 280, WHITE_A(24)); }
  { float nx = (float)((now - t0) / span) * gw; float x = rtl() ? gx + gw - nx : gx + nx; gfx_rect(x - 1.5f, 186, 3, SB_H - 280, RGB(229, 9, 20)); }
  int first = X.gRow - 3; if (first < 0) first = 0;
  for (int r = 0; r < 8 && first + r < X.nlist; r++) { int i = first + r; const XtCh *c = xt_ch(X.list[i]); float y = top + r * (rh + 10); int fr = i == X.gRow;
    float cxp = rtl() ? SB_W - 72 - chW : 72; gfx_rrect(cxp, y, chW - 16, rh, 14, fr ? RGBA(255, 255, 255, 34) : RGBA(255, 255, 255, 12)); logo_box(c, rtl() ? cxp + chW - 16 - 16 - 64 : cxp + 16, y + 16, 64, 12, 1);
    text_draw(c->name, rtl() ? cxp + chW - 16 - 96 : cxp + 96, y + rh / 2 - text_line_height(26) / 2.0f, 26, 700, WHITE_A(240), 0, chW - 130, al);
    const XtEpg *e = xt_epg(c->sid); if (!e || e->state != 1) { gfx_rrect(gx, y, gw, rh, 14, RGBA(255, 255, 255, 8)); text_draw(e && e->state == 0 ? T("Loading\xe2\x80\xa6") : T("No guide"), rtl() ? gx + gw - 20 : gx + 20, y + rh / 2 - text_line_height(22) / 2.0f, 22, 500, WHITE_A(130), 0, 0, al); continue; }
    for (int q = 0; q < e->n; q++) { const XtProg *p = &e->p[q]; double a = difftime(p->st, t0), b = difftime(p->en, t0); if (b <= 0 || a >= span) continue; if (a < 0) a = 0; if (b > span) b = span;
      float x0 = (float)(a / span) * gw, x1 = (float)(b / span) * gw, bx = rtl() ? gx + gw - x1 : gx + x0, bw = x1 - x0 - 6; int f = fr && q == X.gCol; if (bw < 8) continue;
      gfx_rrect(bx, y, bw, rh, 12, f ? WHITE_A(255) : p->st <= now && now < p->en ? RGBA(229, 9, 20, 70) : RGBA(255, 255, 255, 20));
      char a1[32]; hm(p->st, a1, sizeof a1); uint32_t fg = f ? RGB(18, 18, 18) : WHITE_A(240);
      text_draw(p->title, rtl() ? bx + bw - 14 : bx + 14, y + 18, 24, 700, fg, 0, bw - 28, al); text_draw(a1, rtl() ? bx + bw - 14 : bx + 14, y + 54, 20, 500, f ? RGB(90, 90, 90) : WHITE_A(150), 0, bw - 28, al); } } }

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
  { static int was; static double offAt; int po = player_open(); if (po) { was = 1; offAt = 0; } else if (was) { if (!offAt) offAt = app_now(); else if (app_now() - offAt > 0.5) { was = 0; fprintf(stderr, "[xlive] back from the player\n"); } } } /* (the page itself again, the player gone half a second) */
  if (X.okPending) { if (!app_ok_down()) { X.okPending = 0; if (cur_ch() && X.mode == M_CH) play_list(X.list, X.nlist, X.chIdx); }
    else if (app_now() - X.okAt > 0.6) { X.okPending = 0; const XtCh *c = cur_ch(); if (c) { int on = !xt_fav(c->sid); xt_fav_set(c->sid, on); sound_play(SND_TOGGLE); fprintf(stderr, "[xlive] favourite %s\n", on ? "on" : "off"); toast(on ? T("Added to favorites") : T("Removed from favorites"), 1800, NULL); } } } }
void xlive_ok_held(void) { if (!X.okPending) return; X.okPending = 0; const XtCh *c = cur_ch(); if (!c) return; int on = !xt_fav(c->sid); xt_fav_set(c->sid, on); sound_play(SND_TOGGLE); fprintf(stderr, "[xlive] favourite %s\n", on ? "on" : "off"); toast(on ? T("Added to favorites") : T("Removed from favorites"), 1800, NULL); }
static void enter(const void *p) { (void)p; xt_watch_frames(); xt_want(); if (!app_came_back()) { X.mode = M_HUB; X.hubRow = 0; X.hubCol = 0; } X.enterAt = app_now(); X.pinOn = 0; board_home_set_type(""); }
static void leave(void) { X.okPending = 0; X.digits[0] = 0; }
int xlive_bar_hidden(void) { return SCR == SCR_LIVE && X.mode != M_HUB; }
/* a channel number typed: it opens 1.6 s after the last digit, over a channel playing full screen too (the page's own tick rests then) */
void xlive_digits_tick(void) { if (X.digits[0] && app_now() - X.digitsAt > 1.6) open_digits(); }
int xlive_key_digit(const char *t) { text_in(t); return 1; }
Screen xliveScreen = { enter, leave, key, tick, draw, NULL, NULL, text_in, NULL, NULL };
