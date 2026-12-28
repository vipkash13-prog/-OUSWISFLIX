/* Share logs: first what went wrong, picked with the remote (a TV cannot type): seven choices in two columns, OK
   sends (pressing it is the consent: the card says the logs go to the developer), Back closes. Then the logs go,
   sealed, to the developer's relay with that choice and the screen they were on (applog_share_about), the old way
   when there is none or it refuses them.
   Then: a card in the look of the others (the sheets' glass) with the 4-character code that finds the sealed
   logs and a code to scan that opens a new issue for this build with the log code already in it: the viewer says
   what happened and sends it. A running line while the logs are sealed and sent, the reason when that failed. Any
   key or click closes it (the remote's OK drawn at its foot). It rises in and settles (0.3 s). */
#include "screens/logcard.h"
#include <SDL2/SDL.h>
#include "core/app.h"
#include "core/applog.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "core/hit.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/glass.h"
#include "ui/qr.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#include "core/update.h"
#include "platform/plat.h"
#include "ui/sound.h"
#include "core/httpd.h"
#include "core/oxproxy.h"
#include "core/net.h"
#include "core/json.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct { int open, started, state, pick, sel, send; double at, doneAt, outAt, sendAt; char out[120], err[200], url[600], screen[20], code[16]; unsigned sendTok; } C; /* (OUSWISFLIX send: Send to the developer: 0 not asked, 1 sending, 2 its code back, -1 failed) */ /* (OUSWISFLIX out: the log page's address as shown, its token hidden) */ static SGlass glass;
/* where this build's issues go, and what it says it is: each platform's own repo (an Android TV report filed on the
   webOS repo as "webOS" was the wrong place) */
static const char *issues_url(void) { return "https://github.com/vipkash13-prog/-OUSWISFLIX/issues/new"; } /* OUSWISFLIX: its own issues */
static const char *plat_label(void) { return strstr(plat_device_name(), "Android") ? "Android%20TV" : "webOS"; }
#define CW 1040.0f /* the reasons' width; the region baked for the glass: CW x CH */
#define CH 760.0f
#define LP 56.0f    /* the card's padding */
#define TW 520.0f   /* sent: the words' column, the code to scan beside it */
#define QS 224.0f
static Tween wT, hT; /* the card's size: as big as what it holds, gliding when that changes */
#define NREASON 9
#define RROWS 5 /* two columns: five, then four */
#define NOTE_ROW NREASON /* (the focus on the note's row under them) */
static const char *const RV[NREASON] = { "crash", "play", "slow", "subs", "picture", "live", "cast", "menus", "other" };
static const char *const RL[NREASON] = { "Crashes", "Won\xe2\x80\x99t play", "Buffering or slow", "Subtitles or audio", "Picture", "Live TV", "Phone or cast", "Menus or navigation", "Something else" };
/* one optional line from the viewer (140 characters at most), typed on their phone: OK on the note's row pops a small
   page over the card with a code to scan (the app's own phone page, core/httpd.c "/note"); what is typed there shows in
   it and on the row as it comes. It goes with the logs, sealed, as their first line ("note ..."), scrubbed like them;
   never required. The TV's keyboard is not used */
static char note[600]; static int noteQR, noteSeq, noteOk; static char noteUrl[600]; static double noteAt;
static void note_open(void) { noteQR = 1; noteAt = app_now(); noteOk = httpd_url("/note", noteUrl, sizeof noteUrl); noteSeq = httpd_note(0, NULL, 0); sound_play(SND_TOGGLE); if (getenv("SB_HTTPD_LOG")) fprintf(stderr, "[logs] note page %s\n", noteUrl); } /* (SB_HTTPD_LOG, development only: the address carries the page's token) */
static void note_stop(void) { if (!noteQR) return; noteQR = 0; sound_play(SND_TAB); }
static void note_poll(void) { if (!noteQR) return; char t[600]; int sq = httpd_note(noteSeq, t, sizeof t); if (sq > noteSeq) { noteSeq = sq; snprintf(note, sizeof note, "%s", t); } }
static void pick_go(int i) { if (!C.pick || i < 0 || i >= NREASON) return; note_stop(); C.sel = i; C.pick = 0; applog_share_about(RV[i], C.screen); applog_share_note(note); C.at = app_now(); sound_play(SND_TOGGLE); } /* (the share starts a moment after, as before) */
/* OUSWISFLIX: Send to the developer: the log as the page has it (its keys and passwords already out), its e-mails and
   network addresses taken out too, to the app's own server only (core/oxproxy.c), when the viewer presses OK; a short
   code back, to send to the developer, who reads it on the server's own page; it is gone after 7 days */
static int em_ch(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' || c == '+' || c == '%'; }
void logsend_scrub(char *t) { /* in place: an e-mail "[e-mail]", an IPv4 address (not 127.x) "[address]"; never longer than it was */
  if (!t) return; size_t n = strlen(t), o = 0;
  for (size_t i = 0; i < n; ) {
    if (t[i] == '@' && i > 0 && em_ch(t[i - 1])) { size_t a = o; while (a > 0 && em_ch(t[a - 1])) a--; size_t b = i + 1, dot = 0; while (b < n && em_ch(t[b])) { if (t[b] == '.') dot = b; b++; }
      if (dot && dot + 2 < b && a < o) { o = a; memcpy(t + o, "[e-mail]", 8); o += 8; i = b; continue; } }
    if (t[i] >= '0' && t[i] <= '9' && (i == 0 || (!(t[i - 1] >= '0' && t[i - 1] <= '9') && t[i - 1] != '.'))) { size_t j = i; int parts = 0, ok = 1;
      for (; parts < 4; parts++) { size_t d = j; while (j < n && t[j] >= '0' && t[j] <= '9' && j - d < 4) j++; if (j == d || j - d > 3) { ok = 0; break; } if (parts < 3) { if (j < n && t[j] == '.') j++; else { ok = 0; break; } } }
      if (ok && parts == 4 && !(j < n && ((t[j] >= '0' && t[j] <= '9') || t[j] == '.')) && strncmp(t + i, "127.", 4) && j - i >= 9) { memcpy(t + o, "[address]", 9); o += 9; i = j; continue; } }
    t[o++] = t[i++]; }
  t[o] = 0; }
static void on_sent(int st, const unsigned char *b, size_t n, void *ud) { (void)n;
  if ((unsigned)(uintptr_t)ud != C.sendTok) return; cJSON *j = st == 200 ? net_json(b) : NULL; const char *c = js_str(j, "code", "");
  if (*c && strlen(c) < sizeof C.code) { snprintf(C.code, sizeof C.code, "%s", c); C.send = 2; fprintf(stderr, "[logs] sent to the developer: code %s (on the app's server, 7 days)\n", c); }
  else { C.send = -1; fprintf(stderr, "[logs] sending to the developer failed (HTTP %d)\n", st); }
  C.sendAt = app_now(); net_json_free(j); }
static void send_dev(void) {
  if (C.send == 1 || C.send == 2) return; const char *base = oxp_base(); char *t = httpd_logs_dup();
  if (!t || !base[0]) { free(t); C.send = -1; C.sendAt = app_now(); fprintf(stderr, "[logs] sending to the developer: %s\n", t ? "no app server in this build" : "no log ready"); return; }
  logsend_scrub(t); char url[300], h[200]; snprintf(url, sizeof url, "%s/logs", base); oxp_hdr(h, sizeof h);
  C.send = 1; C.sendAt = app_now(); static unsigned tok; C.sendTok = ++tok; fprintf(stderr, "[logs] sending to the developer (%zu letters, by the viewer's OK)\n", strlen(t));
  if (!net_post_hdr_t(url, t, "text/plain; charset=utf-8", h, 30000, on_sent, (void *)(uintptr_t)C.sendTok)) { C.send = -1; } free(t); sound_play(SND_TOGGLE); }
static void close_card(void) { if (!C.open) return; C.open = 0; C.outAt = app_now(); }
static int key(int k) {
  if (!C.open) { app_overlay = NULL; app_key(app_mirror_key(k), 1, 0); return 1; } /* on its way out: the key is the page's */
  if (C.pick && noteQR) { if (k == K_OK || k == K_BACK) note_stop(); return 1; } /* (the phone's page open: OK or Back closes it, the note kept) */
  if (C.pick && C.sel == NOTE_ROW) { if (k == K_OK) note_open(); else if (k == K_UP) C.sel = RROWS - 1; else if (k == K_BACK) close_card(); return 1; }
  if (C.pick) { int col = C.sel / RROWS, row = C.sel % RROWS, n, was = C.sel;
    if (k == K_OK) pick_go(C.sel);
    else if (k == K_BACK) close_card();
    else if (k == K_UP && row > 0) C.sel--;
    else if (k == K_DOWN) { n = C.sel + 1; if (row < RROWS - 1 && n < NREASON) C.sel = n; else C.sel = NOTE_ROW; } /* (past the last row: the note) */
    else if (k == K_RIGHT && col == 0) /* (keys come mirrored already) */ { n = C.sel + RROWS; C.sel = n < NREASON ? n : NREASON - 1; }
    else if (k == K_LEFT && col == 1) C.sel -= RROWS;
    if (C.sel != was) sound_focus(); return 1; } /* (two columns: four, then three) */
  if (C.state == 1 && k == K_OK && C.send != 2 && C.send != 1) { send_dev(); return 1; } /* OUSWISFLIX: OK: Send to the developer */
  if (C.state == 1 && C.send == 1 && k != K_BACK) return 1; /* (sending: a moment) */
  (void)k; close_card(); return 1; /* any key (Back too) closes it */
}
static void tick(float dt) {
  sglass_tick(&glass, dt);
  if (!C.open) { if (app_now() - C.outAt >= 0.32 && app_overlay == &logCard) app_overlay = NULL; return; }
  if (C.pick) { note_poll(); return; }
  if (!C.started && app_now() - C.at >= 0.6) { C.started = 1; applog_share_start(); } /* the latest lines reach the kept log first */
  if (C.started && !C.state) {
    char o[64]; int st = applog_share_state(o, sizeof o);
    if (st == 1) { C.doneAt = app_now(); /* OUSWISFLIX: the log on the TV's own page, for the phone on the home network */
      if (httpd_url("/logs", C.url, sizeof C.url)) { C.state = 1; httpd_url_shown(C.url, C.out, sizeof C.out); fprintf(stderr, "[logs] the code to the TV's log page shown\n"); }
      else { C.state = -1; snprintf(C.err, sizeof C.err, "%s", T("This TV isn\xe2\x80\x99t on a network: connect it, then try again")); } }
    else if (st == -1 || (st == 0 && app_now() - C.at > 40.6)) { C.state = -1; C.doneAt = app_now();
      snprintf(C.err, sizeof C.err, "%s", T(st == -1 && (!strcmp(o, "net") || !strcmp(o, "timeout")) ? "No internet connection" : "Couldn’t share the logs. Try again in a moment")); }
  }
}
static void on_click(int a, int b) { (void)a; (void)b; close_card(); }
static void on_pick(int a, int b) { (void)b; pick_go(a); }
static void on_note(int a, int b) { (void)a; (void)b; if (!C.pick) return; C.sel = NOTE_ROW; if (!noteQR) note_open(); }
static void on_note_close(int a, int b) { (void)a; (void)b; note_stop(); }
static float ease_q(float x) { return x <= 0 ? 0 : x >= 1 ? 1 : 1 - powf(1 - x, 4); } /* ~ cubic-bezier(.23,1,.32,1) */
/* the card's size in the state it is in: the reasons (two columns, the note, Send), or the result (its words, the
   reference, the code to scan at the top on the far side), then the key's line */
static void card_size(float *w, float *h) {
  float lh40 = text_line_height(40) + 14, plh = 26 * 1.4f, hint = 44 + 50;
  if (C.pick) { float fw = CW - 2 * LP; int qn = text_wrap_count(T("What went wrong? The log opens on your phone, on your home network, without its keys and passwords."), fw, 2, 26, 400, 0);
    *w = CW; *h = LP + lh40 + qn * plh + 30 + RROWS * (58 + 12) + 6 + 58 + hint; return; }
  const char *p = T(C.state == 1 ? "Scan the code with your phone on the same home network: the log opens there to copy or download, and you send it to whoever helps you." : "Getting the log ready");
  float left = lh40, right = 0;
  if (C.state != -1) left += text_wrap_count(p, TW, 4, 26, 400, 0) * plh + 26;
  if (C.state == 1) { left += text_line_height(22) + 4 + text_line_height(26) + 22 + (C.send == 2 ? text_line_height(22) + 8 + text_line_height(52) + 60 : 90); right = QS + 16 + text_wrap_count(T("Scan with your phone"), QS + 20, 2, 20, 500, 0) * 26; }
  else if (C.state == -1) left += text_wrap_count(C.err, TW, 3, 26, 500, 0) * plh;
  else { left += 43; right = QS; }
  *w = 2 * LP + TW + (C.state != -1 ? LP + QS : 0); *h = LP + fmaxf(left, right) + hint; }
static void draw(void) {
  float op, dy, sc;
  if (C.open) { float k = ease_q((float)(app_now() - C.at) / 0.3f); op = k; dy = 18 * (1 - k); sc = 0.97f + 0.03f * k; }
  else { float t = (float)(app_now() - C.outAt), k = ease_q(t / 0.22f), o = t / 0.18f; o = o > 1 ? 1 : o; op = 1 - (o < 0.5f ? 2 * o * o : 1 - powf(-2 * o + 2, 2) / 2); dy = 14 * k; sc = 1 - 0.03f * k; }
  if (op <= 0.001f) return;
  if (C.open && !C.pick) hit_act(0, 0, SB_W, SB_H, on_click, 0, 0); /* a click anywhere closes it (choosing: only the choices answer) */
  int rtl = app_rtl(); int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  { float w, h; card_size(&w, &h); if (wT.v < 1) { tween_set(&wT, w); tween_set(&hT, h); } if (wT.to != w) tween_to(&wT, w, 0.26f, EASE_SNAP); if (hT.to != h) tween_to(&hT, h, 0.26f, EASE_SNAP); tween_tick(&wT, app_dt()); tween_tick(&hT, app_dt()); }
  float W = wT.v, H = hT.v, x = SB_W / 2 - W / 2, y = SB_H / 2 - H / 2, P = LP, cx = SB_W / 2; /* (the code to scan: a quiet extra at the top of the far side, its line under it) */
  float tx = rtl ? x + W - P : x + P, tw = TW, qx = rtl ? x + P : x + W - P - QS, qy = y + P;
  gfx_opacity_push(op); gfx_offset_push(0, dy); gfx_scale_push(sc, sc, cx, y + H / 2);
  { float bx = SB_W / 2 - CW / 2, by = SB_H / 2 - CH / 2;
    if (glass.ok && glass.a.v >= 0.999f) gfx_shadow_under(x, y + 30, W, H, 32, 80, BLACK_A(150), x, y, W, H, 32); else gfx_shadow(x, y + 30, W, H, 32, 80, BLACK_A(150)); sglass_draw_in(&glass, bx, by, CW, CH, x, y, W, H, 32); gfx_ring(x, y, W, H, 32, 1, WHITE_A(22)); }
  float ty = y + P;
  if (C.pick) { float fw = W - 2 * P; /* what went wrong: the title says where the logs go */
    text_draw(T("Share the TV\xe2\x80\x99s log"), tx, ty, 40, 700, WHITE_A(255), -0.5f, fw, al); ty += text_line_height(40) + 14;
    const char *q = T("What went wrong? The log opens on your phone, on your home network, without its keys and passwords."); int qn = text_wrap_count(q, fw, 2, 26, 400, 0);
    text_draw_wrapped(q, tx, ty, fw, 2, 26, 400, WHITE_A(210), 0, al, 26 * 1.4f); ty += qn * 26 * 1.4f + 30;
    float gw = (fw - 24) / 2, gh = 58, gp = 12;
    for (int i = 0; i < NREASON; i++) { int col = i / RROWS, row = i % RROWS, on = i == C.sel; float bx = rtl ? x + W - P - gw - col * (gw + 24) : x + P + col * (gw + 24), by = ty + row * (gh + gp);
      gfx_rrect(bx, by, gw, gh, gh / 2, on ? WHITE_A(240) : WHITE_A(22)); hit_act(bx, by, gw, gh, on_pick, i, 0);
      text_draw(T(RL[i]), rtl ? bx + gw - 28 : bx + 28, by + gh / 2 - text_line_height(26) / 2.0f, 26, on ? 700 : 500, on ? RGBA(18, 17, 26, 255) : WHITE_A(230), 0, gw - 56, al); }
    { float ny = ty + RROWS * (gh + gp) + 6, nx = x + P; int on = C.sel == NOTE_ROW; /* the optional line, under the reasons */
      gfx_rrect(nx, ny, fw, gh, gh / 2, on ? WHITE_A(240) : WHITE_A(22)); hit_act(nx, ny, fw, gh, on_note, 0, 0);
      const char *nt = note[0] ? note : T("Add a note (optional)"); uint32_t nc = on ? RGBA(18, 17, 26, note[0] ? 255 : 150) : WHITE_A(note[0] ? 230 : 140);
      icon_draw("pf_edit", rtl ? nx + fw - 28 - 26 : nx + 28, ny + gh / 2 - 13, 26, nc);
      float tw2 = fw - 56 - 40; text_draw(nt, rtl ? nx + fw - 28 - 40 : nx + 28 + 40, ny + gh / 2 - text_line_height(24) / 2.0f, 24, note[0] ? 500 : 400, nc, 0, tw2, al);
    }
    key_hint(rtl ? x + W - P : x + P, y + H - 50, K_OK, T(C.sel == NOTE_ROW ? "Type" : "Send"), WHITE_A(200), rtl);
    if (noteQR) { /* the phone's page: a small card over this one, the code to scan beside its words and the note as it comes */
      float k = ease_q((float)(app_now() - noteAt) / 0.22f), QW = 180, pw = 760, tw3 = pw - 2 * 40 - QW - 36, ph;
      int n1 = text_wrap_count(T("Scan the code with your camera"), tw3, 2, 26, 600, 0), n2 = text_wrap_count(T("What you type shows up on the TV as you type."), tw3, 3, 22, 400, 0);
      float th = text_line_height(30) + 12 + n1 * 34 + 8 + n2 * 30 + 18 + 3 * 30 + 16; ph = 2 * 40 + fmaxf(QW, th) + 50;
      float px = SB_W / 2 - pw / 2, py = y + H / 2 - ph / 2 + 12 * (1 - k);
      hit_act(x, y, W, H, on_note_close, 0, 0); /* (a click outside its card closes it) */
      gfx_opacity_push(k); gfx_rrect(x, y, W, H, 32, BLACK_A(110));
      gfx_shadow(px, py + 20, pw, ph, 26, 60, BLACK_A(150)); gfx_rrect(px, py, pw, ph, 26, RGBA(24, 22, 34, 250)); gfx_ring(px, py, pw, ph, 26, 1, WHITE_A(34));
      float qx2 = rtl ? px + pw - 40 - QW : px + 40, qy2 = py + 40, t0x = rtl ? px + pw - 40 - QW - 36 : px + 40 + QW + 36, ty3 = py + 40;
      if (noteOk) qr_draw(noteUrl, qx2, qy2, QW, 14, 10); else { gfx_rrect(qx2, qy2, QW, QW, 14, WHITE_A(16)); text_draw_wrapped(T("No internet connection"), qx2 + QW / 2, qy2 + QW / 2 - 30, QW - 20, 2, 22, 500, WHITE_A(200), 0, ALIGN_CENTER, 30); }
      text_draw(T("Add a note (optional)"), t0x, ty3, 30, 700, WHITE_A(255), 0, tw3, al); ty3 += text_line_height(30) + 12;
      text_draw_wrapped(T("Scan the code with your camera"), t0x, ty3, tw3, 2, 26, 600, WHITE_A(230), 0, al, 34); ty3 += n1 * 34 + 8;
      text_draw_wrapped(T("What you type shows up on the TV as you type."), t0x, ty3, tw3, 3, 22, 400, WHITE_A(170), 0, al, 30); ty3 += n2 * 30 + 18;
      gfx_rrect(t0x - 14, ty3 - 8, tw3 + 28, 3 * 30 + 16, 14, WHITE_A(note[0] ? 20 : 10)); /* the note as it comes */
      text_draw_wrapped(note[0] ? note : "\xe2\x80\xa6", t0x, ty3, tw3, 3, 22, 500, WHITE_A(note[0] ? 235 : 110), 0, al, 30);
      key_hint(rtl ? px + 40 : px + pw - 40, py + ph - 46, K_OK, T("Done"), WHITE_A(200), !rtl);
      gfx_opacity_pop(); }
    gfx_scale_pop(); gfx_offset_pop(); gfx_opacity_pop(); return; }
  text_draw(T(C.state == 1 ? "Your log is ready" : "Share logs"), tx, ty, 40, 700, WHITE_A(255), -0.5f, tw, al); ty += text_line_height(40) + 14;
  const char *p = T(C.state == 1 ? "Scan the code with your phone on the same home network: the log opens there to copy or download, and you send it to whoever helps you." : "Getting the log ready");
  float plh = 26 * 1.4f; if (C.state != -1) { int pn = text_wrap_count(p, tw, 4, 26, 400, 0); text_draw_wrapped(p, tx, ty, tw, 4, 26, 400, WHITE_A(210), 0, al, plh); ty += pn * plh + 26; } /* (failed: there is no code to scan, only the reason) */
  if (C.state == 1) { /* OUSWISFLIX: the code to the TV's own log page, and its address (the token hidden) */
    float t = (float)(app_now() - C.doneAt), k = ease_q(t / 0.3f), w = text_width(C.out, 26, 600, 0);
    text_draw(T("Or open on your phone"), tx, ty, 22, 600, WHITE_A(150), 0.6f, tw, al);
    gfx_opacity_push(k); text_draw(C.out, rtl ? tx - w : tx, ty + text_line_height(22) + 4 + 8 * (1 - k), 26, 600, WHITE_A(235), 0, 0, ALIGN_LEFT); gfx_opacity_pop();
    gfx_opacity_push(k); qr_draw(C.url, qx, qy + 10 * (1 - k), QS, 24, 22);
      text_draw_wrapped(T("Scan with your phone"), qx + QS / 2, qy + QS + 16, QS + 20, 2, 20, 500, WHITE_A(160), 0, ALIGN_CENTER, 26); gfx_opacity_pop();
    { float sy = ty + text_line_height(22) + 4 + text_line_height(26) + 22; /* OUSWISFLIX: Send to the developer: its state, its code big */
      if (C.send == 2) { char cb[64]; snprintf(cb, sizeof cb, "%s", C.code); text_draw(T("Your code for the developer"), tx, sy, 22, 600, WHITE_A(170), 0.4f, tw, al);
        text_draw(cb, tx, sy + text_line_height(22) + 4, 52, 800, ACC3, 4, tw, al); text_draw_wrapped(T("Send it to the developer. Your log is on the app\xe2\x80\x99s server only, and is deleted after 7 days."), tx, sy + text_line_height(22) + 8 + text_line_height(52), tw, 2, 22, 500, WHITE_A(190), 0, al, 30); }
      else if (C.send == 1) text_draw(T("Sending to the developer\xe2\x80\xa6"), tx, sy, 24, 600, WHITE_A(200), 0, tw, al);
      else if (C.send == -1) text_draw_wrapped(T("It didn\xe2\x80\x99t send: check the internet, then press OK to try again"), tx, sy, tw, 2, 24, 500, RGB(255, 120, 120), 0, al, 32);
      else text_draw_wrapped(T("Or press OK to send it to the developer: you get a short code to send him. Its keys, passwords and e-mails are taken out."), tx, sy, tw, 3, 22, 500, WHITE_A(170), 0, al, 30); }
  } else if (C.state == -1) {
    text_draw_wrapped(C.err, tx, ty, tw, 3, 26, 500, WHITE_A(220), 0, al, plh);
  } else { /* the running line: a light that crosses a thin track; the code's place waits, quiet */
    float sx = tx - (rtl ? 220 : 0), sy = ty + 40; gfx_rrect(sx, sy, 220, 3, 1.5f, WHITE_A(31));
    float ph = (float)(app_now() - C.at) / 1.1f; ph -= (int)ph; ph = ph < 0.5f ? 2 * ph * ph : 1 - powf(-2 * ph + 2, 2) / 2;
    float lx = sx - 88 + ph * (88 + 220); gfx_clip_push(sx, sy, 220, 3);
    gfx_rrect_h(lx, sy, 44, 3, 0, col_alpha(ACC2, 0), ACC2); gfx_rrect_h(lx + 44, sy, 44, 3, 0, ACC2, col_alpha(ACC2, 0)); gfx_clip_pop();
    gfx_rrect(qx, qy, QS, QS, 28, WHITE_A(18)); gfx_ring(qx, qy, QS, QS, 28, 1, WHITE_A(26));
  }
  if (C.state == 1 && C.send != 2) { key_hint(rtl ? x + W - P : x + P, y + H - 50, K_OK, T("Send to the developer"), WHITE_A(200), rtl); key_hint(rtl ? x + W - P - 360 : x + P + 360, y + H - 50, K_BACK, T("Close"), WHITE_A(200), rtl); }
  else key_hint(rtl ? x + W - P : x + P, y + H - 50, K_OK, T("Close"), WHITE_A(200), rtl); /* the way out: the remote's key */
  gfx_scale_pop(); gfx_offset_pop(); gfx_opacity_pop();
}
Screen logCard = { NULL, NULL, key, tick, draw, NULL, NULL, NULL };
/* the guide's picture of it, as it draws it: choosing what went wrong (pick: sel the reason lit), or sent (the reference
   code and the code to scan, rising in t s after); its size glides between the two as the card's does. The card itself
   is left as it was */
void logcard_picture(int pick, int sel, const char *code, double t) {
  static __typeof__(C) keep; static Tween pw, ph; static char nk[sizeof note]; keep = C; Tween kw = wT, kh = hT; SGlass kg = glass; snprintf(nk, sizeof nk, "%s", note); int hn = hit_count(), nt = noteQR;
  double now = app_now(); memset(&C, 0, sizeof C); C.open = 1; C.at = now - 1; C.pick = pick; C.sel = sel; C.started = 1; note[0] = 0; noteQR = 0; glass.ok = 0; wT = pw; hT = ph;
  if (!pick) { C.state = 1; snprintf(C.out, sizeof C.out, "%s", code); C.doneAt = now - t; snprintf(C.url, sizeof C.url, "%s?title=Issue%%20from%%20the%%20TV&body=Log%%20code%%3A%%20%s", issues_url(), code); }
  draw(); hit_trim(hn); pw = wT; ph = hT; C = keep; wT = kw; hT = kh; glass = kg; snprintf(note, sizeof note, "%s", nk); noteQR = nt; }
void logcard_show(void) { tween_set(&wT, 0); tween_set(&hT, 0); /* (it opens at its own size) */
  C.out[0] = 0; C.err[0] = 0; C.url[0] = 0; C.state = 0; C.started = 0; C.send = 0; C.code[0] = 0; C.at = app_now(); C.open = 1; C.pick = 1; C.sel = 0; note[0] = 0; note_stop(); snprintf(C.screen, sizeof C.screen, "%s", app_share_screen()); /* (the screen it is about: before the card) */
  sglass_bake(&glass, SB_W / 2 - CW / 2, SB_H / 2 - CH / 2, CW, CH);
  app_overlay = &logCard;
}
