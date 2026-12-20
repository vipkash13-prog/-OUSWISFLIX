/* OUSWISFLIX: two Live TV channels at once (the user's own Xtream account). From the player on a channel (its «Two
   channels» button, or the blue key) a second channel of the same category is picked; it plays in a small picture over
   the main one, or the screen splits in two, and one of them is heard at a time.
   - The remote, while both play: Left / Right pick the picture on that side (its sound and the white frame go to it);
     OK on the small one picked makes it the big one (the big one goes small), OK on the big one picked splits the
     screen in two (or back); Up / Down change the channel of the one picked; Back goes back to one channel: the one
     picked (the small one picked: it becomes the main channel).
   - Its own light player (core/video2.h): 720p at most, a small buffer, its sound not even decoded unless heard. The
     main picture is never touched but for its sound and, split, its place.
   - The number of connections a source writes in its account answer is not trusted (many say 1 and play two): the
     second one is always tried. A second channel that sends no picture, or stops again and again, closes with a
     clear message; the main one stopping a moment is the player's to load again, and the second one stays. Never a
     frozen screen: nothing here waits. */
#include "screens/dualview.h"
#include "core/video2.h"
#include "core/xtream.h"
#include "core/live.h"
#include "core/app.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/icon.h"
#include "ui/sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* where the platform has no second player (the Mac preview, webOS): none, said plainly */
__attribute__((weak)) int video2_available(void) { return 0; }
__attribute__((weak)) void video2_load(const char *url) { (void)url; }
__attribute__((weak)) void video2_stop(void) {}
__attribute__((weak)) void video2_sound(int on) { (void)on; }
__attribute__((weak)) void video2_place(float x, float y, float w, float h) { (void)x; (void)y; (void)w; (void)h; }
__attribute__((weak)) void video2_pump(void) {}
__attribute__((weak)) VidState video2_state(void) { return VID_IDLE; }
__attribute__((weak)) int video2_first(void) { return 0; }
__attribute__((weak)) int video2_height(void) { return 0; }
__attribute__((weak)) const char *video2_error(void) { return ""; }
__attribute__((weak)) void video_main_audio(int on) { (void)on; }

#define GIVEUP 15.0   /* loading this long with no picture: the other address, then none */
#define WATCH 30.0    /* the main picture stopping this soon after the second one starts: the account allows one connection */

static struct {
  int on, split, snd, sid, mainSid, ext, shown, started, reloads, swapping; /* swapping: the second one made big, the main player switching to it; the old main one loads in the small picture once it plays */ /* snd: 1 the second one heard; ext: 0 .ts, 1 .m3u8; reloads: a stream that stopped, loaded again (twice at most) */
  double t0, watchUntil, hintAt, swapAt; int mainWasPlaying; char cat[24]; /* cat: the category the second one was picked in (its Up / Down go along it) */
} D;

int dual_on(void) { return D.on; }
int dual_split(void) { return D.on && D.split; }

static int rtl(void) { return app_rtl(); }
/* the boxes, in layout units: split, the main one on the reading side and the second on the far side, side by side with
   a gap (the frames go round them, outside); the small picture at the far side's top. The second picture is a view of
   the window, over everything the app draws: nothing of the app's is drawn on it, the frame and the names go round it */
#define SPW 924.0f
#define SPH 520.0f
#define SPM 24.0f
static void second_box(float *r) {
  if (D.split) { r[0] = rtl() ? SPM : SB_W - SPM - SPW; r[1] = (SB_H - SPH) / 2; r[2] = SPW; r[3] = SPH; return; }
  float w = 576, h = 324, m = 56; r[0] = rtl() ? m : SB_W - m - w; r[1] = m; r[2] = w; r[3] = h; }
static void main_box(float *r) {
  if (D.split) { r[0] = rtl() ? SB_W - SPM - SPW : SPM; r[1] = (SB_H - SPH) / 2; r[2] = SPW; r[3] = SPH; return; }
  r[0] = 0; r[1] = 0; r[2] = SB_W; r[3] = SB_H; }
int dual_main_box(float *x, float *y, float *w, float *h) { if (!dual_split()) return 0; float r[4]; main_box(r); *x = r[0]; *y = r[1]; *w = r[2]; *h = r[3]; return 1; }

static const XtCh *ch_of(int sid) { int i = sid ? xt_ch_by_sid(sid) : -1; return i >= 0 ? xt_ch(i) : NULL; }
static void place_all(void) {
  float r[4]; second_box(r); video2_place(r[0], r[1], r[2], r[3]);
  extern void player_reapply_window(void); player_reapply_window(); /* (the main picture: its half, or the whole screen again) */ }
static void load_second(void) {
  char url[1400]; if (!xt_live_url(D.sid, D.ext ? "m3u8" : "ts", url, sizeof url)) { url[0] = 0; }
  D.t0 = app_now(); D.shown = 0; D.watchUntil = D.t0 + WATCH; D.mainWasPlaying = video_state() == VID_PLAYING;
  fprintf(stderr, "[dual] second channel loading (%s)\n", D.ext ? "HLS" : "TS"); /* (never the address: it carries the account) */
  video2_load(url); video2_sound(D.snd); }
static void set_sound(int second) {
  if (D.snd == second) return;
  D.snd = second; video2_sound(second); video_main_audio(!second); sound_play(SND_TOGGLE);
  fprintf(stderr, "[dual] sound: %s\n", second ? "second" : "main"); }

void dual_stop(const char *why) {
  if (!D.on) return; video2_stop(); if (D.snd) video_main_audio(1);
  int split = D.split; memset(&D, 0, sizeof D);
  fprintf(stderr, "[dual] back to one channel (%s)\n", why ? why : "");
  if (split) { extern void player_reapply_window(void); player_reapply_window(); } }
static void fail(const char *msg, const char *why) { dual_stop(why); toast(msg, 6500, LIVE_TOAST); }

void dual_start(int sid, int mainSid) {
  if (D.on) dual_stop("another second channel");
  if (!video2_available()) { toast(T("This TV can't play two channels together"), 4000, NULL); return; }
  XtInfo in; xt_info(&in);
  /* (the number the server writes in its account answer is not trusted: many sources say 1 and play two; the second one is
     tried, and only a real failure, its own or the main one's, says so) */
  if (!sid || sid == mainSid || !ch_of(sid)) return;
  memset(&D, 0, sizeof D); D.on = 1; D.sid = sid; D.mainSid = mainSid; D.hintAt = app_now();
  fprintf(stderr, "[dual] two channels: the second one picked (the server's answer says %d connections: tried all the same)\n", in.maxc);
  place_all(); load_second(); sound_play(SND_PLAY); }

/* Up / Down on the second one heard: the next or the one before in the main channel's line-up (the main one skipped) */
static int cat_list(const char *cid, int *out, int max);
static void second_zap(int dir) {
  if (D.cat[0]) { static int L[4000]; int n = cat_list(D.cat, L, 4000), at = -1; if (n < 1) return; /* (the category it was picked in) */
    for (int i = 0; i < n; i++) if (xt_ch(L[i])->sid == D.sid) { at = i; break; }
    for (int k = 1; k <= n; k++) { int i = ((at < 0 ? 0 : at) + dir * k + n * 4) % n; int s = xt_ch(L[i])->sid;
      if (s && s != D.mainSid && s != D.sid) { video2_stop(); D.sid = s; D.ext = 0; D.reloads = 0; D.started = 0; fprintf(stderr, "[dual] second channel: the %s one\n", dir > 0 ? "next" : "previous"); place_all(); load_second(); sound_focus(); return; } }
    return; }
  int n = live_lineup_n(); if (n < 2) return; char cur[24]; snprintf(cur, sizeof cur, "xtl:%d", D.sid); int at = -1;
  for (int i = 0; i < n; i++) { const LiveCh *c = live_lineup_item(i); if (c && !strcmp(c->id, cur)) { at = i; break; } }
  for (int k = 1; k < n; k++) { int i = ((at < 0 ? 0 : at) + dir * k + n * 4) % n; const LiveCh *c = live_lineup_item(i); int s = c ? xt_sid_of(c->id) : 0;
    if (s && s != D.mainSid && s != D.sid) { video2_stop(); D.sid = s; D.ext = 0; D.reloads = 0; D.started = 0; fprintf(stderr, "[dual] second channel: the %s one\n", dir > 0 ? "next" : "previous"); place_all(); load_second(); sound_focus(); return; } } }

/* OK on the small one (it is the one picked: heard, framed): it becomes the big one and the big one goes small. The main
   player switches to it (as a channel switched to), the second player lets go of it first (never three streams of the
   source at once), and loads the old big one once the main one plays its new channel */
static void make_big(void) {
  int a = D.mainSid, b = D.sid; if (!a || !b) return;
  video2_stop(); D.started = 0; D.shown = 0; D.ext = 0; D.reloads = 0;
  if (D.snd) { D.snd = 0; video2_sound(0); video_main_audio(1); }
  D.sid = a; D.mainSid = b; D.split = 0; D.swapping = 1; D.swapAt = app_now(); D.hintAt = app_now();
  fprintf(stderr, "[dual] the small one made big (the big one goes small)\n"); place_all(); sound_play(SND_TAB);
  extern void xlive_play_sid(int, int); xlive_play_sid(b, 1); }

/* ---- the second channel's picker: every category of the account (Favourites, Recent, then its own), the channels of
   the one opened (read from the lists already in memory, a category at a time: nothing waits), the main one left out.
   Opened on the main channel's own category ---- */
#define PKMAX 4000
static struct { int on, zone, cat, ch, n; int list[PKMAX]; char listCat[24]; unsigned gen; } K; /* zone 0 the categories, 1 the channels */
int dual_picking(void) { return K.on; }
static int pk_ncats(void) { return 2 + xt_ncat(XT_LIVE); }
static const char *pk_cat(int i, const char **name, int *count, int *locked) {
  static char nm[96]; if (locked) *locked = 0;
  if (i == 0) { if (name) *name = T("Favorites"); if (count) *count = xt_nfav(); return "__fav"; }
  if (i == 1) { if (name) *name = T("Recently watched"); if (count) *count = xt_nrecent(); return "__rec"; }
  const XtCat *c = xt_cat(XT_LIVE, i - 2); if (!c) return NULL; snprintf(nm, sizeof nm, "%s", c->name); if (name) *name = nm; if (count) *count = c->n; if (locked) *locked = xt_cat_locked(XT_LIVE, c->id); return c->id; }
static int cat_list(const char *cid, int *out, int max) { int lk = strcmp(cid, "__fav") && strcmp(cid, "__rec") && xt_cat_locked(XT_LIVE, cid); return lk ? 0 : xt_ch_in_cat(cid, out, max); }
static void pk_list(void) {
  const char *cid = pk_cat(K.cat, NULL, NULL, NULL); if (!cid) cid = ""; if (!strcmp(K.listCat, cid) && K.gen == xt_gen()) return;
  snprintf(K.listCat, sizeof K.listCat, "%s", cid); K.gen = xt_gen(); int all[PKMAX], n = cat_list(cid, all, PKMAX); K.n = 0;
  for (int i = 0; i < n; i++) if (xt_ch(all[i])->sid != D.mainSid || !D.mainSid) K.list[K.n++] = all[i]; /* (the one playing left out) */
  if (K.ch >= K.n) K.ch = K.n ? K.n - 1 : 0; }
void dual_pick_open(const char *mainId) {
  int ms = mainId ? xt_sid_of(mainId) : 0; if (!ms) return; D.mainSid = ms; /* (kept for the picker: dual_start sets it again) */
  memset(&K, 0, sizeof K); K.on = 1; K.cat = 2; K.zone = 1; int i = xt_ch_by_sid(ms);
  if (i >= 0) for (int c = 2; c < pk_ncats(); c++) { const char *id = pk_cat(c, NULL, NULL, NULL); if (id && !strcmp(id, xt_ch(i)->cat)) { K.cat = c; break; } }
  if (K.cat >= pk_ncats()) K.cat = 0; pk_list(); if (!K.n) K.zone = 0;
  { const char *nm = ""; pk_cat(K.cat, &nm, NULL, NULL); fprintf(stderr, "[dual] picking the second channel (on the main one's category, %d channels; %d categories)\n", K.n, pk_ncats()); }
  sound_play(SND_TAB); }
void dual_pick_key(int k) {
  if (!K.on) return; int toCats = rtl() ? K_RIGHT : K_LEFT, toChs = rtl() ? K_LEFT : K_RIGHT; /* (the categories on the reading side; the player has the remote's own keys) */
  if (k == K_BACK || k == K_BLUE) { if (K.zone == 1 && k == K_BACK) { K.zone = 0; sound_focus(); return; } K.on = 0; fprintf(stderr, "[dual] picker closed\n"); sound_play(SND_TAB); return; }
  if (k == toCats) { if (K.zone) { K.zone = 0; sound_focus(); } return; }
  if (k == toChs) { if (!K.zone && K.n) { K.zone = 1; sound_focus(); } return; }
  if (k == K_UP || k == K_DOWN) { int d = k == K_DOWN ? 1 : -1;
    if (!K.zone) { int c = K.cat + d; if (c >= 0 && c < pk_ncats()) { K.cat = c; K.ch = 0; pk_list(); sound_focus(); } }
    else { int c = K.ch + d; if (c >= 0 && c < K.n) { K.ch = c; sound_focus(); } } return; }
  if (k == K_OK) {
    if (!K.zone) { int lk = 0; pk_cat(K.cat, NULL, NULL, &lk); if (lk) { toast(T("Open the adult categories from the Channels page first"), 3000, NULL); return; }
      pk_list(); fprintf(stderr, "[dual] picker: a category opened (%d channels)\n", K.n); if (K.n) { K.zone = 1; K.ch = 0; sound_focus(); } else toast(T("No channels here yet"), 2000, NULL); return; }
    if (K.ch < K.n) { int sid = xt_ch(K.list[K.ch])->sid; char cat[24]; snprintf(cat, sizeof cat, "%s", K.listCat); K.on = 0; fprintf(stderr, "[dual] picked from the picker\n");
      dual_start(sid, D.mainSid); if (D.on) snprintf(D.cat, sizeof D.cat, "%s", cat); } return; }
}
static void pk_draw(void) {
  if (!K.on) return; pk_list(); int al = rtl() ? ALIGN_RIGHT : ALIGN_LEFT;
  gfx_rect(0, 0, SB_W, SB_H, BLACK_A(200));
  float px = 120, py = 90, pw = SB_W - 240, ph = SB_H - 180; gfx_rrect(px, py, pw, ph, 28, RGBA(22, 22, 28, 250)); gfx_ring(px, py, pw, ph, 28, 1.5f, WHITE_A(30));
  text_draw(T("Pick the second channel"), rtl() ? px + pw - 56 : px + 56, py + 36, 44, 800, WHITE_A(255), 0, pw - 112, al);
  float top = py + 130, rowH = 76, bottom = py + ph - 40; int rows = (int)((bottom - top) / rowH);
  float cw = 560, cx = rtl() ? px + pw - 40 - cw : px + 40, lw = pw - cw - 120, lx = rtl() ? px + 40 : px + 40 + cw + 40;
  /* the categories */
  int nc = pk_ncats(), c0 = K.cat - rows / 2; if (c0 > nc - rows) c0 = nc - rows; if (c0 < 0) c0 = 0;
  for (int i = c0; i < nc && i < c0 + rows; i++) { float y = top + (i - c0) * rowH; const char *nm = ""; int cnt = 0, lk = 0; pk_cat(i, &nm, &cnt, &lk); int f = i == K.cat;
    if (f) gfx_rrect(cx, y, cw, rowH - 8, 16, K.zone == 0 ? WHITE_A(255) : RGBA(255, 255, 255, 30)); uint32_t fg = f && K.zone == 0 ? RGB(18, 18, 18) : WHITE_A(f ? 255 : 210);
    float tx = rtl() ? cx + cw - 24 : cx + 24; if (lk) { icon_draw("pf_lock", rtl() ? tx - 32 : tx, y + 18, 32, fg); tx += rtl() ? -44 : 44; }
    text_draw(nm, tx, y + (rowH - 8) / 2 - text_line_height(28) / 2.0f, 28, 700, fg, 0, cw - 130, al);
    char n1[16]; snprintf(n1, sizeof n1, "%d", cnt < 0 ? 0 : cnt); text_draw(n1, rtl() ? cx + 24 : cx + cw - 24, y + (rowH - 8) / 2 - text_line_height(22) / 2.0f, 22, 500, f && K.zone == 0 ? RGB(110, 110, 110) : WHITE_A(120), 0, 0, rtl() ? ALIGN_LEFT : ALIGN_RIGHT); }
  /* the channels of the one opened */
  if (!K.n) text_draw(T("No channels here yet"), lx + lw / 2, top + 60, 28, 600, WHITE_A(170), 0, lw, ALIGN_CENTER);
  int h0 = K.ch - rows / 2; if (h0 > K.n - rows) h0 = K.n - rows; if (h0 < 0) h0 = 0;
  for (int i = h0; i < K.n && i < h0 + rows; i++) { float y = top + (i - h0) * rowH; const XtCh *c = xt_ch(K.list[i]); int f = i == K.ch && K.zone == 1;
    gfx_rrect(lx, y, lw, rowH - 8, 16, f ? WHITE_A(255) : RGBA(255, 255, 255, 12)); uint32_t fg = f ? RGB(18, 18, 18) : WHITE_A(240), sg = f ? RGB(90, 90, 90) : WHITE_A(130);
    char n1[16]; snprintf(n1, sizeof n1, "%d", c->num); text_draw(n1, rtl() ? lx + lw - 24 : lx + 24, y + (rowH - 8) / 2 - text_line_height(22) / 2.0f, 22, 600, sg, 0, 0, al);
    float asp = 0; GLuint t = c->icon && c->icon[0] ? img_get(c->icon, 96, 96, &asp) : 0; float ls = rowH - 24, lgx = rtl() ? lx + lw - 110 - ls : lx + 110;
    if (t && asp > 0) { float lw2 = asp >= 1 ? ls : ls * asp, lh2 = asp >= 1 ? ls / asp : ls; gfx_image(t, lgx + (ls - lw2) / 2, y + 8 + (ls - lh2) / 2, lw2, lh2, 0, WHITE_A(255), 0, 0, 1, 1); }
    text_draw(c->name, rtl() ? lgx - 20 : lgx + ls + 20, y + (rowH - 8) / 2 - text_line_height(28) / 2.0f, 28, 700, fg, 0, lw - 110 - ls - 60, al); }
}

int dual_key(int k) {
  if (!D.on) return 0;
  int far = rtl() ? K_LEFT : K_RIGHT; /* (the player has the remote's own keys: Right is the right of the screen) */
  if (k == K_BACK || k == K_BLUE) { /* one channel again: the one heard */
    int s = D.snd ? D.sid : 0; dual_stop(k == K_BLUE ? "the blue key" : s ? "Back, the second one heard" : "Back, the main one heard"); sound_play(SND_TAB);
    if (s) { extern void xlive_play_sid(int, int); xlive_play_sid(s, 1); } return 1; }
  if (k == K_LEFT || k == K_RIGHT) { set_sound(k == far); return 1; }
  if (k == K_OK) { /* the one picked made big; the big one picked: split in two, or back to the small picture */
    if (D.swapping) return 1;
    if (D.snd) { make_big(); return 1; }
    D.split = !D.split; D.hintAt = app_now(); fprintf(stderr, "[dual] layout: %s\n", D.split ? "split in two" : "a small picture over the main one"); place_all(); sound_play(SND_TAB); return 1; }
  if ((k == K_UP || k == K_DOWN || k == K_CH_UP || k == K_CH_DOWN) && D.swapping) return 1;
  if ((k == K_UP || k == K_DOWN || k == K_CH_UP || k == K_CH_DOWN) && D.snd) { second_zap(k == K_DOWN || k == K_CH_DOWN ? 1 : -1); return 1; }
  return 0; /* (Up / Down with the main one heard: the player switches it, as always) */ }

void dual_tick(int playerOk, const char *mainId) {
  if (K.on && !playerOk) K.on = 0; /* (the picker goes with the player) */
  if (!D.on) return;
  if (!playerOk) { dual_stop("the player closed"); return; }
  int ms = mainId ? xt_sid_of(mainId) : 0;
  if (D.swapping) { /* the main one switching to the one made big: the old big one loads small once it plays (or after 20 s) */
    if ((ms == D.mainSid && video_state() == VID_PLAYING && video_live()) || app_now() - D.swapAt > 20) { D.swapping = 0; fprintf(stderr, "[dual] the big one plays: the other one loads small\n"); load_second(); }
    return; }
  if (ms && ms != D.mainSid) { D.mainSid = ms; D.watchUntil = 0; D.mainWasPlaying = 0; /* (the main one switched by the viewer: a channel off air is no sign of the account) */ if (ms == D.sid) { dual_stop("the main channel is the second one now"); return; } }
  video2_pump(); VidState vs = video2_state(); double now = app_now();
  if (D.started && vs == VID_IDLE) { dual_stop("the app was behind another one"); return; } /* (released in the background: the main one gets its sound back) */
  if (vs != VID_IDLE) D.started = 1;
  if (!D.shown) {
    if (video2_first()) { D.shown = 1; fprintf(stderr, "[dual] second channel showing (%dp)\n", video2_height()); }
    else if (vs == VID_ERROR || now - D.t0 > GIVEUP) {
      fprintf(stderr, "[dual] second channel: no picture (%s)\n", vs == VID_ERROR ? video2_error() : "too long");
      if (!D.ext) { D.ext = 1; video2_stop(); D.started = 0; load_second(); return; } /* (the account's other address for it) */
      fail(T("The second channel didn't play. The channels' source may not allow two at the same time"), "no picture"); return; } }
  else if (vs == VID_ERROR || vs == VID_ENDED) { fprintf(stderr, "[dual] second channel stopped (%s)\n", video2_error());
    if (D.reloads < 2) { D.reloads++; video2_stop(); D.started = 0; fprintf(stderr, "[dual] second channel: loaded again (%d/2)\n", D.reloads); load_second(); return; } /* (a live stream that stops: again at its edge, as the main one) */
    fail(T("The second channel stopped. The channels' source may not allow two at the same time"), "stopped"); return; }
  /* the main picture stopping (a moment's stop, a resize on some boxes): the player loads it again by itself, as always;
     the second one stays (a source that truly lets one go for the other shows in the second one's own failures) */
  { VidState mv = video_state(); static int was; int bad = mv == VID_ERROR || mv == VID_ENDED; if (bad && !was) fprintf(stderr, "[dual] the main channel stopped a moment: the player loads it again, the second one stays\n"); was = bad; }
}

static void name_pill(const char *name, int heard, float x, float y, int alignFar) {
  if (!name || !*name) return; int px = 24; float tw = text_width(name, px, 700, 0); if (tw > 420) tw = 420; float w = tw + 40 + (heard ? 40 : 0), h = 46;
  float X0 = alignFar ? x - w : x; gfx_rrect(X0, y, w, h, h / 2, heard ? WHITE_A(240) : BLACK_A(170)); uint32_t fg = heard ? RGB(18, 18, 18) : WHITE_A(235);
  float tx = rtl() ? X0 + w - 20 : X0 + 20; if (heard) { icon_draw("p_spk", rtl() ? X0 + w - 20 - 28 : X0 + 16, y + 9, 28, fg); tx += rtl() ? -38 : 38; }
  text_draw(name, tx, y + h / 2 - text_line_height(px) / 2.0f, px, 700, fg, 0, 420, rtl() ? ALIGN_RIGHT : ALIGN_LEFT); }
void dual_draw(void) {
  if (K.on) { pk_draw(); return; }
  if (!D.on) return; float s[4], m[4]; second_box(s); main_box(m); double now = app_now();
  if (D.split) { gfx_rect(0, 0, SB_W, SB_H, RGB(0, 0, 0)); gfx_hole(m[0], m[1], m[2], m[3], 0, 1); } /* (the bands round the halves: black) */
  if (D.shown) gfx_hole(s[0], s[1], s[2], s[3], 0, 1); /* the second picture shows through (also under a black switch of the main one) */
  else { gfx_rect(s[0], s[1], s[2], s[3], RGB(14, 15, 20)); const XtCh *c = ch_of(D.sid); float a = 0.55f + 0.35f * sinf((float)(now * 2.6));
    if (c && c->icon && c->icon[0]) { float asp = 0; GLuint t = img_get(c->icon, 160, 160, &asp); if (t && asp > 0) { float lh = s[3] * 0.32f, lw = lh * asp; gfx_image(t, s[0] + (s[2] - lw) / 2, s[1] + s[3] * 0.24f, lw, lh, 0, WHITE_A((int)(255 * a)), 0, 0, 1, 1); } }
    text_draw(T("Starting the second channel\xe2\x80\xa6"), s[0] + s[2] / 2, s[1] + s[3] * 0.68f, 24, 600, WHITE_A(200), 0, s[2] - 40, ALIGN_CENTER); }
  /* the one heard: a white frame round it and its name with the speaker; the other one's name, quiet */
  const XtCh *mc = ch_of(D.mainSid), *sc = ch_of(D.sid); const float *h = D.snd ? s : m;
  if (D.split) { gfx_ring(h[0] - 7, h[1] - 7, h[2] + 14, h[3] + 14, 0, 5, WHITE_A(240)); /* (round the one heard, outside it) */
    name_pill(mc ? mc->name : "", !D.snd, rtl() ? m[0] + m[2] : m[0], m[1] - 72, rtl());
    name_pill(sc ? sc->name : "", D.snd, rtl() ? s[0] + s[2] : s[0], s[1] - 72, rtl()); }
  else { gfx_ring(s[0] - 7, s[1] - 7, s[2] + 14, s[3] + 14, 0, D.snd ? 5 : 2, D.snd ? WHITE_A(240) : WHITE_A(90));
    name_pill(sc ? sc->name : "", D.snd, rtl() ? s[0] + s[2] : s[0], s[1] + s[3] + 18, rtl());
    if (!D.snd) name_pill(mc ? mc->name : "", 1, rtl() ? SB_W - 56 : 56, 56, rtl()); }
  /* the keys, a few seconds after it starts and after each switch of the layout */
  float hk = (float)(now - D.hintAt); if (hk < 7) { float a = hk < 6 ? 1 : 7 - hk; const char *t = T("Left / Right: pick (its sound)  \xc2\xb7  OK: make it big, or split  \xc2\xb7  Up / Down: channel  \xc2\xb7  Back: one channel");
    float w = text_width(t, 24, 600, 0) + 56, h = 58, x = (SB_W - w) / 2, y = SB_H - 56 - h; gfx_opacity_push(a); gfx_rrect(x, y, w, h, h / 2, BLACK_A(190));
    text_draw(t, SB_W / 2, y + h / 2 - text_line_height(24) / 2.0f, 24, 600, WHITE_A(235), 0, 0, ALIGN_CENTER); gfx_opacity_pop(); }
}
