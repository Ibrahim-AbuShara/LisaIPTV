/* The Linux preview plays no picture: platform/mac/video_mac.c stands in for a player (a clock, its states, every
   address it is given in the log). These are the parts of it that the Mac gives to AVFoundation. */
#include "core/video.h"
#include "ui/gfx.h"
#include <stdint.h>
int  video_mac_real(void) { return 0; }
void video_mac_radius(float r) { (void)r; }
void video_mac_underlay(void) {}
void video_mac_hole(float x, float y, float w, float h, float r, float a) { gfx_rrect(x, y, w, h, r, BLACK_A((int)(255 * (a > 1 ? 1 : a)))); }
/* With SB_SHOW (a window on screen) or SB_REAL_VIDEO=1 the stream really plays, in a window of its own: ffplay, started
   here with the address as its argument. Only one at a time, so the account's one connection is respected */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
static pid_t pid; static VidState st = VID_IDLE; static double t0, base, pausedAt; static char url[4200]; static int vol = 100;
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void stop(void) { if (pid > 0) { kill(pid, SIGCONT); kill(pid, SIGKILL); waitpid(pid, NULL, 0); } pid = 0; }
static void start(double at) { stop(); base = at; t0 = mono(); pausedAt = 0; char ss[32], v[8]; snprintf(ss, sizeof ss, "%.1f", at); snprintf(v, sizeof v, "%d", vol);
  pid = fork(); if (pid == 0) { execlp("ffplay", "ffplay", "-loglevel", "error", "-autoexit", "-window_title", "LisaIPTV: video", "-x", "960", "-y", "540", "-volume", v, "-i", url, at > 0 ? "-ss" : (char *)NULL, ss, (char *)NULL); _exit(127); }
  st = pid > 0 ? VID_LOADING : VID_ERROR; }
void av_load(const char *u) { snprintf(url, sizeof url, "%s", u); start(0); }
void av_unload(void) { stop(); st = VID_IDLE; }
void av_play(void) { if (pid > 0 && pausedAt) { kill(pid, SIGCONT); t0 += mono() - pausedAt; pausedAt = 0; st = VID_PLAYING; } }
void av_pause(void) { if (pid > 0 && !pausedAt) { kill(pid, SIGSTOP); pausedAt = mono(); st = VID_PAUSED; } }
void av_seek(double s) { if (url[0]) start(s < 0 ? 0 : s); }
void av_rejoin(void) { if (url[0]) start(0); }
void av_pump(void) { int r; if (pid > 0 && waitpid(pid, &r, WNOHANG) == pid) { pid = 0; st = WIFEXITED(r) && !WEXITSTATUS(r) && mono() - t0 > 5 ? VID_ENDED : VID_ERROR; } else if (st == VID_LOADING && mono() - t0 > 2) st = VID_PLAYING; }
double av_time(void) { return st == VID_IDLE ? 0 : base + (pausedAt ? pausedAt : mono()) - t0; }
VidState av_state(void) { return st; } int av_live(void) { return st == VID_PLAYING || st == VID_PAUSED; } int av_has_media(void) { return pid > 0; }
const char *av_error(void) { return st == VID_ERROR ? "ffplay could not play it" : ""; }
void av_volume(int pct, int easeMs) { (void)easeMs; vol = pct; }
int  av_edges(uint32_t *o) { (void)o; return 0; } void av_rate(float r) { (void)r; } 
/* (ffplay does not say how long the file is: two hours stand in for it, so a film just begun does not count as watched) */
double av_duration(void) { return pid > 0 && (strstr(url, "/movie/") || strstr(url, "/series/")) ? (getenv("SB_TEST_DUR") ? atof(getenv("SB_TEST_DUR")) : 7200) : 0; } double av_buffered(void) { return 0; }
int  av_width(void) { return 1920; } int av_height(void) { return 1080; } double av_fps(void) { return 0; }
int  av_audio_tracks(VidTrack *o, int max) { (void)o; (void)max; return 0; } int av_audio_current(void) { return 0; } void av_select_audio(int idx) { (void)idx; }
void av_window(float x, float y, float w, float h) { (void)x; (void)y; (void)w; (void)h; } void av_crop(int sx, int sy, int sw, int sh, float dx, float dy, float dw, float dh) { (void)sx; (void)sy; (void)sw; (void)sh; (void)dx; (void)dy; (void)dw; (void)dh; }
