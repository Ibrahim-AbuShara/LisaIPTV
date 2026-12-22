/* Popular titles as icons in the TV's own apps row (see tvicons.h). The TV keeps them after the app closes; they are
   renewed when the app is opened and the first popular titles have changed. */
#include "core/tvicons.h"
#ifndef SB_WEBOS
void tvicons_tick(void) {}
#else
#include "core/app.h"
#include "core/art.h"
#include "core/iptv.h"
#include "core/json.h"
#include "core/net.h"
#include "core/store.h"
#include "core/stremio.h"
#include "platform/plat.h"
#include "stb_image.h"
#include "stb_image_write.h"
#include <SDL2/SDL.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "src/webp/decode.h"

#define APP_ID "tv.lisaiptv.app"
#define ICONS 1
#define SIDE 256
#define AM "luna://com.webos.applicationManager/"
static CatalogDef def;

static cJSON *call(const char *method, cJSON *p) { char u[96]; snprintf(u, sizeof u, AM "%s", method); char *t = cJSON_PrintUnformatted(p); cJSON_Delete(p); char *r = t ? plat_luna_call(u, t, 5000) : NULL; free(t); cJSON *j = r ? cJSON_Parse(r) : NULL;
  if (!j || !cJSON_IsTrue(cJSON_GetObjectItem(j, "returnValue"))) { fprintf(stderr, "[tvicons] %s: %.200s\n", method, r ? r : "no answer"); cJSON_Delete(j); j = NULL; } free(r); return j; }
/* the poster's upper square, small, as a file the TV's launcher can read */
static int poster_file(const char *src, const char *path) {
  size_t n = 0; int st = 0, keep = 1, w = 0, h = 0, ch; unsigned char *d = !strncmp(src, ART_SCHEME, 8) ? art_fetch(src, 0, &n, &st, &keep) : net_fetch_sync(src, &n, &st, 20000), *px; if (!d) return 0;
  int webp = n > 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4); px = webp ? WebPDecodeRGB(d, n, &w, &h) : stbi_load_from_memory(d, (int)n, &w, &h, &ch, 3); free(d); if (!px || w < 16 || h < 16) { free(px); return 0; }
  int s = w < h ? w : h, x0 = (w - s) / 2, y0 = (h - s) / 5; unsigned char *o = malloc(SIDE * SIDE * 3); int ok = 0;
  if (o) { for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) { int ax = x0 + x * s / SIDE, bx = x0 + (x + 1) * s / SIDE, ay = y0 + y * s / SIDE, by = y0 + (y + 1) * s / SIDE; if (bx <= ax) bx = ax + 1; if (by <= ay) by = ay + 1; unsigned long t[3] = { 0, 0, 0 }, k = 0;
      for (int yy = ay; yy < by && yy < h; yy++) for (int xx = ax; xx < bx && xx < w; xx++, k++) for (int c = 0; c < 3; c++) t[c] += px[(yy * w + xx) * 3 + c]; for (int c = 0; c < 3; c++) o[(y * SIDE + x) * 3 + c] = (unsigned char)(k ? t[c] / k : 0); }
    ok = stbi_write_png(path, SIDE, SIDE, 3, o, SIDE * 3); chmod(path, 0644); }
  free(o); free(px); return ok; }
static void *work(void *arg) { (void)arg; plat_thread_background(10);
  size_t n = 0; int st = 0; char *b = iptv_answer(def.url, NULL, &n, &st); cJSON *j = b ? cJSON_Parse(b) : NULL; free(b); /* (answered in the app: net_fetch_sync knows only the network) */ const cJSON *m, *e; cJSON *want[ICONS]; int k = 0;
  cJSON_ArrayForEach(m, js_arr(j, "metas")) if (k < ICONS && js_str(m, "poster", "")[0]) want[k++] = (cJSON *)m;
  if (!k) { fprintf(stderr, "[tvicons] no popular titles (%d)\n", st); cJSON_Delete(j); return NULL; }
  char kept[1200]; snprintf(kept, sizeof kept, "%s/tvicons.json", store_data_dir()); cJSON *old = NULL; { FILE *f = fopen(kept, "rb"); if (f) { char t[2048]; size_t c = fread(t, 1, sizeof t - 1, f); t[c] = 0; fclose(f); old = cJSON_Parse(t); } }
  int same = cJSON_GetArraySize(old) == k; for (int i = 0; i < k && same; i++) same = !strcmp(js_str(cJSON_GetArrayItem(old, i), "title", ""), js_str(want[i], "id", "-"));
  { cJSON *l = call("listLaunchPoints", cJSON_CreateObject()); int mine = 0; if (l) { cJSON_ArrayForEach(e, js_arr(l, "launchPoints")) if (!strcmp(js_str(e, "id", ""), APP_ID)) { mine++; fprintf(stderr, "[tvicons] on the TV: %s %s\n", js_str(e, "launchPointId", "?"), js_str(e, "title", "")); } same = same && mine > k; } cJSON_Delete(l); }
  if (same) { cJSON_Delete(old); cJSON_Delete(j); return NULL; }
  cJSON *now = cJSON_CreateArray();
  for (int i = 0; i < k; i++) { const char *id = js_str(want[i], "id", ""), *type = js_str(want[i], "type", "movie"); char pic[1200], link[200]; snprintf(pic, sizeof pic, "%s/tvicon-%s.png", store_data_dir(), id); if (!poster_file(js_str(want[i], "poster", ""), pic)) { fprintf(stderr, "[tvicons] no picture for %s\n", id); continue; }
    cJSON *p = cJSON_CreateObject(), *q; cJSON_AddStringToObject(p, "id", APP_ID); cJSON_AddStringToObject(p, "title", js_str(want[i], "name", "LisaIPTV")); cJSON_AddStringToObject(p, "icon", pic); cJSON_AddStringToObject(p, "largeIcon", pic); cJSON_AddStringToObject(p, "iconColor", "#0d0b0a"); cJSON_AddStringToObject(p, "bgColor", "#0d0b0a");
    snprintf(link, sizeof link, "stremio:///detail/%s/%s", type, id); q = cJSON_AddObjectToObject(p, "params"); cJSON_AddStringToObject(q, "contentTarget", link);
    cJSON *r = call("addLaunchPoint", p); if (!r) continue; cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "lp", js_str(r, "launchPointId", "")); cJSON_AddStringToObject(o, "title", id); cJSON_AddItemToArray(now, o); fprintf(stderr, "[tvicons] added %s for %s %s\n", js_str(r, "launchPointId", "?"), id, js_str(want[i], "name", "")); cJSON_Delete(r); }
  if (cJSON_GetArraySize(now)) { /* the ones before go once the new are there */
    cJSON_ArrayForEach(e, old) { cJSON *p = cJSON_CreateObject(); cJSON_AddStringToObject(p, "launchPointId", js_str(e, "lp", "")); cJSON_Delete(call("removeLaunchPoint", p)); int again = 0; const cJSON *x; cJSON_ArrayForEach(x, now) again |= !strcmp(js_str(x, "title", ""), js_str(e, "title", "-")); if (!again) { char pic[1200]; snprintf(pic, sizeof pic, "%s/tvicon-%s.png", store_data_dir(), js_str(e, "title", "-")); unlink(pic); } }
    char *t = cJSON_PrintUnformatted(now); FILE *f = t ? fopen(kept, "wb") : NULL; if (f) { fputs(t, f); fclose(f); } free(t); }
  cJSON_Delete(now); cJSON_Delete(old); cJSON_Delete(j); return NULL; }
/* a relaunch while the app runs: the TV says its parameters to who registered for them */
void app_launch_params(const char *json);
static void on_life(const char *p, void *ud) { (void)ud; if (!p) return; cJSON *j = cJSON_Parse(p); const char *ev = js_str(j, "event", js_str(j, "message", "?")); if (strcmp(ev, "relaunch")) fprintf(stderr, "[tvicons] the TV says: %s\n", ev); if (!strcmp(ev, "relaunch")) { app_launch_params(p); SDL_Window *w = SDL_GL_GetCurrentWindow(); if (w) { SDL_ShowWindow(w); SDL_RaiseWindow(w); } } else if (!strcmp(ev, "close")) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_QUIT; SDL_PushEvent(&e); } /* (registered here, the TV no longer tells its SDL, which brought the window back) */ cJSON_Delete(j); }
void tvicons_tick(void) { static int asked; if (!asked && app_splash_done) { asked = 1; plat_luna_subscribe("luna://com.webos.applicationManager/registerApp", "{\"subscribe\":true}", on_life, NULL); }
  static int done; static Uint32 at; if (done) return; if (!sb_signed_in()) { at = 0; return; } if (!at) at = SDL_GetTicks(); if (SDL_GetTicks() - at < 20000) return; at = SDL_GetTicks(); /* (Home's own loading first; looked at again while there is no popular row: no TMDB key yet) */
  static CatalogDef d[64]; int n = sb_home_defs(d, 64); for (int i = 0; i < n; i++) if (d[i].lead) { done = 1; def = d[i]; pthread_t t; if (!pthread_create(&t, NULL, work, NULL)) pthread_detach(t); return; } }
#endif
