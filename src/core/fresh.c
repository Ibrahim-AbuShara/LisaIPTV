/* The Middle East's new films and series (see fresh.h) */
#include "core/fresh.h"
#include "core/art.h"
#include "core/json.h"
#include "core/net.h"
#include "core/store.h"
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DAY 86400L
#define MAXF 500
/* what is asked: Arabic titles of the last year; what the cinemas of Egypt, Saudi Arabia and the Emirates show; what came
   to the streaming services there; Turkish series, much watched there; Arabic series back with new episodes.
   {A} a year ago, {B} eight months ago, {C} four months ago, {T} today */
static const char *const FILMS[] = {
  "/discover/movie?with_original_language=ar&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=1", "/discover/movie?with_original_language=ar&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=2",
  "/discover/movie?with_original_language=ar&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=3",
  "/discover/movie?with_original_language=ar&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=4",
  "/discover/movie?with_original_language=ar&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=5",
  "/discover/movie?with_origin_country=EG&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=1", "/discover/movie?with_origin_country=EG&primary_release_date.gte={A}&primary_release_date.lte={T}&sort_by=popularity.desc&page=2",
  "/discover/movie?region=EG&with_release_type=2%7C3&release_date.gte={C}&release_date.lte={T}&sort_by=popularity.desc&page=1", "/discover/movie?region=SA&with_release_type=2%7C3&release_date.gte={C}&release_date.lte={T}&sort_by=popularity.desc&page=1", "/discover/movie?region=AE&with_release_type=2%7C3&release_date.gte={C}&release_date.lte={T}&sort_by=popularity.desc&page=1",
  "/discover/movie?watch_region=EG&with_watch_monetization_types=flatrate&primary_release_date.gte={B}&primary_release_date.lte={T}&sort_by=popularity.desc&page=1",
  "/discover/movie?watch_region=SA&with_watch_monetization_types=flatrate&primary_release_date.gte={B}&primary_release_date.lte={T}&sort_by=popularity.desc&page=1", NULL };
static const char *const SHOWS[] = {
  "/discover/tv?with_original_language=ar&first_air_date.gte={A}&first_air_date.lte={T}&sort_by=popularity.desc&page=1", "/discover/tv?with_original_language=ar&first_air_date.gte={A}&first_air_date.lte={T}&sort_by=popularity.desc&page=2",
  "/discover/tv?with_original_language=ar&first_air_date.gte={A}&first_air_date.lte={T}&sort_by=popularity.desc&page=3",
  "/discover/tv?with_origin_country=EG&first_air_date.gte={A}&first_air_date.lte={T}&sort_by=popularity.desc&page=1",
  "/discover/tv?with_original_language=tr&first_air_date.gte={A}&first_air_date.lte={T}&sort_by=popularity.desc&page=1",
  "/discover/tv?watch_region=EG&with_watch_monetization_types=flatrate&first_air_date.gte={B}&first_air_date.lte={T}&sort_by=popularity.desc&page=1",
  "/discover/tv?watch_region=SA&with_watch_monetization_types=flatrate&first_air_date.gte={B}&first_air_date.lte={T}&sort_by=popularity.desc&page=1",
  "*/discover/tv?with_original_language=ar&air_date.gte={C}&air_date.lte={T}&sort_by=popularity.desc&page=1", NULL }; /* (*: any year of the provider's will do) */

/* what is popular, of any year: Arabic titles, Egyptian ones, what streams in the region and what its cinemas show; Turkish series too */
static const char *const POPFILMS[] = {
  "/discover/movie?with_original_language=ar&vote_count.gte=3&sort_by=popularity.desc&page=1",
  "/discover/movie?with_original_language=ar&vote_count.gte=3&sort_by=popularity.desc&page=2",
  "/discover/movie?with_original_language=ar&vote_count.gte=3&sort_by=popularity.desc&page=3",
  "/discover/movie?with_origin_country=EG&vote_count.gte=3&sort_by=popularity.desc&page=1",
  "/discover/movie?with_origin_country=EG&vote_count.gte=3&sort_by=popularity.desc&page=2",
  "/discover/movie?watch_region=EG&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=1",
  "/discover/movie?watch_region=EG&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=2",
  "/discover/movie?watch_region=SA&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=1",
  "/discover/movie?watch_region=AE&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=1",
  "/discover/movie?region=EG&with_release_type=2%7C3&release_date.gte={C}&release_date.lte={T}&sort_by=popularity.desc&page=1",
  "/discover/movie?region=AE&with_release_type=2%7C3&release_date.gte={C}&release_date.lte={T}&sort_by=popularity.desc&page=1",
  NULL };
static const char *const POPSHOWS[] = {
  "/discover/tv?with_original_language=ar&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=1",
  "/discover/tv?with_original_language=ar&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=2",
  "/discover/tv?with_original_language=ar&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=3",
  "/discover/tv?with_origin_country=EG&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=1",
  "/discover/tv?with_origin_country=EG&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=2",
  "/discover/tv?with_original_language=tr&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=1",
  "/discover/tv?with_original_language=tr&without_genres=10763%2C10767&vote_count.gte=3&sort_by=popularity.desc&page=2",
  "/discover/tv?watch_region=EG&without_genres=10763%2C10767&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=1",
  "/discover/tv?watch_region=EG&without_genres=10763%2C10767&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=2",
  "/discover/tv?watch_region=SA&without_genres=10763%2C10767&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=1",
  "/discover/tv?watch_region=AE&without_genres=10763%2C10767&with_watch_monetization_types=flatrate&vote_count.gte=50&sort_by=popularity.desc&page=1",
  NULL };
static const char *const *const Q[4] = { FILMS, SHOWS, POPFILMS, POPSHOWS }; static const char *const KEY[4] = { "fresh4:m", "fresh4:s", "fresh4:pm", "fresh4:ps" }; /* (a list's place: series + 2 when popular) */

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static struct { Fresh *f; int n, busy; unsigned stamp; time_t at; double retry; } G[4];
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void day(time_t t, char *out, size_t cap) { struct tm tm; gmtime_r(&t, &tm); strftime(out, cap, "%Y-%m-%d", &tm); }
static void path_of(const char *p, int ar, char *out, size_t cap) { time_t now = time(NULL); size_t o = 0; if (*p == '*') p++;
  for (; *p && o + 24 < cap; p++) { if (*p == '{') { day(now - (p[1] == 'A' ? 365 : p[1] == 'B' ? 240 : p[1] == 'C' ? 120 : 0) * DAY, out + o, cap - o); o += strlen(out + o); p += 2; } else out[o++] = *p; }
  snprintf(out + o, cap - o, "&include_adult=false&language=%s", ar ? "ar" : "en-US"); }
static void add_name(Fresh *f, const char *s) { char h[72]; art_norm(s, h, sizeof h); if (strlen(h) < 2) return; for (int i = 0; i < FRESH_NAMES; i++) { if (!strcmp(f->name[i], h)) return; if (!f->name[i][0]) { memcpy(f->name[i], h, sizeof h); return; } } }
/* a month of age weighs as much as half the popularity */
static double score_of(const cJSON *m, const char *date, int back) { int y, mo, d; double age = 400; struct tm tm; memset(&tm, 0, sizeof tm);
  if (sscanf(date, "%d-%d-%d", &y, &mo, &d) == 3) { tm.tm_year = y - 1900; tm.tm_mon = mo - 1; tm.tm_mday = d; age = difftime(time(NULL), mktime(&tm)) / DAY; if (age < 0) age = 0; } if (back && age > 60) age = 60; /* (new episodes: about as new as two months) */
  double pop = log2(1 + js_num(m, "popularity", 0)); return (pop > 8 ? 8 : pop) - age / 30; }

typedef struct { int series, popular, nq, next, ok; const char *const *q; Fresh *f; int n; pthread_mutex_t m; } Job;
static void *asker(void *arg) { Job *J = arg;
  for (;;) { pthread_mutex_lock(&J->m); int i = J->next < J->nq * 2 ? J->next++ : -1; pthread_mutex_unlock(&J->m); if (i < 0) return NULL;
    char p[400], u[1200], h[480]; const char *q = J->q[i / 2]; int back = *q == '*'; path_of(q, i & 1, p, sizeof p); if (!art_tmdb || !art_tmdb(p, u, sizeof u, h, sizeof h)) return NULL;
    size_t n = 0; int st = 0; unsigned char *b = net_fetch_sync_hdr(u, h[0] ? h : NULL, &n, &st, 8000); cJSON *j = b && st == 200 ? cJSON_Parse((char *)b) : NULL; free(b); const cJSON *m;
    pthread_mutex_lock(&J->m); if (j) J->ok++;
    cJSON_ArrayForEach(m, js_arr(j, "results")) { int id = (int)js_num(m, "id", 0), k; if (id <= 0) continue; for (k = 0; k < J->n; k++) if (J->f[k].id == id) break;
      const char *date = js_str(m, J->series ? "first_air_date" : "release_date", ""); Fresh *f = &J->f[k];
      if (k == J->n) { if (k == MAXF) continue; memset(f, 0, sizeof *f); f->id = id; f->year = atoi(date); f->score = J->popular ? js_num(m, "popularity", 0) : score_of(m, date, back); f->arabic = !strcmp(js_str(m, "original_language", ""), "ar"); J->n++; }
      if (back) { f->year = 0; double s = score_of(m, date, 1); if (s > f->score) f->score = s; }
      { const char *b = js_str(m, "backdrop_path", ""), *po = js_str(m, "poster_path", ""); if ((*b || *po) && (!f->pics[0] || (i & 1))) snprintf(f->pics, sizeof f->pics, "%s|%s", *b == '/' ? b + 1 : b, *po == '/' ? po + 1 : po); } /* (the Arabic answer's, as a lookup takes them) */
      add_name(f, js_str(m, J->series ? "name" : "title", "")); add_name(f, js_str(m, J->series ? "original_name" : "original_title", "")); }
    pthread_mutex_unlock(&J->m); cJSON_Delete(j); } }
static int best(const void *a, const void *b) { const Fresh *x = a, *y = b; return x->score > y->score ? -1 : x->score < y->score ? 1 : y->id - x->id; }
/* G's lock is not held; busy is set */
static void renew(int s) {
  Job J; memset(&J, 0, sizeof J); J.series = s & 1; J.popular = s >> 1; J.q = Q[s]; while (J.q[J.nq]) J.nq++; J.f = calloc(MAXF, sizeof *J.f); pthread_mutex_init(&J.m, NULL); double t0 = mono();
  if (J.f) { pthread_t t[4]; int k = 0; for (; k < 4; k++) if (pthread_create(&t[k], NULL, asker, &J)) break; if (!k) asker(&J); while (k) pthread_join(t[--k], NULL); }
  int good = J.f && J.n && J.ok * 2 >= J.nq * 2; /* (half of the answers, at least) */
  fprintf(stderr, "[fresh] %s in the Middle East: %d of %d answers, %d titles in %.1f s\n", s == 0 ? "films new" : s == 1 ? "series new" : s == 2 ? "films popular" : "series popular", J.ok, J.nq * 2, J.n, mono() - t0);
  if (good) { qsort(J.f, (size_t)J.n, sizeof *J.f, best); cJSON *a = cJSON_CreateArray();
    for (int i = 0; i < J.n; i++) { cJSON *o = cJSON_CreateObject(), *nm = cJSON_AddArrayToObject(o, "n"); cJSON_AddNumberToObject(o, "id", J.f[i].id); cJSON_AddNumberToObject(o, "y", J.f[i].year); cJSON_AddNumberToObject(o, "s", J.f[i].score); cJSON_AddNumberToObject(o, "a", J.f[i].arabic); cJSON_AddStringToObject(o, "p", J.f[i].pics); for (int k = 0; k < FRESH_NAMES && J.f[i].name[k][0]; k++) cJSON_AddItemToArray(nm, cJSON_CreateString(J.f[i].name[k])); cJSON_AddItemToArray(a, o); }
    char *t = cJSON_PrintUnformatted(a); if (t) cache_write(KEY[s], (unsigned char *)t, strlen(t)); free(t); cJSON_Delete(a); }
  pthread_mutex_lock(&mu); if (good) { free(G[s].f); G[s].f = J.f; G[s].n = J.n; G[s].stamp++; G[s].at = time(NULL); J.f = NULL; } else G[s].retry = mono() + 300; G[s].busy = 0; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu);
  free(J.f); pthread_mutex_destroy(&J.m);
}
static void *behind(void *a) { renew((int)(intptr_t)a); return NULL; }
static void from_disk(int s) { /* locked */
  const char *key = KEY[s]; size_t n = 0; char p[1200]; unsigned char *b = cache_read(key, 14 * DAY, &n); if (!b) return; cJSON *j = cJSON_ParseWithLength((char *)b, n); free(b); int c = cJSON_IsArray(j) ? cJSON_GetArraySize(j) : 0; Fresh *f = c > 0 ? calloc((size_t)c, sizeof *f) : NULL; const cJSON *o, *x; int k = 0;
  if (f) { cJSON_ArrayForEach(o, j) { f[k].id = (int)js_num(o, "id", 0); f[k].year = (int)js_num(o, "y", 0); f[k].score = js_num(o, "s", 0); f[k].arabic = (int)js_num(o, "a", 0); snprintf(f[k].pics, sizeof f[k].pics, "%s", js_str(o, "p", "")); int i = 0; cJSON_ArrayForEach(x, js_arr(o, "n")) if (i < FRESH_NAMES && cJSON_IsString(x)) snprintf(f[k].name[i++], sizeof f[k].name[0], "%s", x->valuestring); k++; }
    G[s].f = f; G[s].n = k; G[s].stamp++; G[s].at = cache_file(key, DAY / 2, p, sizeof p) ? time(NULL) : 0; }
  cJSON_Delete(j); }
Fresh *fresh_get(int series, int popular, int *n, unsigned *stamp) {
  int s = (series != 0) + 2 * (popular != 0); *n = 0; *stamp = 0; if (!art_tmdb_on()) return NULL;
  pthread_mutex_lock(&mu); while (G[s].busy && !G[s].f) pthread_cond_wait(&cv, &mu);
  if (!G[s].f) from_disk(s);
  if (!G[s].busy && time(NULL) - G[s].at > DAY / 2 && mono() >= G[s].retry) { G[s].busy = 1;
    if (!G[s].f) { pthread_mutex_unlock(&mu); renew(s); pthread_mutex_lock(&mu); }
    else { pthread_t t; if (pthread_create(&t, NULL, behind, (void *)(intptr_t)s)) G[s].busy = 0; else pthread_detach(t); } }
  Fresh *r = NULL; if (G[s].f && (r = malloc(sizeof *r * (size_t)G[s].n))) { memcpy(r, G[s].f, sizeof *r * (size_t)G[s].n); *n = G[s].n; *stamp = G[s].stamp; }
  pthread_mutex_unlock(&mu); return r; }
