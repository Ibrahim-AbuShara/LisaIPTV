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
/* the Arabic words of a provider's title: "مسلسل المداح ج4 (مترجم)" gives "المداح". What a list adds is left out (the kind,
   dubbed or subtitled, the year); a series' season too, and *later is set then: its year is not the year the series began.
   A part after " - " is joined with ':' (a season's own title, tried without it as well) */
static int ar_len(const char *w) { int k = 0; for (; *w; w++) { unsigned char c = (unsigned char)*w; if (c >= 0xd8 && c <= 0xdb && w[1]) { k++; w++; } } return k; }
static int digits_of(const char *w, size_t n) { int v = 0; size_t i = 0; if (!n) return -1; while (i < n) { unsigned char c = (unsigned char)w[i], d = i + 1 < n ? (unsigned char)w[i + 1] : 0; if (isdigit(c)) { v = v * 10 + c - '0'; i++; } else if (c == 0xd9 && d >= 0xa0 && d <= 0xa9) { v = v * 10 + d - 0xa0; i += 2; } else return -1; if (v > 99999) return -1; } return v; }
static int among(const char *w, const char *const *l) { for (; *l; l++) if (!strcmp(w, *l)) return 1; return 0; }
void art_query_ar(const char *name, int series, char *out, size_t cap, int *later) {
  static const char *const KIND[] = { "مسلسل", "فيلم", "برنامج", "المسلسل", "الفيلم", NULL }, *const TAG[] = { "مترجم", "مترجمة", "مترجمه", "مدبلج", "مدبلجة", "مدبلجه", "حصري", "حصريا", NULL }, *const SEASON[] = { "الموسم", "موسم", "الجزء", "جزء", NULL };
  char t[256]; size_t n = 0, o = 0; int deep = 0, lt = 0, num = -1; size_t numAt = 0; out[0] = 0;
  for (const char *p = name; *p && n + 1 < sizeof t; p++) { if (strchr("([{", *p)) { deep++; continue; } if (strchr(")]}", *p)) { if (deep) deep--; continue; } if (!deep) t[n++] = *p; } t[n] = 0;
  if (series) for (int i = 0; SEASON[i]; i++) if (strstr(name, SEASON[i])) lt = 1;
  char kind[24] = ""; int skip = 0;
  for (char *p = t; *p; ) { while (isspace((unsigned char)*p)) p++; if (!*p) break; if (*p == '|') { if (o) break; p++; continue; }
    char w[128]; size_t l = 0; while (*p && !isspace((unsigned char)*p) && *p != '|') { if (l + 1 < sizeof w) w[l++] = *p; p++; } w[l] = 0;
    if (!strcmp(w, "-") || !strcmp(w, ":")) { if (o && out[o - 1] != ':' && o + 1 < cap) { out[o++] = ':'; out[o] = 0; } continue; }
    int d = digits_of(w, l); if (skip) { skip = 0; if (d >= 0 || ar_len(w)) continue; }
    if (d >= 0) { if (!o || (d >= 1900 && d <= 2100)) continue; }
    else if (!ar_len(w) || among(w, TAG)) continue;
    else if (!o && !kind[0] && among(w, KIND)) { snprintf(kind, sizeof kind, "%s", w); continue; }
    else if (series && o && among(w, SEASON)) { skip = 1; continue; }
    else if (o && !strncmp(w, "ج", 2) && (d = digits_of(w + 2, l - 2)) >= 0) { if (series) { lt = 1; continue; } snprintf(w, sizeof w, "%d", d); l = strlen(w); } /* ("ج3": part 3) */
    if (o + l + 2 >= cap) break; size_t at = o; if (o) out[o++] = ' '; memcpy(out + o, w, l); o += l; out[o] = 0; num = d; numAt = at; }
  if (series && num >= 2 && num <= 30 && numAt) { out[numAt] = 0; o = numAt; lt = 1; } /* (a series' number at the end is its season) */
  while (o && (out[o - 1] == ':' || out[o - 1] == ' ' || out[o - 1] == '-')) out[--o] = 0;
  if (!o && kind[0]) snprintf(out, cap, "%s", kind); /* (a title that is that word) */
  if (ar_len(out) < 2) out[0] = 0;
  if (later) *later = lt; }
/* letters and digits only, small; Arabic ones too, written one way: the hamza and the marks left out, ى as ي, ة as ه */
void art_norm(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s; if (isalnum(c)) out[o++] = (char)tolower(c); else if (c == '&') { memcpy(out + o, "and", 3); o += 3; }
    else if (c >= 0xd8 && c <= 0xdb && ((unsigned char)s[1] & 0xc0) == 0x80) { unsigned u = (c & 0x1fu) << 6 | ((unsigned char)*++s & 0x3fu);
      if (u == 0x622 || u == 0x623 || u == 0x625 || u == 0x671) u = 0x627; else if (u == 0x649 || u == 0x6cc || u == 0x626) u = 0x64a; else if (u == 0x629) u = 0x647; else if (u == 0x624) u = 0x648; else if (u == 0x6a9) u = 0x643;
      if ((u >= 0x660 && u <= 0x669) || (u >= 0x6f0 && u <= 0x6f9)) out[o++] = (char)('0' + (u & 15)); else if ((u >= 0x627 && u <= 0x63a) || (u >= 0x641 && u <= 0x64a) || (u >= 0x672 && u <= 0x6d3)) { out[o++] = (char)(0xc0 | u >> 6); out[o++] = (char)(0x80 | (u & 0x3f)); } } } out[o] = 0; }

static void esc(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s; if (isalnum(c)) out[o++] = (char)c; else o += (size_t)snprintf(out + o, cap - o, "%%%02X", c); } out[o] = 0; }
/* a file named as TMDB names it (27 letters and digits, "_big" or the like after): its name there, or "" */
static void tmdb_file(const char *u, char *out, size_t cap) { out[0] = 0; const char *f = strrchr(u, '/'); if (!f) return; f++; size_t n = 0, up = 0, lo = 0; while (isalnum((unsigned char)f[n])) { if (isupper((unsigned char)f[n])) up++; else if (islower((unsigned char)f[n])) lo++; n++; }
  if ((n != 27 && n != 26) || !up || !lo) return; if (f[n] != '.' && strncmp(f + n, "_big.", 5) && strncmp(f + n, "_small.", 7)) return; if (n + 5 < cap) snprintf(out, cap, "%.*s.jpg", (int)n, f); }

int (*art_tmdb)(const char *path, char *url, size_t ucap, char *hdr, size_t hcap);
int art_tmdb_on(void) { char u[900], h[480]; return art_tmdb && art_tmdb("/configuration", u, sizeof u, h, sizeof h); }
static void esc8(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s; if (isalnum(c) || c >= 0x80) out[o++] = (char)c; else o += (size_t)snprintf(out + o, cap - o, "%%%02X", c); } out[o] = 0; } /* (Arabic as it is: three times shorter) */
static void unesc(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 1 < cap; s++) { if (*s == '%' && s[1] && s[2]) { char x[3] = { s[1], s[2], 0 }; out[o++] = (char)strtol(x, NULL, 16); s += 2; } else out[o++] = *s; } out[o] = 0; }
int art_known(const char *name, int series) { char q[96]; if (!art_on()) return 0; art_query(name, q, sizeof q); if (q[0]) return 1; art_query_ar(name, series, q, sizeof q, NULL); return q[0] && art_tmdb_on(); }
/* the name's part of the address: what Cinemeta is asked, then, with a TMDB key, "~<Arabic name>~<s: a later season><TMDB id>".
   (a key added later makes other addresses: the pictures kept from before it do not stand in the way) */
void art_url_id(char what, int series, const char *name, int year, int id, const char *fb, char *out, size_t cap) {
  if (!fb) fb = ""; char q[96] = "", e[700] = "", f[40] = ""; if (art_on()) { art_query(name ? name : "", q, sizeof q); if (what != 'l') tmdb_file(fb, f, sizeof f); esc(q, e, 300);
    if (what != 'l' && art_tmdb_on()) { char a[96], x[300]; int later = 0; art_query_ar(name ? name : "", series, a, sizeof a, &later); esc8(a, x, sizeof x); if (q[0] || a[0] || id > 0) { size_t o = strlen(e); o += (size_t)snprintf(e + o, sizeof e - o, "~%s~%s", x, later ? "s" : ""); if (id > 0) snprintf(e + o, sizeof e - o, "%d", id); } } }
  if (!e[0] && !f[0]) { snprintf(out, cap, "%s", fb); return; }
  int n = snprintf(out, cap, ART_SCHEME "%c/%c/%d/%s/%s|%s", what, series ? 's' : 'm', year, e, f, fb); if (n < 0 || (size_t)n >= cap) snprintf(out, cap, "%s", fb);
}
void art_url(char what, int series, const char *name, int year, const char *fb, char *out, size_t cap) { art_url_id(what, series, name, year, 0, fb, out, cap); }

/* ---- finding a title: its IMDb id by name and year ------------------------------------------- */
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int fails[2]; static double pausedTo[2];   /* (per source: Cinemeta, TMDB) six at a time; three unanswered in a row: left alone for a minute */
static char now_[6][700];                             /* what is being looked up (its poster, backdrop and logo are wanted at once) */
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
/* a kept answer: 1 and what was found ("" when nothing was; that is asked again after 3 days, a new title may be there by then) */
static int kept(const char *key, char *v, size_t cap) { for (int i = 0; i < 2; i++) { size_t n = 0; unsigned char *d = cache_read(key, (i ? 3 : 30) * 86400L, &n); if (!d) return 0; int none = n == 1 && *d == '-'; if (!none || i) { snprintf(v, cap, "%.*s", none ? 0 : (int)n, (char *)d); free(d); return 1; } free(d); } return 0; }
typedef struct { int series, year, later, id; const char *lat, *ar; } Ask;   /* lat, ar: percent-encoded */
/* a title's IMDb id among what Cinemeta's search answered: the very same name, never one like it, and its year (one off at most).
   No year to tell two of a name apart: none */
static void search_url(int series, const char *esced, char *url, size_t cap) { snprintf(url, cap, "https://v3-cinemeta.strem.io/catalog/%s/top/search=%s.json", series ? "series" : "movie", esced); }
void art_imdb_in(const cJSON *j, const char *q, int year, char *out, size_t cap) { char w[300], h[300], one[16] = ""; int same = 0; const cJSON *m; out[0] = 0; art_norm(q, w, sizeof w); if (!w[0]) return;
  cJSON_ArrayForEach(m, js_arr(j, "metas")) { const char *i = js_str(m, "imdb_id", js_str(m, "id", "")); art_norm(js_str(m, "name", ""), h, sizeof h); if (strncmp(i, "tt", 2) || strcmp(h, w) || !strcmp(i, one)) continue;
    int y = atoi(js_str(m, "releaseInfo", "0")); if (year && (!y || abs(y - year) > 1)) continue; if (!same++ || (year && y == year)) snprintf(one, sizeof one, "%s", i); }
  if (same && (year || same == 1)) snprintf(out, cap, "%s", one); }
/* a year standing alone in a title: in brackets anywhere, or (bare) its last word; 0 none */
static int year_in(const char *s, int bracketed) { for (const char *p = s; *p; p++) { if (!isdigit((unsigned char)*p) || (p > s && isdigit((unsigned char)p[-1]))) continue; int n = (int)strspn(p, "0123456789"), y = atoi(p); const char *a = p, *b = p + n;
    if (n == 4 && y >= 1920 && y <= 2035) { while (a > s && a[-1] == ' ') a--; while (*b == ' ') b++; if (bracketed ? a > s && strchr("([{", a[-1]) && *b && strchr(")]}", *b) : !*b && a > s && a < p) return y; } p += n - 1; } return 0; }
int art_imdb_ask(const char *name, int series, int *year, char *q, size_t qcap, char *url, size_t ucap) { art_query(name, q, qcap);
  if (!q[0]) { size_t n = strspn(name, "0123456789"), sp = strspn(name + n, " "); if (n && (!name[n + sp] || strchr("([{", name[n + sp]))) snprintf(q, qcap, "%.*s", (int)n, name); } /* (a film named by a number: "1917 (2019)") */
  if (!q[0]) return 0;
  int own = year_in(name, 1), last = own ? 0 : year_in(q, 0); if (own) *year = own; /* (the title's own year is surer than the page's date) */
  if (last && (!*year || abs(*year - last) <= 1)) { *year = last; size_t n = strlen(q) - 4; while (n && !isalnum((unsigned char)q[n - 1]) && !((unsigned char)q[n - 1] & 0x80)) n--; if (n) q[n] = 0; } /* ("Wonder Woman 1984" of 2020 keeps its number) */
  char e[300]; esc(q, e, sizeof e); search_url(series, e, url, ucap); return 1; }
/* 1: answered (v "" when there is no such title), 0: nobody answered */
static int ask_cinemeta(const Ask *a, char *v, size_t cap) {
  char url[700], q[96]; search_url(a->series, a->lat, url, sizeof url);
  size_t n = 0; int st = 0; unsigned char *b = net_fetch_sync(url, &n, &st, 6000); cJSON *j = b ? cJSON_Parse((char *)b) : NULL; free(b); if (!j) return 0;
  unesc(a->lat, q, sizeof q); art_imdb_in(j, q, a->year, v, cap); cJSON_Delete(j); return 1; }
/* TMDB, with the user's key: v is "<backdrop file>|<poster file>" */
static cJSON *tmdb_ask(const char *path, int *st) { char u[1600], h[480]; *st = 0; if (!art_tmdb || !art_tmdb(path, u, sizeof u, h, sizeof h)) return NULL;
  size_t n = 0; unsigned char *b = net_fetch_sync_hdr(u, h[0] ? h : NULL, &n, st, 5000); cJSON *j = b && *st == 200 ? cJSON_Parse((char *)b) : NULL; free(b); return j; }
static void files_of(const cJSON *m, char *v, size_t cap) { const char *b = js_str(m, "backdrop_path", ""), *p = js_str(m, "poster_path", ""); if (*b || *p) snprintf(v, cap, "%s|%s", *b == '/' ? b + 1 : b, *p == '/' ? p + 1 : p); }
/* the one title of exactly this name. With a year: that year or the one next to it. Without (or for a later season, which
   only says "not after"): the only one of the name, or the only Arabic one when the name is Arabic */
static int tmdb_name(const Ask *a, const char *name, int ar, int later, char *v, size_t cap) {
  char q[400], path[700], w[300], h[300]; art_norm(name, w, sizeof w); if (strlen(w) < 2) return 1; esc(name, q, sizeof q);
  snprintf(path, sizeof path, "/search/%s?query=%s&include_adult=false&language=%s", a->series ? "tv" : "movie", q, ar ? "ar" : "en-US");
  int st = 0; cJSON *j = tmdb_ask(path, &st); if (!j) return 0; const cJSON *m, *any = NULL, *arab = NULL, *best = NULL; int na = 0, nr = 0, exact = 0;
  cJSON_ArrayForEach(m, js_arr(j, "results")) { static const char *const K[2][2] = { { "title", "original_title" }, { "name", "original_name" } }; int same = 0;
    for (int i = 0; i < 2; i++) { art_norm(js_str(m, K[a->series][i], ""), h, sizeof h); if (!strcmp(h, w)) same = 1; } if (!same) continue;
    int y = atoi(js_str(m, a->series ? "first_air_date" : "release_date", "0"));
    if (a->year && !later) { if (!y || abs(y - a->year) > 1) continue; if (!best || (y == a->year && !exact)) { best = m; exact = y == a->year; } continue; }
    if (a->year && y > a->year + 1) continue; na++; any = m; if (!strcmp(js_str(m, "original_language", ""), "ar")) { nr++; arab = m; } }
  if (!best) best = na == 1 ? any : ar && nr == 1 ? arab : NULL;
  if (best) files_of(best, v, cap); cJSON_Delete(j); return 1; }
static int ask_tmdb(const Ask *a, char *v, size_t cap) {
  if (a->id > 0) { char p[80]; int st = 0; snprintf(p, sizeof p, "/%s/%d?language=ar", a->series ? "tv" : "movie", a->id); cJSON *j = tmdb_ask(p, &st); if (j) { files_of(j, v, cap); cJSON_Delete(j); if (v[0]) return 1; } else if (st != 404) return 0; }
  char q[200]; if (a->ar[0]) { unesc(a->ar, q, sizeof q); if (!tmdb_name(a, q, 1, a->later, v, cap)) return 0; if (v[0]) return 1;
    char *c = a->series ? strchr(q, ':') : NULL; if (c && c > q) { *c = 0; if (!tmdb_name(a, q, 1, 1, v, cap)) return 0; if (v[0]) return 1; } } /* ("المداح : أسطورة النهاية": the series, then its season) */
  if (a->lat[0]) { unesc(a->lat, q, sizeof q); if (!tmdb_name(a, q, 0, 0, v, cap)) return 0; }
  return 1; }
static int find(int src, const Ask *a, const char *key, char *v, size_t cap) {
  v[0] = 0; if (kept(key, v, cap)) return 1;
  int slot = -1; pthread_mutex_lock(&mu);
  for (;;) { if (mono() < pausedTo[src]) { pthread_mutex_unlock(&mu); return 0; } int same = 0; slot = -1; for (int i = 0; i < 6; i++) { if (!now_[i][0]) slot = i; else if (!strcmp(now_[i], key)) same = 1; } if (!same && slot >= 0) break; pthread_cond_wait(&cv, &mu); }
  snprintf(now_[slot], sizeof now_[slot], "%s", key); pthread_mutex_unlock(&mu);
  int ok = kept(key, v, cap), hit = ok;
  if (!ok) { v[0] = 0; ok = src ? ask_tmdb(a, v, cap) : ask_cinemeta(a, v, cap); if (ok) cache_write(key, (const unsigned char *)(v[0] ? v : "-"), v[0] ? strlen(v) : 1); }
  pthread_mutex_lock(&mu); now_[slot][0] = 0; if (!hit) { if (ok) fails[src] = 0; else if (++fails[src] >= 3) { pausedTo[src] = mono() + 60; fails[src] = 0; fprintf(stderr, "[art] no answer from %s: not asked for a minute\n", src ? "TMDB" : "the artwork search"); } } pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu);
  return ok;
}

/* a picture's file. A host that says nothing at all while others answer is left alone for a while: a provider's list is
   full of pictures on servers long gone, and each held one of the few downloads for 8 to 20 s, everything else behind it */
static struct { char host[96]; int n; double to; } deadH[24]; static double okAt = -100; static pthread_mutex_t dmu = PTHREAD_MUTEX_INITIALIZER;
static void host_of(const char *u, char *h, size_t cap) { const char *p = strstr(u, "://"); p = p ? p + 3 : u; snprintf(h, cap, "%.*s", (int)strcspn(p, "/?#"), p); }
static int host_dead(const char *h) { int r = 0; double t = mono(); pthread_mutex_lock(&dmu); for (int i = 0; i < 24; i++) if (deadH[i].to > t && !strcmp(deadH[i].host, h)) r = 1; pthread_mutex_unlock(&dmu); return r; }
static void host_said(const char *h, int answered) { double t = mono(); int at = -1, old = 0; pthread_mutex_lock(&dmu);
  for (int i = 0; i < 24; i++) { if (!strcmp(deadH[i].host, h)) at = i; if (deadH[i].to < deadH[old].to) old = i; }
  if (answered) { okAt = t; if (at >= 0) { deadH[at].host[0] = 0; deadH[at].n = 0; deadH[at].to = 0; } }
  else if (t - okAt < 15) { if (at < 0) { at = old; snprintf(deadH[at].host, sizeof deadH[at].host, "%s", h); deadH[at].n = 0; deadH[at].to = 0; } /* (nobody answers: the connection is down, no host's fault) */
    if (deadH[at].to < t) { static const int S[] = { 20, 60, 300 }; int n = deadH[at].n < 2 ? deadH[at].n : 2; deadH[at].to = t + S[n]; deadH[at].n++; fprintf(stderr, "[art] a picture server does not answer: left alone for %d s\n", S[n]); } }
  pthread_mutex_unlock(&dmu); }
unsigned char *art_file(const char *u, size_t *len, int *st) { char h[96]; host_of(u, h, sizeof h); *len = 0; *st = 0; if (host_dead(h)) return NULL;
  unsigned char *d = net_fetch_sync(u, len, st, 4000); if (!d && !*st && *len > 0) d = net_fetch_sync(u, len, st, 20000); /* (slow, but there) */
  host_said(h, d || *st || *len > 0); return d; }
static unsigned char *get(const char *u, size_t *len, int *st) { unsigned char *d = art_file(u, len, st); if (d && *len < 1000) { free(d); d = NULL; } return d; }
/* a TMDB file at the size it is shown: a backdrop is the original on a screen above 1080p (up to 3840x2160), else 1920x1080 */
static unsigned char *tmdb_pic(char what, const char *f, int w, size_t *len, int *st) { char u[200]; const char *sz[3] = { what == 'p' ? (w > 0 && w <= 342 ? "w342" : art_hd ? "w780" : "w500") : what == 's' ? "w780" : art_hd ? "original" : "w1920_and_h1080_multi_faces", what == 'b' ? "w1280" : NULL, NULL };
  unsigned char *d = NULL; for (int i = 0; sz[i] && !d; i++) { snprintf(u, sizeof u, "https://image.tmdb.org/t/p/%s/%s", sz[i], f); d = get(u, len, st); if (!d && !*st) break; } return d; }
/* the parts of an address: its lookup's key ("" when none is needed), the name's part and the TMDB file it names */
static int parts(const char *url, char *key, size_t kcap) { const char *fb = strchr(url, '|'), *p = strchr(url + 12, '/'); key[0] = 0; if (!fb || !p || p > fb) return 0; p++; size_t n = strcspn(p, "/|"); if (p[n] == '/' && p[n + 1] != '|') return 1; /* (names its file) */
  snprintf(key, kcap, "%s:%c:%d:%.*s", memchr(p, '~', n) ? "art2" : "art1", url[10], atoi(url + 12), (int)n, p); return 1; }
const char *art_standin(const char *url) { char key[760], v[160]; if (strncmp(url, ART_SCHEME "p/", 10) || !parts(url, key, sizeof key) || !key[0]) return NULL; const char *fb = strchr(url, '|') + 1; return *fb && !kept(key, v, sizeof v) ? fb : NULL; }
void art_seed(int series, const char *name, int year, const char *files) { char u[1000], key[760], v[160]; if (!files || !strchr(files, '|')) return; art_url('p', series, name, year, "", u, sizeof u); if (strncmp(u, ART_SCHEME, 8) || !parts(u, key, sizeof key) || strncmp(key, "art2", 4)) return;
  if (!kept(key, v, sizeof v) || !v[0]) cache_write(key, (const unsigned char *)files, strlen(files)); }
static unsigned char *fetch_(const char *url, int w, size_t *len, int *status, int *keep, double *found);
unsigned char *art_fetch(const char *url, int w, size_t *len, int *status, int *keep) { double t0 = mono(), t1 = t0; unsigned char *d = fetch_(url, w, len, status, keep, &t1); double t2 = mono();
  if (t2 - t0 > 1.0) fprintf(stderr, "[art] slow: %c in %.1f s, %.1f of it finding the title (%zu KB)\n", url[8], t2 - t0, t1 - t0, *len / 1024);
  return d; }
static unsigned char *fetch_(const char *url, int w, size_t *len, int *status, int *keep, double *found) {
  char what = 0, kind = 0, q[700] = "", f[40] = "", u[600]; int year = 0; *len = 0; *status = 404; *keep = 1;
  const char *fb = strchr(url, '|'); if (!fb || strncmp(url, ART_SCHEME, 8)) return NULL; what = url[8]; kind = url[10]; year = atoi(url + 12);
  const char *p = strchr(url + 12, '/'); if (p && p < fb) { p++; size_t n = strcspn(p, "/|"); if (n < sizeof q) snprintf(q, sizeof q, "%.*s", (int)n, p); p += n; if (*p == '/') snprintf(f, sizeof f, "%.*s", (int)strcspn(p + 1, "|"), p + 1); } fb++;
  Ask a = { kind == 's', year, 0, 0, q, "" }; unsigned char *d = NULL; int st = 0; char id[24] = "", v[160] = "", key[760], *po = NULL;
  if (f[0]) { d = tmdb_pic(what, f, w, len, &st); if (!d && !st) *keep = 0; }
  if (!d && strchr(q, '~')) { snprintf(key, sizeof key, "art2:%c:%d:%s", kind, year, q); /* (the whole of it, before it is cut up) */
    char *t = strchr(q, '~'), *x; *t++ = 0; a.ar = t; if ((x = strchr(t, '~'))) { *x++ = 0; if (*x == 's') { a.later = 1; x++; } a.id = atoi(x); }
    int ok = find(1, &a, key, v, sizeof v); *found = mono(); if (!ok) *keep = 0; else if (v[0]) { po = strchr(v, '|'); if (po) *po++ = 0; const char *file = what == 'p' ? po : v; if (file && *file) { d = tmdb_pic(what, file, w, len, &st); if (!d && !st) *keep = 0; } } }
  if (!d && q[0]) { snprintf(key, sizeof key, "art1:%c:%d:%s", kind, year, q); int ok = find(0, &a, key, id, sizeof id); *found = mono(); if (!ok) *keep = 0;
    else if (id[0]) { snprintf(u, sizeof u, "https://images.metahub.space/%s/%s/img", what == 'p' ? (art_hd ? "poster/big" : "poster/medium") : what == 'b' ? "background/medium" : what == 's' ? "background/small" : "logo/medium", id); d = get(u, len, &st); if (!d && !st) *keep = 0; } }
  if (!d && what != 'p' && po && *po) { d = tmdb_pic(what, po, w, len, &st); if (!d && !st) *keep = 0; } /* (no backdrop anywhere: the poster's middle, still sharper than the provider's) */
  if (d) { *status = 200; return d; }
  if (*fb) d = art_file(fb, len, status); else *status = *keep ? 404 : 0;
  return d;
}
