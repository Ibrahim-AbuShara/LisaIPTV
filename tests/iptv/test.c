/* core/iptv.c on its own, against mock.js (its address in argv[1]): the sign-in, the catalogs, the pages, the streams. */
#include "core/iptv.h"
#include "core/net.h"
#include "cJSON.h"
#include <curl/curl.h>
#include "core/art.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, n; static char key[24];
#define OK(c, ...) do { n++; if (!(c)) { bad++; printf("FAILED %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); putchar('\n'); } } while (0)
/* core/net.c's part, with curl alone */
typedef struct { NetSink f; void *ud; } S;
static size_t wr(char *p, size_t a, size_t b, void *u) { S *s = u; return s->f((const unsigned char *)p, a * b, s->ud) ? a * b : 0; }
int net_stream_sync_z(const char *url, int ms, NetSink f, void *ud) { CURL *c = curl_easy_init(); S s = { f, ud }; long st = 0; curl_easy_setopt(c, CURLOPT_URL, url); curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, (long)ms); curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, wr); curl_easy_setopt(c, CURLOPT_WRITEDATA, &s); curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, ""); curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L); CURLcode e = curl_easy_perform(c); if (!e) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &st); curl_easy_cleanup(c); return (int)st; }
const char *store_get(const char *k, const char *d) { (void)k; return d; } int cache_file(const char *k, long a, char *p, size_t c) { (void)k; (void)a; (void)p; (void)c; return 0; } unsigned char *cache_read(const char *k, long a, size_t *l) { (void)k; (void)a; (void)l; return NULL; } void cache_write(const char *k, const unsigned char *d, size_t l) { (void)k; (void)d; (void)l; } /* (core/art.c's part) */
typedef struct { unsigned char *b; size_t n; } B;
unsigned char *net_fetch_sync_hdr(const char *u, const char *h, size_t *l, int *st, int ms) { (void)h; return net_fetch_sync(u, l, st, ms); }
static const char *tmBase; static int tmCall(const char *p, char *u, size_t uc, char *h, size_t hc) { (void)hc; h[0] = 0; snprintf(u, uc, "%s/3%s", tmBase, p); return 1; }
static int keep(const unsigned char *p, size_t k, void *u) { B *b = u; if (!p) return 1; b->b = realloc(b->b, b->n + k + 1); memcpy(b->b + b->n, p, k); b->n += k; b->b[b->n] = 0; return 1; }
unsigned char *net_fetch_sync(const char *url, size_t *len, int *status, int ms) { B b = { 0 }; *status = net_stream_sync_z(url, ms, keep, &b); *len = b.n; return b.b; }

static cJSON *ask(const char *path, int want) { char u[600]; snprintf(u, sizeof u, IPTV_SCHEME "%s/%s", key, path); size_t l = 0; int st = 0; char *b = iptv_answer(u, NULL, &l, &st); OK(st == want, "%s: %d, not %d", path, st, want); if (b) OK(strlen(b) == l, "%s: length", path); cJSON *j = b ? cJSON_Parse(b) : NULL; free(b); return j; }
static const cJSON *at(const cJSON *o, const char *k) { return cJSON_GetObjectItemCaseSensitive(o, k); }
static const char *s(const cJSON *o, const char *k) { const cJSON *v = at(o, k); return cJSON_IsString(v) ? v->valuestring : ""; }
static int count(const char *path) { cJSON *j = ask(path, 200); int k = cJSON_GetArraySize(at(j, "metas")); cJSON_Delete(j); return k; }
static cJSON *sign(const char *sv, const char *us, const char *pw) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "server", sv); cJSON_AddStringToObject(o, "user", us); cJSON_AddStringToObject(o, "pass", pw); char *p = cJSON_PrintUnformatted(o); cJSON_Delete(o); size_t l = 0; int st = 0; char *b = iptv_answer(IPTV_SCHEME "signin", p, &l, &st); free(p); OK(st == 200, "signin %d", st); cJSON *j = b ? cJSON_Parse(b) : NULL; free(b); return j; }
static void parse(const char *in, const char *want, const char *us, const char *pw) { IptvLogin l; int r = iptv_login_parse(in, "", "", &l); OK(r == (want != NULL), "\"%s\" taken: %d", in, r); if (r && want) { OK(!strcmp(l.server, want), "\"%s\" -> \"%s\"", in, l.server); OK(!strcmp(l.user, us) && !strcmp(l.pass, pw), "\"%s\" -> %s / %s", in, l.user, l.pass); } }
static void *many(void *x) { char p[80]; snprintf(p, sizeof p, "catalog/movie/c%d.json", 21 + (int)(size_t)x % 5); (void)count(p); (void)count("catalog/tv/all.json"); return NULL; }
int main(int argc, char **argv) {
  const char *srv = argc > 1 ? argv[1] : "http://127.0.0.1:8899"; curl_global_init(CURL_GLOBAL_ALL);
  parse("tv.example.com:8080", "http://tv.example.com:8080", "", ""); parse(" https://tv.example.com/ ", "https://tv.example.com", "", ""); parse("http://a.b/c/", "http://a.b", "", "");
  parse("http://a.b:80/get.php?username=u%40x&password=p%2B1&type=m3u_plus&output=ts", "http://a.b:80", "u@x", "p+1"); parse("http://a.b/panel/player_api.php", "http://a.b/panel", "", "");
  parse("", NULL, "", ""); parse("ftp://a.b", NULL, "", ""); parse("a b.com", NULL, "", ""); parse("http://", NULL, "", "");
  cJSON *j = sign(srv, "demo", "wrong"); OK(!strcmp(s(at(j, "error"), "message"), "Wrong username or password"), "wrong password said"); cJSON_Delete(j);
  j = sign("http://127.0.0.1:1", "demo", "x"); OK(cJSON_IsTrue(at(j, "offline")) && s(at(j, "error"), "message")[0], "no server said"); cJSON_Delete(j);
  j = sign(srv, "demo", "demo pass+1"); const cJSON *u = at(at(j, "result"), "user"); OK(!strcmp(s(u, "email"), "demo") && at(u, "iptvMax") && at(u, "iptvMax")->valueint == 1, "signed in"); OK(!strcmp(s(u, "iptvFormats"), "m3u8,ts"), "formats %s", s(u, "iptvFormats")); cJSON_Delete(j);
  IptvLogin l; iptv_login_parse(srv, "demo", "demo pass+1", &l); iptv_key(&l, key, sizeof key); iptv_account_set(&l, "m3u8,ts", 1); OK(!strstr(key, "demo"), "key"); OK(iptv_one_connection(), "one connection");
  j = ask("addons.json", 200); const cJSON *mf = at(cJSON_GetArrayItem(at(at(j, "result"), "addons"), 0), "manifest"); OK(cJSON_GetArraySize(at(mf, "catalogs")) == 16, "%d catalogs", cJSON_GetArraySize(at(mf, "catalogs"))); cJSON_Delete(j);
  pthread_t t[12]; for (size_t i = 0; i < 12; i++) pthread_create(&t[i], NULL, many, (void *)i); for (int i = 0; i < 12; i++) pthread_join(t[i], NULL);
  OK(count("catalog/tv/c3.json") == 12, "a live category"); OK(count("catalog/movie/all.json") == 100, "the first page"); OK(count("catalog/movie/all/skip=100.json") == 30, "the second"); OK(count("catalog/movie/all/skip=200.json") == 0, "the end");
  OK(count("catalog/movie/c25.json") == 26, "a category"); OK(count("catalog/movie/all/genre=Sci-Fi%20%26%20Fantasy.json") == 26, "a genre"); OK(count("catalog/series/all.json") == 42, "series");
  int g = count("catalog/movie/all/search=golden.json"); OK(g > 0 && g < 60, "search %d", g); OK(count("catalog/movie/all/search=zzzz.json") == 0, "search nothing"); OK(count("suggest/any/golden.json") > 3, "suggestions");
  j = ask("catalog/movie/all.json", 200); { double last = 1e18; const cJSON *m; int k = 0; cJSON_ArrayForEach(m, at(j, "metas")) { double id = atof(s(m, "id") + 6); if (id > last) k++; last = id; } OK(!k, "newest first"); } cJSON_Delete(j);
  j = ask("meta/movie/iptvm_5003.json", 200); const cJSON *m = at(j, "meta"); OK(s(m, "name")[0] && s(m, "description")[0] && s(m, "background")[0], "a film's page"); cJSON_Delete(j);
  j = ask("meta/series/iptvs_801.json", 200); m = at(j, "meta"); OK(cJSON_GetArraySize(at(m, "videos")) == 12, "%d episodes", cJSON_GetArraySize(at(m, "videos"))); { const cJSON *v = cJSON_GetArrayItem(at(m, "videos"), 7); OK(!strcmp(s(v, "id"), "iptvs_801:2:2"), "episode id %s", s(v, "id")); } cJSON_Delete(j);
  char w[300]; const cJSON *st; j = ask("stream/tv/iptvl_1000.json", 200); st = at(j, "streams"); snprintf(w, sizeof w, "%s/live/demo/demo%%20pass%%2B1/1000.m3u8", srv); OK(cJSON_GetArraySize(st) == 2 && !strcmp(s(cJSON_GetArrayItem(st, 0), "url"), w), "live: %s", s(cJSON_GetArrayItem(st, 0), "url")); OK(iptv_is_stream(w) && !iptv_is_stream("http://other/x"), "is_stream"); cJSON_Delete(j);
  j = ask("stream/movie/iptvm_5003.json", 200); snprintf(w, sizeof w, "%s/movie/demo/demo%%20pass%%2B1/5003.mkv", srv); OK(!strcmp(s(cJSON_GetArrayItem(at(j, "streams"), 0), "url"), w), "film: %s", s(cJSON_GetArrayItem(at(j, "streams"), 0), "url")); cJSON_Delete(j);
  j = ask("stream/series/iptvs_801:2:3.json", 200); snprintf(w, sizeof w, "%s/series/demo/demo%%20pass%%2B1/80122.mkv", srv); OK(!strcmp(s(cJSON_GetArrayItem(at(j, "streams"), 0), "url"), w), "episode: %s", s(cJSON_GetArrayItem(at(j, "streams"), 0), "url")); cJSON_Delete(j);
  if (argc > 2) { /* a provider with Arabic films and match summaries, and a stand-in for TMDB */
    tmBase = argv[2]; art_tmdb = tmCall; IptvLogin b; iptv_login_parse(argv[2], "demo", "demo pass+1", &b); iptv_key(&b, key, sizeof key); iptv_account_set(&b, "m3u8,ts", 1);
    j = ask("catalog/movie/region.json", 200); const cJSON *ms = at(j, "metas"), *x; static const char *const WANT[] = { "درويش", "صقر وكناريا", "الشاطر" }; for (int i = 0; i < 3; i++) OK(!strncmp(s(cJSON_GetArrayItem(ms, i), "name"), WANT[i], strlen(WANT[i])), "the region's %d: %s", i, s(cJSON_GetArrayItem(ms, i), "name"));
    int mt = 0, tot = cJSON_GetArraySize(ms); cJSON_ArrayForEach(x, ms) if (strstr(s(x, "name"), "ملخص")) mt++; OK(!mt, "%d matches in Latest", mt); cJSON_Delete(j);
    j = ask("catalog/movie/region/skip=100.json", 200); OK(tot == 100 && cJSON_GetArraySize(at(j, "metas")) == 1, "the rest: %d and %d", tot, cJSON_GetArraySize(at(j, "metas"))); cJSON_Delete(j);
    OK(count("catalog/movie/region/search=%D9%85%D9%84%D8%AE%D8%B5.json") == 3, "a search finds the summaries"); OK(count("suggest/any/%D9%85%D9%84%D8%AE%D8%B5.json") > 0, "suggestions too");
    j = ask("catalog/movie/regionpop.json", 200); ms = at(j, "metas"); OK(cJSON_GetArraySize(ms) == 4, "%d popular", cJSON_GetArraySize(ms)); OK(!strcmp(s(cJSON_GetArrayItem(ms, 0), "type"), "movie") && !strcmp(s(cJSON_GetArrayItem(ms, 1), "type"), "series"), "a film, then a series"); cJSON_Delete(j);
    OK(count("catalog/movie/regionpop/skip=4.json") == 0, "no more after them");
    j = ask("addons.json", 200); OK(!strcmp(s(cJSON_GetArrayItem(at(at(cJSON_GetArrayItem(at(at(j, "result"), "addons"), 0), "manifest"), "catalogs"), 0), "id"), "regionpop"), "Popular now is there"); char *all = cJSON_PrintUnformatted(j); OK(!strstr(all, "ملخصات"), "their category is no row and no filter"); free(all); cJSON_Delete(j); art_tmdb = NULL; }
  iptv_account_clear(); OK(!iptv_is_stream(w), "cleared"); cJSON_Delete(ask("catalog/movie/all.json", 401));
  printf("iptv: %d checks, %d failed\n", n, bad); return bad != 0; }
