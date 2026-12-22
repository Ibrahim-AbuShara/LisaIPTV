/* Sharper artwork (see art.h). Worker threads only, but for art_url. */
#include "core/art.h"
#include "core/json.h"
#include "core/net.h"
#include "core/store.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

int art_hd;
int art_on(void) { return strcmp(store_get("hdArt", "true"), "false") != 0; }

/* ---- a provider's title: "EN - Some Film (2024) [4K]", "Güller ve Günahlar - ورود وذنوب (مترجم)" ---- */
static int latin(const char *s, size_t n) { /* letters of the Latin alphabet only (accents too), and at least two of them */
  int k = 0; for (size_t i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (isalpha(c)) k++; else if (c >= 0xc3 && c <= 0xc9 && i + 1 < n) { k++; i++; } else if (c >= 0x80 && !(c == 0xe2 && i + 2 < n && (unsigned char)s[i + 1] == 0x80)) return 0; else if (c == 0xe2) i += 2; }
  return k >= 2; }
static int is_tag(const char *w, size_t n) { static const char *const T[] = { "4k", "uhd", "fhd", "hd", "sd", "hdr", "hevc", "x264", "x265", "h264", "h265", "1080p", "720p", "2160p", "480p", "web", "webrip", "web-dl", "bluray", "brrip", "hdrip", "cam", "hdcam", "dubbed", "subbed", "multi", NULL };
  for (int i = 0; T[i]; i++) if (strlen(T[i]) == n && !strncasecmp(w, T[i], n)) return 1; return 0; }
void art_query(const char *name, char *out, size_t cap) {
  char t[256]; size_t n = 0; int deep = 0; out[0] = 0;
  for (const char *p = name; *p && n + 1 < sizeof t; p++) { if (strchr("([{", *p)) { deep++; continue; } if (strchr(")]}", *p)) { if (deep) deep--; continue; } if (!deep) t[n++] = *p; } /* (years, languages, qualities in brackets) */
  t[n] = 0; size_t o = 0; int first = 1;
  for (char *p = t; *p; ) { char *e = p; while (*e && *e != '|' && !(e[0] == ' ' && e[1] == '-' && e[2] == ' ')) e++;
    char *nx = *e == '|' ? e + 1 : *e ? e + 3 : e; char *a = p, *b = e; while (a < b && isspace((unsigned char)*a)) a++; while (b > a && isspace((unsigned char)b[-1])) b--;
    size_t l = (size_t)(b - a); int up = 1; for (char *c = a; c < b; c++) if (!isupper((unsigned char)*c)) up = 0;
    if (l && !(first && up && l <= 3 && *nx)) { if (latin(a, l) || (o && l && strspn(a, "0123456789") >= l)) { if (o + l + 4 < cap) o += (size_t)snprintf(out + o, cap - o, "%s%.*s", o ? " - " : "", (int)l, a); } else if (o) break; } /* ("EN - " in front; the first run of Latin parts, never the Arabic ones round it) */
    first = 0; p = nx; }
  for (;;) { while (o && (isspace((unsigned char)out[o - 1]) || out[o - 1] == '-')) out[--o] = 0; size_t s = o; while (s && !isspace((unsigned char)out[s - 1])) s--; /* words of quality, a season, at the end */
    if (s && (is_tag(out + s, o - s) || (toupper((unsigned char)out[s]) == 'S' && o - s <= 3 && o - s >= 2 && isdigit((unsigned char)out[s + 1])))) { out[s] = 0; o = s; } else break; }
  if (o >= 4 && !strncmp(out, "tt", 2) && isdigit((unsigned char)out[2])) out[0] = 0;
}
void art_norm(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s; if (isalnum(c)) out[o++] = (char)tolower(c); else if (c == '&') { memcpy(out + o, "and", 3); o += 3; } } out[o] = 0; }

static void esc(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s; if (isalnum(c)) out[o++] = (char)c; else o += (size_t)snprintf(out + o, cap - o, "%%%02X", c); } out[o] = 0; }
/* a file named as TMDB names it (27 letters and digits, "_big" or the like after): its name there, or "" */
static void tmdb_file(const char *u, char *out, size_t cap) { out[0] = 0; const char *f = strrchr(u, '/'); if (!f) return; f++; size_t n = 0, up = 0, lo = 0; while (isalnum((unsigned char)f[n])) { if (isupper((unsigned char)f[n])) up++; else if (islower((unsigned char)f[n])) lo++; n++; }
  if ((n != 27 && n != 26) || !up || !lo) return; if (f[n] != '.' && strncmp(f + n, "_big.", 5) && strncmp(f + n, "_small.", 7)) return; if (n + 5 < cap) snprintf(out, cap, "%.*s.jpg", (int)n, f); }

void art_url(char what, int series, const char *name, int year, const char *fb, char *out, size_t cap) {
  if (!fb) fb = ""; char q[96] = "", e[300], f[40] = ""; if (art_on()) { art_query(name ? name : "", q, sizeof q); if (what != 'l') tmdb_file(fb, f, sizeof f); }
  if (!q[0] && !f[0]) { snprintf(out, cap, "%s", fb); return; }
  esc(q, e, sizeof e); int n = snprintf(out, cap, ART_SCHEME "%c/%c/%d/%s/%s|%s", what, series ? 's' : 'm', year, e, f, fb); if (n < 0 || (size_t)n >= cap) snprintf(out, cap, "%s", fb);
}

/* ---- finding a title: its IMDb id by name and year ------------------------------------------- */
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int asking, fails; static double pausedTo;   /* three at a time; three unanswered in a row: left alone for a minute */
static char now_[3][400];                             /* what is being looked up (its poster, backdrop and logo are wanted at once) */
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int kept(const char *key, char *id, size_t cap) { size_t n = 0; unsigned char *d = cache_read(key, 30 * 86400, &n); if (!d) return 0; snprintf(id, cap, "%.*s", (int)n, (char *)d); free(d); return 1; }
/* 1: known (id "" when there is no such title), 0: nobody answered */
static int find_id(int series, int year, const char *qe, char *id, size_t cap) {
  char key[400]; snprintf(key, sizeof key, "art1:%c:%d:%s", series ? 's' : 'm', year, qe); id[0] = 0;
  if (kept(key, id, cap)) { if (id[0] == '-') id[0] = 0; return 1; }
  int slot = -1; pthread_mutex_lock(&mu);
  for (;;) { if (mono() < pausedTo) { pthread_mutex_unlock(&mu); return 0; } int same = 0; slot = -1; for (int i = 0; i < 3; i++) { if (!now_[i][0]) slot = i; else if (!strcmp(now_[i], key)) same = 1; } if (!same && slot >= 0) break; pthread_cond_wait(&cv, &mu); }
  snprintf(now_[slot], sizeof now_[slot], "%s", key); asking++; pthread_mutex_unlock(&mu);
  int ok = kept(key, id, cap), hit = ok;
  if (!ok) { char url[700]; snprintf(url, sizeof url, "https://v3-cinemeta.strem.io/catalog/%s/top/search=%s.json", series ? "series" : "movie", qe);
    size_t n = 0; int st = 0; unsigned char *b = net_fetch_sync(url, &n, &st, 6000); cJSON *j = b ? cJSON_Parse((char *)b) : NULL; free(b);
    if (j) { ok = 1; char q[96], w[300], h[300]; size_t o = 0; for (const char *p = qe; *p && o + 1 < sizeof q; p++) { if (*p == '%' && p[1] && p[2]) { char x[3] = { p[1], p[2], 0 }; q[o++] = (char)strtol(x, NULL, 16); p += 2; } else q[o++] = *p; } q[o] = 0; art_norm(q, w, sizeof w);
      const cJSON *m; int same = 0; char one[16] = "";
      if (w[0]) cJSON_ArrayForEach(m, js_arr(j, "metas")) { const char *i = js_str(m, "imdb_id", js_str(m, "id", "")); art_norm(js_str(m, "name", ""), h, sizeof h); if (strncmp(i, "tt", 2) || strcmp(h, w)) continue; /* the very same name, never one like it */
        int y = atoi(js_str(m, "releaseInfo", "0")); if (year && (!y || abs(y - year) > 1)) continue; if (!same++ || (year && y == year)) snprintf(one, sizeof one, "%s", i); }
      if (same && (year || same == 1)) snprintf(id, cap, "%s", one); } /* (no year to tell two of a name apart: none) */
    cJSON_Delete(j); if (ok) cache_write(key, (const unsigned char *)(id[0] ? id : "-"), id[0] ? strlen(id) : 1); }
  else if (id[0] == '-') id[0] = 0;
  pthread_mutex_lock(&mu); now_[slot][0] = 0; asking--; if (!hit) { if (ok) fails = 0; else if (++fails >= 3) { pausedTo = mono() + 60; fails = 0; fprintf(stderr, "[art] no answer from the artwork search: the provider's pictures for a minute\n"); } } pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu);
  return ok;
}

static unsigned char *get(const char *u, size_t *len, int *st) { unsigned char *d = net_fetch_sync(u, len, st, 12000); if (d && *len < 1000) { free(d); d = NULL; } return d; }
unsigned char *art_fetch(const char *url, size_t *len, int *status, int *keep) {
  char what = 0, kind = 0, q[300] = "", f[40] = "", u[600]; int year = 0; *len = 0; *status = 404; *keep = 1;
  const char *fb = strchr(url, '|'); if (!fb || strncmp(url, ART_SCHEME, 8)) return NULL; what = url[8]; kind = url[10]; year = atoi(url + 12);
  const char *p = strchr(url + 12, '/'); if (p && p < fb) { p++; size_t n = strcspn(p, "/|"); if (n < sizeof q) snprintf(q, sizeof q, "%.*s", (int)n, p); p += n; if (*p == '/') snprintf(f, sizeof f, "%.*s", (int)strcspn(p + 1, "|"), p + 1); } fb++;
  unsigned char *d = NULL; int st = 0; char id[24] = "";
  if (f[0]) { snprintf(u, sizeof u, "https://image.tmdb.org/t/p/%s/%s", what == 'p' ? (art_hd ? "w780" : "w500") : what == 's' ? "w780" : art_hd ? "original" : "w1280", f); d = get(u, len, &st); if (!d && !st) *keep = 0; }
  if (!d && q[0]) { if (!find_id(kind == 's', year, q, id, sizeof id)) *keep = 0;
    else if (id[0]) { snprintf(u, sizeof u, "https://images.metahub.space/%s/%s/img", what == 'p' ? (art_hd ? "poster/big" : "poster/medium") : what == 'b' ? "background/medium" : what == 's' ? "background/small" : "logo/medium", id); d = get(u, len, &st); if (!d && !st) *keep = 0; } }
  if (d) { *status = 200; *keep = 1; return d; }
  if (*fb) d = net_fetch_sync(fb, len, status, 20000); else *status = *keep ? 404 : 0;
  return d;
}
