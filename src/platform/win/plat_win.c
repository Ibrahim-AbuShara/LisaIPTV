/* Windows: a window (F11 or Alt+Enter: the whole screen), the keyboard and the mouse standing in for the remote, the
   data in %LOCALAPPDATA%\LisaIPTV. */
#include "platform/plat.h"
#define SB_GL_DEFINE 1
#include "ui/gfx.h"
#include "platform/win/plat_win.h"
#include "core/keys.h"
#include "core/video.h"
#include "core/applog.h"
#include <shellapi.h>

#define X(T, n) T n;
SB_GL_LIST(X)
#undef X
static char assetDir[1024], dataDir[1024], locale[32]; static SDL_Window *window;

/* before main: files are read and written byte for byte, as on the TV */
__attribute__((constructor)) static void binary_files(void) { _set_fmode(_O_BINARY); }

/* a crash: one line in the kept log saying where (module + offset), so the next start knows how the last one ended */
static LONG WINAPI on_crash(EXCEPTION_POINTERS *x) {
  char m[MAX_PATH] = "?", p[1100], b[400]; HMODULE h = NULL; void *at = x->ExceptionRecord->ExceptionAddress;
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, at, &h)) GetModuleFileNameA(h, m, sizeof m);
  const char *n = strrchr(m, '\\'); int k = snprintf(b, sizeof b, "[crash] signal 11\n[crash] windows %08lx in %s + 0x%llx\n[crash] end\n", (unsigned long)x->ExceptionRecord->ExceptionCode, n ? n + 1 : m, (unsigned long long)((char *)at - (char *)h));
  snprintf(p, sizeof p, "%s\\applog.log", dataDir); HANDLE f = CreateFileA(p, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
  if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, b, (DWORD)k, &w, NULL); CloseHandle(f); }
  return EXCEPTION_EXECUTE_HANDLER; }

void plat_pre_init(const char *appId) { (void)appId;
  SDL_SetMainReady();
  if (_get_osfhandle(2) < 0 || _fileno(stderr) < 0) { if (!freopen("NUL", "wb", stderr)) {} if (_fileno(stderr) != 2) _dup2(_fileno(stderr), 2); }   /* (started from the desktop: no console, no stderr) */
  WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
  char exe[1000]; DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe); char *s = n ? strrchr(exe, '\\') : NULL; if (s) *s = 0; else snprintf(exe, sizeof exe, ".");
  for (char *c = exe; *c; c++) if (*c == '\\') *c = '/';
  if (getenv("SB_ASSETS")) snprintf(assetDir, sizeof assetDir, "%s", getenv("SB_ASSETS")); else snprintf(assetDir, sizeof assetDir, "%s/assets", exe);
  const char *own = getenv("SB_DATA"), *la = getenv("LOCALAPPDATA");   /* (SB_DATA: a test run's own folder) */
  if (own) snprintf(dataDir, sizeof dataDir, "%s", own); else snprintf(dataDir, sizeof dataDir, "%s\\LisaIPTV", la ? la : exe);
  for (char *c = dataDir; *c; c++) if (*c == '\\') *c = '/';
  _mkdir(dataDir);
  if (!own) { /* one at a time: a second start brings the first one's window up (two would write over each other's settings) */
    CreateMutexA(NULL, FALSE, "LisaIPTV-running"); if (GetLastError() == ERROR_ALREADY_EXISTS) { HWND w = FindWindowA("LisaIPTV", NULL); if (w) { if (IsIconic(w)) ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); } ExitProcess(0); } }
  if (!getenv("SB_HIDDEN")) _putenv_s("SB_SHOW", "1");   /* (the preview's switch for a window on screen) */
  SDL_RegisterApp("LisaIPTV", 0, NULL); SDL_SetHint(SDL_HINT_APP_NAME, "LisaIPTV");
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2"); SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1"); SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
  applog_start(dataDir); SetUnhandledExceptionFilter(on_crash);
}
void plat_post_window(SDL_Window *w) { window = w; }
const char *plat_asset_dir(void) { return assetDir; }
const char *plat_data_dir(void) { return dataDir; }

/* ---- the window ---- */
static void mark_path(char *p, size_t n) { snprintf(p, n, "%s/fullscreen", dataDir); }
static int full_kept(void) { char p[1100]; mark_path(p, sizeof p); return !access(p, F_OK); }
void plat_window_size(int *w, int *h, Uint32 *flags) {
  int ww = 1280, hh = 720; const char *s = getenv("SB_WINDOW");
  if (s && sscanf(s, "%dx%d", &ww, &hh) == 2 && ww > 100 && hh > 100) {}
  else { SDL_Rect r; if (!SDL_GetDisplayUsableBounds(0, &r)) { ww = r.w * 4 / 5; hh = ww * 9 / 16; if (hh > r.h * 4 / 5) { hh = r.h * 4 / 5; ww = hh * 16 / 9; } ww &= ~15; hh = ww * 9 / 16; } }
  *w = ww; *h = hh; *flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (full_kept() && !s ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
  if (!getenv("SB_SHOW")) *flags |= SDL_WINDOW_HIDDEN;
}
static void full_toggle(void) { if (!window) return; int on = !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP); SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
  char p[1100]; mark_path(p, sizeof p); if (on) { FILE *f = fopen(p, "wb"); if (f) fclose(f); } else unlink(p); }
int win_gl_load(void) { int ok = 1;
#define X(T, n) { const char *nm = #n; if (!strncmp(nm, "sb_", 3)) nm += 3; n = (T)(void *)SDL_GL_GetProcAddress(nm); if (!n) { fprintf(stderr, "[start] this graphics driver has no %s\n", nm); ok = 0; } }
  SB_GL_LIST(X)
#undef X
  if (!ok) MessageBoxW(NULL, L"LisaIPTV needs a graphics driver with OpenGL 2.1 or newer.\n\nInstall the driver from your graphics card's maker (Intel, AMD or NVIDIA) and start LisaIPTV again.", L"LisaIPTV", MB_ICONERROR);
  return ok; }
/* the app draws a 16:9 picture. In a window of another shape it is drawn aside and put in the middle, black around it */
static GfxTarget pic; static int winW, winH, offX, offY, picW, picH;
void win_fit(SDL_Window *w, int *dw, int *dh) {
  SDL_GL_GetDrawableSize(w, &winW, &winH); if (winW < 16) winW = 16; if (winH < 9) winH = 9;
  picW = winW; picH = (winW * 9 + 8) / 16; if (picH > winH) { picH = winH; picW = (winH * 16 + 4) / 9; if (picW > winW) picW = winW; }
  offX = (winW - picW) / 2; offY = (winH - picH) / 2; *dw = picW; *dh = picH; if (pic.fbo) gfx_target_free(&pic); memset(&pic, 0, sizeof pic);
  if (winW - picW > 1 || winH - picH > 1) { if (!gfx_target_create(&pic, picW, picH)) memset(&pic, 0, sizeof pic); } else { picW = winW; picH = winH; *dw = winW; *dh = winH; offX = offY = 0; }
  gfx_set_screen_fbo(pic.fbo); }
int win_layout_point(float *x, float *y) { int w = 0, h = 0; SDL_GetWindowSize(window, &w, &h); if (w <= 0 || h <= 0 || picW <= 0 || picH <= 0) return 0;
  float px = *x * winW / w - offX, py = *y * winH / h - offY; *x = px * SB_W / picW; *y = py * SB_H / picH; return *x >= 0 && *y >= 0 && *x <= SB_W && *y <= SB_H; }
void win_present(SDL_Window *w) {
  if (pic.fbo) { glDisable(GL_SCISSOR_TEST); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); glViewport(0, 0, winW, winH); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, pic.fbo); glBlitFramebuffer(0, 0, picW, picH, offX, winH - offY - picH, offX + picW, winH - offY, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, pic.fbo); glViewport(0, 0, picW, picH); }
  SDL_GL_SwapWindow(w); }
void win_shutdown(void) { extern void video_win_shutdown(void); video_win_shutdown(); }

int plat_map_key(const SDL_KeyboardEvent *e) {
  int down = e->type == SDL_KEYDOWN && !e->repeat, typing = SDL_IsTextInputActive(); SDL_Keycode k = e->keysym.sym;
  if (k == SDLK_F11 || ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && (e->keysym.mod & KMOD_ALT))) { if (down) full_toggle(); return K_NONE; }
  switch (k) {
    case SDLK_LEFT: return K_LEFT; case SDLK_RIGHT: return K_RIGHT; case SDLK_UP: return K_UP; case SDLK_DOWN: return K_DOWN;
    case SDLK_RETURN: case SDLK_KP_ENTER: return K_OK;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_AC_BACK: return K_BACK;
    case SDLK_SPACE: return typing ? K_NONE : K_PLAYPAUSE;
    case SDLK_COMMA: return typing ? K_NONE : K_REW; case SDLK_PERIOD: return typing ? K_NONE : K_FF;
    case SDLK_F1: return K_RED; case SDLK_F2: return K_GREEN; case SDLK_F3: return K_YELLOW; case SDLK_F4: return e->keysym.mod & KMOD_ALT ? K_NONE : K_BLUE;
    case SDLK_i: return typing ? K_NONE : K_INFO;
    case SDLK_PAGEUP: return K_CH_UP; case SDLK_PAGEDOWN: return K_CH_DOWN;
    case SDLK_AUDIOPLAY: return K_PLAYPAUSE; case SDLK_AUDIOSTOP: return K_STOP; case SDLK_AUDIOREWIND: return K_REW; case SDLK_AUDIOFASTFORWARD: return K_FF;
    default: return K_NONE;
  }
}
const char *plat_device_name(void) { return "Windows PC"; }
int plat_text_input(void) { return getenv("SB_NO_TEXTINPUT") ? 0 : 1; }
void plat_thread_background(int nice) { SetThreadPriority(GetCurrentThread(), nice > 10 ? THREAD_PRIORITY_LOWEST : nice > 0 ? THREAD_PRIORITY_BELOW_NORMAL : THREAD_PRIORITY_NORMAL); }
int plat_mem_total_mb(void) { if (getenv("SB_MEMMB")) return atoi(getenv("SB_MEMMB")); MEMORYSTATUSEX m; m.dwLength = sizeof m; return GlobalMemoryStatusEx(&m) ? (int)(m.ullTotalPhys >> 20) : 0; }
/* minimised and brought back stands in for the TV sending the app away and back; another window in front is not a leave */
int plat_lifecycle(const SDL_Event *e) {
  if (e->type == SDL_WINDOWEVENT) { if (e->window.event == SDL_WINDOWEVENT_RESTORED) return 1; if (e->window.event == SDL_WINDOWEVENT_MINIMIZED) return -1; }
  return 0; }
const char *plat_ui_locale(void) { if (!locale[0]) { WCHAR l[LOCALE_NAME_MAX_LENGTH] = L""; LANGID id = GetUserDefaultUILanguage(); if (LCIDToLocaleName(MAKELCID(id, SORT_DEFAULT), l, LOCALE_NAME_MAX_LENGTH, 0)) WideCharToMultiByte(CP_UTF8, 0, l, -1, locale, sizeof locale, NULL, NULL); } return locale[0] ? locale : NULL; }
char *plat_luna_call(const char *uri, const char *payload, int timeoutMs) { (void)uri; (void)payload; (void)timeoutMs; return NULL; }
unsigned long plat_luna_subscribe(const char *uri, const char *payload, PlatLunaCb cb, void *ud) { (void)uri; (void)payload; (void)cb; (void)ud; return 0; }
unsigned long plat_luna_subscribe_app(const char *uri, const char *payload, PlatLunaCb cb, void *ud) { (void)uri; (void)payload; (void)cb; (void)ud; return 0; }
int plat_luna_send_app(const char *uri, const char *payload) { (void)uri; (void)payload; return 0; }
void plat_luna_cancel(unsigned long handle) { (void)handle; }
void plat_luna_pump(void) {}
int plat_luna_send(const char *uri, const char *payload) { (void)uri; (void)payload; return 0; }
int plat_panel_lines(void) { SDL_DisplayMode m; return SDL_GetDesktopDisplayMode(window ? SDL_GetWindowDisplayIndex(window) : 0, &m) ? 0 : m.h; }
void plat_pointer_visible(int on) { SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE); }
int plat_pointer_can_hide(void) { return 1; }
int plat_has_color_keys(void) { return 0; }   /* (a keyboard: F1 to F4 do it, nothing to mark on screen) */
