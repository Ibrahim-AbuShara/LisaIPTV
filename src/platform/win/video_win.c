/* The player on Windows: libmpv decodes (on the graphics chip where it can) and plays the sound; its picture goes into a
   texture, drawn where the TV's video plane would be (video_mac_underlay, video_mac_hole: the names the drawing code asks
   for on every computer). Everything here runs on the main thread; libmpv works on its own and is asked nothing that waits,
   but once when a file has just opened. Addresses hold the account's name and password: they are never logged. */
#include "core/video.h"
#include "ui/gfx.h"
#include "platform/plat.h"
#include "core/update.h"
#include <mpv/client.h>
#include <mpv/render_gl.h>
#include <math.h>

enum { O_TIME = 1, O_DUR, O_CACHE, O_BUFFERING, O_SEEKING, O_EOF, O_W, O_H, O_FPS, O_GAMMA, O_TRACKS };
#define CMD_LOAD 1000000u
static mpv_handle *m; static mpv_render_context *rc; static volatile LONG frameDue;
static char url[4400], err[160]; static unsigned gen; static int64_t entry; static int loading, opened, shown, failed, paused, live, at_end, buffering, seeking;
static double tPos, dur, cacheEnd, fps, wantDur, seekTo = -1, pendSeek = -1; static int vw, vh; static char gamma_[24];
static double seekAt;
#define MAXT 32
typedef struct { VidTrack t; int64_t id; int sel; } Trk;
static Trk aud[MAXT], sub[MAXT]; static int naud, nsub, subWant = -1;
static float vol = 100, volTo = 100, volStep; static double lastPump; static int silent;
static GfxTarget pic; static float wx, wy, ww = SB_W, wh = SB_H, rad; static int crop, cx, cy, cw, ch;
static double now_s(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

static void on_render(void *u) { (void)u; InterlockedExchange(&frameDue, 1); }
static void *gl_proc(void *u, const char *n) { (void)u; return SDL_GL_GetProcAddress(n); }
static void opt(const char *k, const char *v) { int r = mpv_set_option_string(m, k, v); if (r < 0) fprintf(stderr, "[video] mpv option %s: %s\n", k, mpv_error_string(r)); }
static int start(void) {
  static int tried; if (rc) return 1; if (tried) return 0; tried = 1;
  m = mpv_create(); if (!m) { fprintf(stderr, "[video] mpv: no player\n"); return 0; }
  char ua[80], ca[1100]; snprintf(ua, sizeof ua, "LisaIPTV/%s (Windows) libmpv", update_current()); snprintf(ca, sizeof ca, "%s/cacert.pem", plat_asset_dir());
  opt("config", "no"); opt("terminal", "no"); opt("vo", "libmpv"); opt("hwdec", getenv("SB_HWDEC") ? getenv("SB_HWDEC") : "auto-copy-safe"); opt("idle", "yes"); opt("keep-open", "yes");
  opt("osc", "no"); opt("osd-level", "0"); opt("input-default-bindings", "no"); opt("input-vo-keyboard", "no"); opt("load-scripts", "no"); opt("ytdl", "no"); opt("audio-display", "no");
  opt("sub-auto", "no"); opt("audio-file-auto", "no"); opt("sid", "no"); opt("audio-client-name", "LisaIPTV"); opt("audio-fallback-to-null", "yes"); opt("user-agent", ua);
  opt("cache", "yes"); opt("demuxer-max-bytes", "150MiB"); opt("demuxer-max-back-bytes", "50MiB"); opt("network-timeout", "25"); opt("tls-verify", "yes"); opt("tls-ca-file", ca);
  if (getenv("SB_AO")) opt("ao", getenv("SB_AO"));
  mpv_request_log_messages(m, "warn");
  int r = mpv_initialize(m); if (r < 0) { fprintf(stderr, "[video] mpv: %s\n", mpv_error_string(r)); mpv_terminate_destroy(m); m = NULL; return 0; }
  mpv_opengl_init_params gi = { gl_proc, NULL };
  mpv_render_param p[] = { { MPV_RENDER_PARAM_API_TYPE, (void *)MPV_RENDER_API_TYPE_OPENGL }, { MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gi }, { MPV_RENDER_PARAM_INVALID, NULL } };
  r = mpv_render_context_create(&rc, m, p); if (r < 0) { fprintf(stderr, "[video] mpv's drawing: %s\n", mpv_error_string(r)); mpv_terminate_destroy(m); m = NULL; rc = NULL; return 0; }
  mpv_render_context_set_update_callback(rc, on_render, NULL);
  mpv_observe_property(m, O_TIME, "time-pos", MPV_FORMAT_DOUBLE); mpv_observe_property(m, O_DUR, "duration", MPV_FORMAT_DOUBLE); mpv_observe_property(m, O_CACHE, "demuxer-cache-time", MPV_FORMAT_DOUBLE);
  mpv_observe_property(m, O_BUFFERING, "paused-for-cache", MPV_FORMAT_FLAG); mpv_observe_property(m, O_SEEKING, "seeking", MPV_FORMAT_FLAG); mpv_observe_property(m, O_EOF, "eof-reached", MPV_FORMAT_FLAG);
  mpv_observe_property(m, O_W, "dwidth", MPV_FORMAT_INT64); mpv_observe_property(m, O_H, "dheight", MPV_FORMAT_INT64); mpv_observe_property(m, O_FPS, "container-fps", MPV_FORMAT_DOUBLE);
  mpv_observe_property(m, O_GAMMA, "video-params/gamma", MPV_FORMAT_STRING); mpv_observe_property(m, O_TRACKS, "track-list", MPV_FORMAT_NODE);
  char *v = mpv_get_property_string(m, "mpv-version"); fprintf(stderr, "[video] %s\n", v ? v : "mpv"); mpv_free(v); return 1; }
void video_win_shutdown(void) { if (rc) { mpv_render_context_free(rc); rc = NULL; } if (m) { mpv_terminate_destroy(m); m = NULL; } }
int video_init(const char *appId) { (void)appId; return 1; }

/* ---- one file ---- */
static void set_flag(const char *k, int v) { if (m) mpv_set_property_async(m, 0, k, MPV_FORMAT_FLAG, &v); }
static void set_dbl(const char *k, double v) { if (m) mpv_set_property_async(m, 0, k, MPV_FORMAT_DOUBLE, &v); }
static void set_str(const char *k, const char *v) { if (m) mpv_set_property_async(m, 0, k, MPV_FORMAT_STRING, (void *)&v); }
static void forget(void) { entry = -1; opened = shown = failed = at_end = buffering = seeking = 0; tPos = dur = cacheEnd = fps = 0; vw = vh = 0; gamma_[0] = 0; naud = nsub = 0; subWant = -1; seekTo = pendSeek = -1; err[0] = 0; crop = 0; }
static void load(void) { forget(); loading = 1; paused = 0; gen++;
  if (!start()) { loading = 0; failed = 1; snprintf(err, sizeof err, "the video player could not start"); return; }
  vol = silent ? 0 : volTo; volStep = 0; set_dbl("volume", vol); set_flag("pause", 0); set_str("sid", "no"); set_str("aid", "auto");
  const char *a[] = { "loadfile", url, "replace", NULL }; mpv_command_async(m, CMD_LOAD + gen, a); }
void video_load(const char *u) { snprintf(url, sizeof url, "%s", u ? u : ""); live = 0; wantDur = 0; if (!url[0]) { video_unload(); return; } fprintf(stderr, "[video] opening a %s address\n", !strncmp(url, "https", 5) ? "https" : !strncmp(url, "http", 4) ? "http" : "local"); load(); }
void video_load_timed(const char *base, double durSec) { char u[4300]; snprintf(u, sizeof u, "%s?t=0", base); video_load(u); wantDur = durSec; }
void video_unload(void) { int had = loading || opened || failed; forget(); loading = 0; url[0] = 0; gen++; if (m && had) { const char *a[] = { "stop", NULL }; mpv_command_async(m, 0, a); } if (pic.fbo) { gfx_target_free(&pic); memset(&pic, 0, sizeof pic); } }
void video_set_live(int on) { live = on; }
void video_live_rejoin(void) { if (!url[0]) return; int l = live; load(); live = l; }
void video_play(void) { paused = 0; set_flag("pause", 0); }
void video_pause(void) { paused = 1; set_flag("pause", 1); }
void video_set_rate(float r) { if (start()) set_dbl("speed", r); }
int video_rate_refused(void) { return 0; }
static void do_seek(double s) { char t[32]; snprintf(t, sizeof t, "%.3f", s); const char *a[] = { "seek", t, "absolute+exact", NULL }; mpv_command_async(m, 0, a); seekTo = s; seekAt = now_s(); at_end = 0; if (!paused) set_flag("pause", 0); }   /* (at the end libmpv has paused itself) */
void video_seek(double s) { if (s < 0) s = 0; if (!m || !(loading || opened)) return; if (!opened) pendSeek = s; else do_seek(s); }
double video_time(void) { return pendSeek >= 0 ? pendSeek : seekTo >= 0 ? seekTo : tPos; }
double video_duration(void) { return !opened || live ? 0 : wantDur > 0 ? wantDur : dur; }
double video_buffered_end(void) { return cacheEnd > video_time() ? cacheEnd : video_time(); }
VidState video_state(void) { if (failed) return VID_ERROR; if (!loading && !opened) return VID_IDLE; if (!shown) return VID_LOADING; if (at_end) return VID_ENDED; if (paused) return VID_PAUSED; return buffering || seekTo >= 0 ? VID_BUFFERING : VID_PLAYING; }
const char *video_error(void) { return err; }
int video_live(void) { return shown; }
int video_has_media(void) { return opened; }
int video_settling(void) { return pendSeek >= 0 || seekTo >= 0; }
int video_width(void) { return shown ? vw : 0; }
int video_height(void) { return shown ? vh : 0; }
double video_fps(void) { return shown ? fps : 0; }
int video_hdr(char *out, int cap) { if (cap > 0) out[0] = 0; if (!shown || !gamma_[0]) return 0; snprintf(out, (size_t)cap, "%s", !strcmp(gamma_, "pq") ? "HDR10" : !strcmp(gamma_, "hlg") ? "HLG" : "none"); return 1; }
void video_set_volume(int pct, int easeMs) { volTo = (float)(pct < 0 ? 0 : pct > 100 ? 100 : pct); silent = 0; if (easeMs <= 0) { vol = volTo; volStep = 0; set_dbl("volume", vol); } else volStep = (volTo - vol) / (easeMs / 1000.0f); }
void video_start_silent(int on) { silent = on; }

/* ---- its tracks ---- */
static const mpv_node *nget(const mpv_node *n, const char *k) { if (n->format != MPV_FORMAT_NODE_MAP) return NULL; for (int i = 0; i < n->u.list->num; i++) if (!strcmp(n->u.list->keys[i], k)) return &n->u.list->values[i]; return NULL; }
static const char *nstr(const mpv_node *n, const char *k) { const mpv_node *v = nget(n, k); return v && v->format == MPV_FORMAT_STRING ? v->u.string : ""; }
static int64_t nint(const mpv_node *n, const char *k) { const mpv_node *v = nget(n, k); return !v ? 0 : v->format == MPV_FORMAT_INT64 ? v->u.int64 : v->format == MPV_FORMAT_FLAG ? v->u.flag : 0; }
static void tracks(const mpv_node *l) { naud = nsub = 0; if (!l || l->format != MPV_FORMAT_NODE_ARRAY) return;
  for (int i = 0; i < l->u.list->num; i++) { const mpv_node *n = &l->u.list->values[i]; const char *ty = nstr(n, "type"); int a = !strcmp(ty, "audio"); if ((!a && strcmp(ty, "sub")) || nint(n, "external")) continue;
    int *k = a ? &naud : &nsub; if (*k >= MAXT) continue; Trk *t = &(a ? aud : sub)[*k]; memset(t, 0, sizeof *t); t->id = nint(n, "id"); t->sel = (int)nint(n, "selected"); t->t.idx = (*k)++; t->t.forced = (int)nint(n, "forced");
    t->t.channels = (int)nint(n, "demux-channel-count"); snprintf(t->t.lang, sizeof t->t.lang, "%s", nstr(n, "lang")); snprintf(t->t.name, sizeof t->t.name, "%s", nstr(n, "title")); snprintf(t->t.codec, sizeof t->t.codec, "%s", nstr(n, "codec")); } }
static int give(const Trk *f, int n, VidTrack *o, int max) { if (n > max) n = max; for (int i = 0; i < n; i++) o[i] = f[i].t; return n; }
int video_audio_tracks(VidTrack *o, int max) { return give(aud, naud, o, max); }
int video_text_tracks(VidTrack *o, int max) { return give(sub, nsub, o, max); }
int video_audio_current(void) { for (int i = 0; i < naud; i++) if (aud[i].sel) return i; return 0; }
static void pick(const char *k, int64_t id) { char b[24]; snprintf(b, sizeof b, "%lld", (long long)id); set_str(k, b); }
void video_select_audio(int i) { if (i >= 0 && i < naud) pick("aid", aud[i].id); }
void video_select_text(int i) { subWant = i; if (i < 0) set_str("sid", "no"); else if (i < nsub) pick("sid", sub[i].id); }
int video_audio_plays(int i) { (void)i; return 1; }        /* (DTS and TrueHD too) */
int video_audio_unsupported(void) { return 0; }
int video_draws_pictures(void) { return 1; }               /* (picture subtitles: libmpv draws them) */

/* ---- where it shows ---- */
VidPlaneCaps video_plane_caps(void) { VidPlaneCaps c = { 1, 0, 0, 0 }; return c; }
void video_set_window(float x, float y, float w, float h) { wx = x; wy = y; ww = w; wh = h; crop = 0; }
int video_partial_plane(void) { return 1; }
int video_set_crop(int sx, int sy, int sw, int sh, float dx, float dy, float dw, float dh) { video_set_window(dx, dy, dw, dh); crop = 1; cx = sx; cy = sy; cw = sw; ch = sh; return 1; }
void video_set_surface(int w, int h) { (void)w; (void)h; }
int video_edge_colors(uint32_t *o) { (void)o; return 0; }
int video_mac_real(void) { return opened && shown; }
void video_mac_radius(float r) { rad = r; }
static int uv(float *u0, float *v0, float *u1, float *v1) { if (!shown || !pic.tex || vw <= 0 || vh <= 0) return 0; *u0 = *v0 = 0; *u1 = *v1 = 1;
  if (crop) { *u0 = (float)cx / vw; *v0 = (float)cy / vh; *u1 = (float)(cx + cw) / vw; *v1 = (float)(cy + ch) / vh; } return 1; }
/* a window of another shape than the picture: the picture whole in its middle, as a TV's plane shows it */
static void fitted(float *x, float *y, float *w, float *h) { *x = wx; *y = wy; *w = ww; *h = wh; if (crop || vw <= 0 || vh <= 0) return; float a = (float)vw / vh; if (ww / wh > a) { *w = wh * a; *x = wx + (ww - *w) / 2; } else { *h = ww / a; *y = wy + (wh - *h) / 2; } }
void video_mac_underlay(void) { float u0, v0, u1, v1, x, y, w, h; if (!uv(&u0, &v0, &u1, &v1)) return; fitted(&x, &y, &w, &h);
  gfx_rect(wx, wy, ww, wh, 0xff000000u); gfx_image(pic.tex, x, y, w, h, rad, 0xffffffffu, u0, v0, u1, v1); }
void video_mac_hole(float x, float y, float w, float h, float r, float a) { float u0, v0, u1, v1, px, py, pw, ph; if (!uv(&u0, &v0, &u1, &v1) || ww <= 0 || wh <= 0) return; fitted(&px, &py, &pw, &ph);
  int al = (int)(255 * (a > 1 ? 1 : a)); gfx_rrect(x, y, w, h, r, BLACK_A(al)); float X0 = x > px ? x : px, Y0 = y > py ? y : py, X1 = x + w < px + pw ? x + w : px + pw, Y1 = y + h < py + ph ? y + h : py + ph; if (X1 <= X0 || Y1 <= Y0) return;
  float fu = (X0 - px) / pw, fv = (Y0 - py) / ph, gu = (X1 - px) / pw, gv = (Y1 - py) / ph;
  gfx_image(pic.tex, X0, Y0, X1 - X0, Y1 - Y0, r, WHITE_A(al), u0 + (u1 - u0) * fu, v0 + (v1 - v0) * fv, u0 + (u1 - u0) * gu, v0 + (v1 - v0) * gv); }

/* the newest frame into the texture: as large as the screen shows it, never larger than the app's own picture */
static void draw_frame(void) {
  if (!(mpv_render_context_update(rc) & MPV_RENDER_UPDATE_FRAME)) return;
  int w = 16, h = 9; if (vw > 0 && vh > 0) { float sw = SB_W * gfx_scale(), sh = SB_H * gfx_scale(), k = sw / vw < sh / vh ? sw / vw : sh / vh; w = (int)(vw * k + 0.5f); h = (int)(vh * k + 0.5f); if (w < 16) w = 16; if (h < 9) h = 9; }
  if (!pic.fbo || pic.w != w || pic.h != h) { if (pic.fbo) gfx_target_free(&pic); memset(&pic, 0, sizeof pic); if (!gfx_target_create(&pic, w, h)) { memset(&pic, 0, sizeof pic); return; } }
  GLint fbo, vp[4], buf, un; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo); glGetIntegerv(GL_VIEWPORT, vp); glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buf); glGetIntegerv(GL_UNPACK_ALIGNMENT, &un);
  GLboolean blend = glIsEnabled(GL_BLEND), sc = glIsEnabled(GL_SCISSOR_TEST); GLint s1, d1, s2, d2; glGetIntegerv(GL_BLEND_SRC_RGB, &s1); glGetIntegerv(GL_BLEND_DST_RGB, &d1); glGetIntegerv(GL_BLEND_SRC_ALPHA, &s2); glGetIntegerv(GL_BLEND_DST_ALPHA, &d2);
  glDisable(GL_SCISSOR_TEST);
  mpv_opengl_fbo f = { (int)pic.fbo, w, h, GL_RGBA8 }; int flip = 0, block = 0;
  mpv_render_param p[] = { { MPV_RENDER_PARAM_OPENGL_FBO, &f }, { MPV_RENDER_PARAM_FLIP_Y, &flip }, { MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block }, { MPV_RENDER_PARAM_INVALID, NULL } };
  mpv_render_context_render(rc, p);
  glUseProgram(0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0); glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo); glViewport(vp[0], vp[1], vp[2], vp[3]); glBindBuffer(GL_ARRAY_BUFFER, (GLuint)buf); glPixelStorei(GL_UNPACK_ALIGNMENT, un);
  if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND); if (sc) glEnable(GL_SCISSOR_TEST); glBlendFuncSeparate((GLenum)s1, (GLenum)d1, (GLenum)s2, (GLenum)d2); gfx_invalidate_state();
  if (!shown && opened && vw > 0) { shown = 1; char *hw = mpv_get_property_string(m, "hwdec-current"), *ao = mpv_get_property_string(m, "current-ao"); fprintf(stderr, "[video] first picture %dx%d, decoder: %s, sound: %s\n", vw, vh, hw && strcmp(hw, "no") ? hw : "the processor", ao ? ao : "none"); mpv_free(hw); mpv_free(ao); } }

static void prop(uint64_t id, const mpv_event_property *p) { int none = p->format == MPV_FORMAT_NONE; double d = p->format == MPV_FORMAT_DOUBLE ? *(double *)p->data : 0; int f = p->format == MPV_FORMAT_FLAG ? *(int *)p->data : 0; int64_t i = p->format == MPV_FORMAT_INT64 ? *(int64_t *)p->data : 0;
  switch (id) {
    case O_TIME: if (!none) tPos = d < 0 ? 0 : d; break; case O_DUR: dur = d; break; case O_CACHE: cacheEnd = d; break; case O_BUFFERING: buffering = f; break; case O_SEEKING: seeking = f; break; case O_EOF: at_end = f; break;
    case O_W: if (i > 0) vw = (int)i; break; case O_H: if (i > 0) vh = (int)i; break; case O_FPS: fps = d; break;
    case O_GAMMA: snprintf(gamma_, sizeof gamma_, "%s", p->format == MPV_FORMAT_STRING ? *(char **)p->data : ""); break;
    case O_TRACKS: if (p->format == MPV_FORMAT_NODE) { int had = nsub; tracks(p->data); if (subWant >= 0 && had <= subWant && nsub > subWant) video_select_text(subWant); } break;
    default: break; } }
/* a file has just opened: what the notices may still bring late is asked for once */
static void file_open(void) { opened = 1; double d; int64_t i; mpv_node n;
  if (mpv_get_property(m, "duration", MPV_FORMAT_DOUBLE, &d) >= 0) dur = d; else dur = 0;
  if (mpv_get_property(m, "dwidth", MPV_FORMAT_INT64, &i) >= 0 && i > 0) vw = (int)i; if (mpv_get_property(m, "dheight", MPV_FORMAT_INT64, &i) >= 0 && i > 0) vh = (int)i;
  if (mpv_get_property(m, "container-fps", MPV_FORMAT_DOUBLE, &d) >= 0) fps = d;
  if (mpv_get_property(m, "track-list", MPV_FORMAT_NODE, &n) >= 0) { tracks(&n); mpv_free_node_contents(&n); }
  if (subWant >= 0) video_select_text(subWant); if (paused) set_flag("pause", 1);
  if (pendSeek >= 0) { double s = pendSeek; pendSeek = -1; do_seek(s); } }
void video_pump(void) {
  if (!m) return; double t = now_s(), dt = lastPump > 0 ? t - lastPump : 0; lastPump = t;
  if (volStep != 0) { vol += volStep * (float)dt; if ((volStep > 0 && vol >= volTo) || (volStep < 0 && vol <= volTo)) { vol = volTo; volStep = 0; } set_dbl("volume", vol); }
  for (;;) { mpv_event *e = mpv_wait_event(m, 0); if (e->event_id == MPV_EVENT_NONE) break;
    int mine = entry >= 0;
    switch (e->event_id) {
      case MPV_EVENT_COMMAND_REPLY: if (e->reply_userdata != CMD_LOAD + gen) break;
        if (e->error < 0) { loading = 0; failed = 1; snprintf(err, sizeof err, "%s", mpv_error_string(e->error)); }
        else { const mpv_event_command *c = e->data; entry = nint(&c->result, "playlist_entry_id"); } break;
      case MPV_EVENT_FILE_LOADED: if (mine) file_open(); break;
      case MPV_EVENT_PLAYBACK_RESTART: if (!mine || !opened) break; { double p; if (seekTo >= 0 && mpv_get_property(m, "time-pos", MPV_FORMAT_DOUBLE, &p) >= 0 && (fabs(p - seekTo) < 10 || now_s() - seekAt > 3)) { tPos = p; seekTo = -1; } } if (vw <= 0) shown = 1; break;   /* (a sound-only file has no first picture) */
      case MPV_EVENT_END_FILE: { const mpv_event_end_file *x = e->data; if (!mine || x->playlist_entry_id != entry) break;
        if (x->reason == MPV_END_FILE_REASON_ERROR) { failed = 1; loading = opened = 0; snprintf(err, sizeof err, "%s", mpv_error_string(x->error)); fprintf(stderr, "[video] stopped: %s\n", err); }
        else if (x->reason == MPV_END_FILE_REASON_EOF) { if (shown) at_end = 1; else { failed = 1; loading = opened = 0; snprintf(err, sizeof err, "nothing to play in it"); } } break; }
      case MPV_EVENT_PROPERTY_CHANGE: if (opened) prop(e->reply_userdata, e->data); break;
      case MPV_EVENT_LOG_MESSAGE: { const mpv_event_log_message *l = e->data; static double at; static int n; if (t - at > 10) { at = t; n = 0; }
        if (strstr(l->text, "gl_fb_query")) break;   /* (OpenGL 2.1 cannot say how deep our target is; asked again with every frame, and harmless) */
        if (n++ < 8) { if (strstr(l->text, "://") || strchr(l->text, '/')) fprintf(stderr, "[video] mpv %s: (a message with an address in it, left out)\n", l->prefix); else fprintf(stderr, "[video] mpv %s: %s", l->prefix, l->text); } break; }
      default: break; } }
  if (seekTo >= 0 && !seeking && now_s() - seekAt > 1.5 && !buffering) seekTo = -1;   /* (a seek refused: the time as it is) */
  if (InterlockedExchange(&frameDue, 0)) draw_frame();
}
/* the screen stays on while something plays, and may sleep in the menus */
void video_ss_tick(void) { static int on = -1; int p = video_state() == VID_PLAYING || video_state() == VID_BUFFERING || video_state() == VID_LOADING; if (p == on) return; on = p; if (p) SDL_DisableScreenSaver(); else SDL_EnableScreenSaver(); }
