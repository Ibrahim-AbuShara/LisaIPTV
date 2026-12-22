/* Sign in to an IPTV (Xtream Codes) account: a code to scan with the phone on the left (a page this TV serves, to type
   the account there), server, username and password on the right. */
#include "ui/xline.h"
#include "screens/login.h"
#include "screens/splash.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/httpd.h"
#include "core/iptv.h"
#include "core/store.h"
#include "core/json.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/qr.h"
#include "ui/img.h"
#include "ui/glass.h"
#include "ui/widgets.h"
#include "ui/osk.h"
#include "platform/plat.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include "core/hit.h"

static struct {
  int zone;                 /* 0 server, 1 username, 2 password, 3 button */
  int editing;              /* OK on a field: typing goes in */
  char server[512], user[128], pass[128], err[256]; int busy; /* busy: the server is being asked */
  char link[256], stat[128]; int qrOk, phoneSeq; double linkAt;
  int revealed; double revealAt; Timer1 in;
  int done; Timer1 doneT; int left; double doneAt; int restarting; Timer1 restart;
  Nudge nudge; double t0;
  Osk osk;
} L;

static void reveal(void) { if (L.revealed) return; L.revealed = 1; timer_start(&L.in, 0.79f); }
#define Z_BTN 3
static char *field_of(int z, size_t *cap) { if (cap) *cap = z == 0 ? sizeof L.server : z == 1 ? sizeof L.user : sizeof L.pass; return z == 0 ? L.server : z == 1 ? L.user : L.pass; }
/* a playlist link pasted whole ("http://host/get.php?username=a&password=b") fills the three fields */
static void link_split(void) { if (!strstr(L.server, "username=")) return; IptvLogin a; if (!iptv_login_parse(L.server, L.user, L.pass, &a)) return;
  snprintf(L.server, sizeof L.server, "%s", a.server); snprintf(L.user, sizeof L.user, "%s", a.user); snprintf(L.pass, sizeof L.pass, "%s", a.pass); }
/* the phone's page: its address asked for until the TV has one, then kept up (the server stops by itself when unused) */
static void qr_tick(void) {
  if (L.done || app_now() < L.linkAt) return; L.linkAt = app_now() + (L.qrOk ? 20 : 2.5);
#ifdef SB_WIN
  reveal(); return; /* (a PC has a keyboard: no code for a phone) */
#endif
  char u[256]; if (!httpd_url("/login", u, sizeof u)) { if (!L.qrOk) { snprintf(L.stat, sizeof L.stat, "%s", T("No network: type it on the TV")); } return; }
  if (strcmp(u, L.link)) snprintf(L.link, sizeof L.link, "%s", u);
  if (!L.qrOk) { L.qrOk = 1; reveal(); } snprintf(L.stat, sizeof L.stat, "%s", T("Phone and TV on the same Wi\xe2\x80\x91" "Fi")); }
static void step(void) { if (--L.left <= 0 && !L.restarting) { L.restarting = 1; timer_start(&L.restart, 0.5f); } }
static void on_addons(int changed, void *ud) { (void)changed; (void)ud; step(); }
static void on_lib(int changed, void *ud) { (void)changed; (void)ud; step(); }
/* signed in: the two halves step back, a slim line runs while the account comes down (its categories, the library), then
   the start screen fades in over it and Home is revealed from there like at any start: complete, never in pieces */
static void login_finish(void) {
  if (L.done) return; L.done = 1; L.editing = 0; SDL_StopTextInput(); timer_start(&L.doneT, 0.6f); L.doneAt = app_now(); L.left = 2;
  sb_sync_addons(on_addons, NULL); sb_pull_library(on_lib, NULL);
}
static void on_login(int ok, const char *err, void *ud) { (void)ud; L.busy = 0; if (L.done) return;
  if (!ok) { snprintf(L.err, sizeof L.err, "%s", err && *err ? err : T("Sign-in failed")); return; }
  L.err[0] = 0; login_finish(); /* sb_login kept the account */
}
static void do_login(void) {
  if (L.busy) return; link_split();
  if (!L.server[0] || !L.user[0] || !L.pass[0]) { snprintf(L.err, sizeof L.err, "%s", T("Enter server, username and password")); return; }
  L.err[0] = 0; L.busy = 1; toast(T("Signing in…"), 1500, NULL); sb_login(L.server, L.user, L.pass, on_login, NULL);
}
/* what the phone's page sent: into the fields, and signed in with at once */
static void phone_tick(void) { char sv[512], us[128], pw[128]; int n = httpd_login_take(L.phoneSeq, sv, sizeof sv, us, sizeof us, pw, sizeof pw); if (n == L.phoneSeq) return; L.phoneSeq = n;
  if (L.done || L.busy || !sv[0]) return; if (L.editing) { L.editing = 0; SDL_StopTextInput(); osk_close(&L.osk); }
  snprintf(L.server, sizeof L.server, "%s", sv); snprintf(L.user, sizeof L.user, "%s", us); snprintf(L.pass, sizeof L.pass, "%s", pw); L.zone = Z_BTN; do_login(); }
static void enter(const void *p) { (void)p;
  L.zone = 0; L.editing = 0; L.t0 = app_now(); if (!L.revealed) L.revealAt = app_now() + 1.6; /* the halves wait for the QR code (1.6 s at most), then rise in together */
  L.linkAt = 0; { char a[4], b[4], c[4]; L.phoneSeq = httpd_login_take(-1, a, sizeof a, b, sizeof b, c, sizeof c); } qr_tick(); /* (what a phone sent before this visit stays out) */
}
static void leave(void) { SDL_StopTextInput(); L.editing = 0; }
static int key(int k) {
  if (L.done) return 1;
  if (L.editing && L.osk.open) { size_t cap; char *f = field_of(L.zone, &cap); int r = osk_key(&L.osk, k, f, cap);
    if (r == 2) { osk_close(&L.osk); L.editing = 0; if (L.zone == 0) link_split(); L.zone++; } else if (!r && (k == K_UP)) { osk_close(&L.osk); L.editing = 0; } return 1; }
  if (L.editing) {
    if (k == K_BACK) { char *f = field_of(L.zone, NULL); size_t n = strlen(f); if (n) { n--; while (n && (f[n] & 0xc0) == 0x80) n--; f[n] = 0; } else { L.editing = 0; SDL_StopTextInput(); } return 1; }
    if (k == K_OK || k == K_DOWN) { L.editing = 0; SDL_StopTextInput(); if (L.zone == 0) link_split(); L.zone++; return 1; }
    if (k == K_UP) { L.editing = 0; SDL_StopTextInput(); return 1; }
    return 1;
  }
#if defined(SB_LINUX) || defined(SB_WIN)
  if (k == K_BACK) { char *f = L.zone < Z_BTN ? field_of(L.zone, NULL) : NULL; size_t n = f ? strlen(f) : 0; if (n) { n--; while (n && (f[n] & 0xc0) == 0x80) n--; f[n] = 0; } return 1; } /* a keyboard's Backspace: it only deletes */
#endif
  if (k == K_BACK) { app_quit(); return 1; } /* nowhere to go back to: Back closes the app */
  if ((k == K_DOWN && L.zone == Z_BTN) || (k == K_UP && L.zone == 0) || k == K_LEFT || k == K_RIGHT) { nudge_start(&L.nudge, k); return 1; }
  if (k == K_DOWN) L.zone = L.zone < Z_BTN ? L.zone + 1 : Z_BTN;
  else if (k == K_UP) L.zone = L.zone > 0 ? L.zone - 1 : 0;
  else if (k == K_OK) { if (L.zone < Z_BTN) { L.editing = 1; if (plat_text_input()) SDL_StartTextInput(); else osk_open(&L.osk); } else do_login(); }
  return 1;
}
static void text(const char *s) { if (!L.editing || L.done) return; size_t cap; char *f = field_of(L.zone, &cap); if (!strcmp(s, "\b")) { size_t n = strlen(f); while (n && ((unsigned char)f[n - 1] & 0xc0) == 0x80) n--; if (n) n--; f[n] = 0; return; } /* (the TV keyboard's delete: #113) */ if ((unsigned char)s[0] < 0x20) return; if (strlen(f) + strlen(s) < cap - 1) strcat(f, s); }
/* a paste: added to the field being typed in, or in place of what the focused field holds */
void login_paste(const char *s) { if (L.done || L.busy || L.zone >= Z_BTN) return; size_t cap; char *f = field_of(L.zone, &cap); if (!L.editing) f[0] = 0; if (strlen(f) + strlen(s) < cap - 1) strcat(f, s); if (L.zone == 0) link_split(); }
static void tick(float dt) {
  timer_tick(&L.in, dt); nudge_tick(&L.nudge, dt); osk_tick(&L.osk, dt);
  if (!L.revealed && app_now() >= L.revealAt) reveal();
  qr_tick(); phone_tick();
  if (L.done) { timer_tick(&L.doneT, dt);
    if (!L.restarting && app_now() - L.doneAt > 9) { L.restarting = 1; timer_start(&L.restart, 0.5f); } /* a slow network never keeps it here */
    if (L.restarting && timer_tick(&L.restart, dt) >= 1 && !L.restart.on) { /* the app restarts behind the start screen */
      L.restart.on = 0; L.restarting = 2; app_splash_done = 0; splash_start(1, L.doneAt); topNav.idx = NAV_HOME; app_go(SCR_HOME, NULL, 1); memset(&L, 0, sizeof L); } }
}
/* the glow: two big soft discs wandering slowly (as rings of falling alpha: no radial shader needed) */
static void blob(float cx, float cy, uint32_t c, float peak) {
  float R = 550; gfx_alpha_tex(gfx_radial_tex(), cx - R, cy - R, 2 * R, 2 * R, col_alpha(c, peak * 0.55f)); /* a soft disc from a small texture: one cheap quad */
}
static void zone_focus(int z, int b) { (void)b; if (L.zone != z) { if (L.editing) { L.editing = 0; SDL_StopTextInput(); osk_close(&L.osk); if (L.zone == 0) link_split(); } L.zone = z; } }
static double glowT0 = -1; /* the glows' own clock: kept past signing in, the start screen carries them on */
void login_glows_draw(void) {
  if (glowT0 < 0) glowT0 = app_now(); float t = (float)(app_now() - glowT0);
  float a = fmodf(t / 22, 2), b = fmodf(t / 27, 2); a = a > 1 ? 2 - a : a; b = b > 1 ? 2 - b : b; a = ease_apply(EASE_IN_OUT, a); b = ease_apply(EASE_IN_OUT, b);
  if (!getenv("SB_NOGLASS")) { blob(-380 + 550 + 760 * a, -420 + 550 + 300 * a, RGB(0xc9, 0x8f, 0x78), 0.50f);
  blob(SB_W + 420 - 550 - 820 * b, SB_H + 480 - 550 - 260 * b, RGB(0x8a, 0x94, 0x60), 0.40f); }
}
/* the glows, small, for the glass over them (made in the tick each frame: they move; never while drawing, no target is nested) */
static GfxTarget glowT; static int glowOk = -1, glowFresh;
void login_glow_bake(void) {
  if (glowOk < 0) glowOk = gfx_target_create(&glowT, 384, 216);
  if (!glowOk) return; { extern unsigned app_frame(void); if (glowFresh && app_frame() % 4) return; } /* (every fourth frame: they drift slowly) */
  gfx_target_begin(&glowT, PAGE | 0xff000000u); login_backdrop_draw(); gfx_target_end(); glowFresh = 1;
}
GLuint login_glow_tex(void) { return glowOk > 0 && glowFresh ? glowT.tex : 0; }
/* the liquid glass over the glows (the bar's), and the accent's glass lit over it when focused */
static void lpill(float x, float y, float w, float h, float r, int foc, int seed) {
  lglass_liquid(login_glow_tex(), x, y, w, h, r, x / SB_W, 1 - y / SB_H, (x + w) / SB_W, 1 - (y + h) / SB_H, foc ? 1.15f : 0.85f, 0, seed, w < 300);
  if (foc) { gfx_rrect_v(x, y, w, h, r, col_alpha(ACC2 | 0xff000000u, 0.46f), col_alpha(ACC | 0xff000000u, 0.36f)); gfx_rrect_v(x, y, w, h, r, WHITE_A(40), WHITE_A(0)); gfx_ring(x, y, w, h, r, 1.2f, WHITE_A(70)); }
  lglass_light(0);
}
void login_backdrop_draw(void) {
  static char url[600]; if (!url[0]) snprintf(url, sizeof url, "file://%s/splashbg.jpg", plat_asset_dir());
  gfx_rect(0, 0, SB_W, SB_H, PAGE | 0xff000000u); float asp; GLuint t = img_get(url, 1920, 1080, &asp);
  if (t) { float u0, v0, u1, v1; img_cover_uv(asp, SB_W / SB_H, 0, &u0, &v0, &u1, &v1); gfx_image(t, 0, 0, SB_W, SB_H, 0, WHITE_A(255), u0, v0, u1, v1); }
  login_glows_draw();
}
static void draw(void) {
  login_glows_draw();
  int rtl = app_rtl();
  /* the box: QR half | divider | form half, centred */
  float h2 = text_line_height(40), qrH = h2 + 10 + text_line_height(24) + 26 + 300 + 20 + text_line_height(24);
  float lin = 18 * 2 + text_line_height(28), fH = h2 + 22 + 3 * (lin + 16) + 10 + (16 * 2 + text_line_height(29)) + 16 + 28;
  float qrW = 300, fW = 520; /* the code's half is as wide as its widest line (the web's flex box), then the box is centred */
  { const char *ls[3] = { T("Sign in with your phone"), T("Scan the code with your camera"), L.stat }; const int px[3] = { 40, 24, 24 }, wt[3] = { 700, 400, 400 };
    for (int i = 0; i < 3; i++) { float w = text_width(ls[i], px[i], wt[i], 0); if (w > qrW) qrW = w; } }
#ifdef SB_WIN
  qrH = 0; qrW = -181; /* the form alone, in the middle */
#endif
  float boxW = qrW + 90 + 1 + 90 + fW, boxH = qrH > fH ? qrH : fH, bx = SB_W / 2 - boxW / 2, by = SB_H / 2 - boxH / 2;
  by -= L.osk.a.v * (osk_height() + 30) / 2; /* the keyboard below: the box moves up to share the screen */
  float doneK = L.done ? ease_apply(EASE_OUT, timer_x(&L.doneT) * 0.6f / 0.45f > 1 ? 1 : timer_x(&L.doneT) * 0.6f / 0.45f) : 0;
  float boxA = L.done ? 1 - (timer_x(&L.doneT) * 0.6f / 0.35f > 1 ? 1 : timer_x(&L.doneT) * 0.6f / 0.35f) : 1;
  if (boxA > 0.001f) {
    gfx_opacity_push(boxA); gfx_scale_push(1 - 0.04f * doneK, 1 - 0.04f * doneK, SB_W / 2, SB_H / 2);
    float inX = L.in.on ? timer_x(&L.in) : (L.revealed ? 1 : 0);
    float k1 = L.revealed ? ease_apply(EASE_OUT, inX * 0.79f / 0.7f > 1 ? 1 : inX * 0.79f / 0.7f) : 0, k2 = L.revealed ? ease_apply(EASE_OUT, (inX * 0.79f - 0.09f) / 0.7f < 0 ? 0 : (inX * 0.79f - 0.09f) / 0.7f) : 0;
    /* QR half */
#ifndef SB_WIN
    float qx = rtl ? bx + boxW - qrW : bx, qcx = qx + qrW / 2, y = by + (boxH - qrH) / 2;
    gfx_opacity_push(k1 < 0.004f ? 0.004f : k1); gfx_offset_push(0, 18 * (1 - k1));
    text_draw(T("Sign in with your phone"), qcx, y, 40, 700, WHITE_A(255), 0, qrW, ALIGN_CENTER); y += h2 + 10;
    text_draw(T("Scan the code with your camera"), qcx, y, 24, 400, WHITE_A(191), 0, qrW, ALIGN_CENTER); y += text_line_height(24) + 26;
    if (L.qrOk) qr_draw(L.link, qcx - 150, y, 300, 18, 12); else gfx_rrect(qcx - 150, y, 300, 300, 18, WHITE_A(255)); y += 300 + 20;
    text_draw(L.stat, qcx, y, 24, 400, WHITE_A(191), 0, qrW, ALIGN_CENTER);
    gfx_offset_pop(); gfx_opacity_pop();
    /* the divider */
    gfx_rect(rtl ? bx + fW + 90 : bx + qrW + 90, by, 1, boxH, WHITE_A((int)(36 * k1)));
#else
    float y; (void)k1;
#endif
    /* the form */
    float fx = rtl ? bx : bx + qrW + 90 + 1 + 90; y = by + (boxH - fH) / 2;
    gfx_opacity_push(k2 < 0.004f ? 0.004f : k2); gfx_offset_push(0, 18 * (1 - k2));
    text_draw(T("Your IPTV account"), rtl ? fx + fW : fx, y, 40, 700, WHITE_A(255), 0, fW, rtl ? ALIGN_RIGHT : ALIGN_LEFT); y += h2 + 22;
    static const char *const HINT[3] = { "Server address", "Username", "Password" };
    for (int f = 0; f < 3; f++) { int foc = L.zone == f; const char *v = field_of(f, NULL); char shown[512]; if (f == 2) { size_t n = 0; for (const char *p = v; *p; p++) if ((*p & 0xc0) != 0x80) n++; for (size_t i = 0; i < n && i < 120; i++) { shown[i * 3] = (char)0xe2; shown[i * 3 + 1] = (char)0x80; shown[i * 3 + 2] = (char)0xa2; } shown[(n < 120 ? n : 120) * 3] = 0; } else snprintf(shown, sizeof shown, "%s", v);
      float nx = foc ? nudge_x(&L.nudge) : 0, ny = foc ? nudge_y(&L.nudge) : 0;
      hit_add(fx, y, fW, lin, zone_focus, NULL, f, 0);
      lpill(fx + nx, y + ny, fW, lin, lin / 2, foc, 4 + f);
      if (f == 0 && foc && L.editing) { const char *p = shown; while (*p && text_width(p, 28, 400, 0) > fW - 60) { p++; while (((unsigned char)*p & 0xc0) == 0x80) p++; } memmove(shown, p, strlen(p) + 1); } /* (a long address: its end, where the typing is) */
      if (shown[0]) text_draw(shown, rtl ? fx + fW - 26 + nx : fx + 26 + nx, y + 18 + ny, 28, 400, WHITE_A(255), 0, fW - 52, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
      else text_draw(T(HINT[f]), rtl ? fx + fW - 26 + nx : fx + 26 + nx, y + 18 + ny, 28, 400, WHITE_A(133), 0, fW - 52, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
      if (foc && L.editing && ((int)(app_now() * 2) & 1)) { float cw = text_width(shown, 28, 400, 0); gfx_rect((rtl ? fx + fW - 26 - cw - 3 : fx + 26 + cw + 2) + nx, y + 18 + 2 + ny, 3, text_line_height(28) - 4, WHITE_A(255)); }
      y += lin + 16; }
    y += 10; { int foc = L.zone == Z_BTN; const char *lbl = T("Sign in"); float bw = text_width(lbl, 29, 700, 0.2f) + 92, bh = 16 * 2 + text_line_height(29), bxx = fx + fW / 2 - bw / 2;
      float nx = foc ? nudge_x(&L.nudge) : 0, ny = foc ? nudge_y(&L.nudge) : 0;
      hit_add(bxx, y, bw, bh, zone_focus, NULL, Z_BTN, 0);
      lpill(bxx + nx, y + ny, bw, bh, bh / 2, foc, 7);
      text_draw(lbl, bxx + bw / 2 + nx, y + 16 + ny, 29, 700, WHITE_A(255), 0.2f, 0, ALIGN_CENTER); y += bh + 16; }
    if (L.err[0]) text_draw(L.err, rtl ? fx + fW : fx, y, 24, 400,
 RGB(0xff, 0x9a, 0x9a), 0, fW, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
    if (L.osk.a.v > 0.001f) { float kw = 10 * 76 + 9 * 8; osk_draw(&L.osk, fx + fW / 2 - kw / 2 + (L.osk.a.v < 1 ? 0 : 0), by + boxH + 30, kw); } /* the TV's keyboard under the fields */
    gfx_offset_pop(); gfx_opacity_pop();
    gfx_scale_pop(); gfx_opacity_pop();
  }
  if (L.done) { /* "Signed in! Loading…" with the running line */
    float x = timer_x(&L.doneT) * 0.6f; float da = x < 0.2f ? 0 : (x - 0.2f) / 0.4f > 1 ? 1 : (x - 0.2f) / 0.4f;
    login_loading_draw(L.doneAt, da);
  }
}
void login_loading_draw(double since, float a) {
  if (a <= 0.004f) return; gfx_opacity_push(a);
  { static XLine xl; static WlSlot ws; /* a light line over it while a big library comes in (core/waitlines): the same place, nothing moves */
    xline_draw_w(&xl, xline_wait(&ws, (unsigned)(since * 1000), T("Signed in! Loading…"), 1, WL_SIGNIN, WL_ACT_NONE, 0), SB_W / 2, SB_H / 2 - 44, 32, 700, 0, WHITE_A(255), 0, ALIGN_CENTER); }
  float ly = SB_H / 2 - 44 + text_line_height(32) + 28, lx = SB_W / 2 - 190; gfx_rrect(lx, ly, 380, 4, 2, WHITE_A(31));
  gfx_clip_push(lx, ly, 380, 4); float ph = fmodf((float)(app_now() - since) / 1.25f, 1), p = ease_apply(EASE_IN_OUT, ph), sx = lx + 380 * 0.42f * (-1 + 3.4f * p);
  gfx_rrect_h(sx, ly, 380 * 0.21f, 4, 2, col_alpha(ACC2, 0), ACC2); gfx_rrect_h(sx + 380 * 0.21f, ly, 380 * 0.21f, 4, 2, ACC2, col_alpha(ACC2, 0)); gfx_clip_pop();
  gfx_opacity_pop();
}
Screen loginScreen = { enter, leave, key, tick, draw, NULL, NULL, text };
