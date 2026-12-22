/* An Xtream Codes account answered as an addon (see iptv.h). Worker threads only, but for the account's setters. */
#include "core/iptv.h"
#include "core/art.h"
#include "core/fresh.h"
#include "core/net.h"
#include "core/json.h"
#include <ctype.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

enum { K_LIVE, K_MOVIE, K_SERIES, NKIND };
static const char *const TYPE[NKIND] = { "tv", "movie", "series" };
static const char *const IDP[NKIND] = { "iptvl_", "iptvm_", "iptvs_" };
#define PAGE_LIVE 500        /* channels to an answer */
#define PAGE_VOD 100         /* films or series to an answer */
#define SEARCH_MAX 60
#define HOME_CATS 12         /* the categories of films, and of series, that get a row of their own; every one is a genre of "Latest" */
#define LIST_FRESH 21600     /* seconds a list is used before it is asked for again */
#define MAX_ITEMS 200000
#define MAX_ARENA (48u << 20)
#define CAT_LISTS 24         /* single categories kept in memory */

/* ---- small helpers ------------------------------------------------------------------------- */
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void copy(char *d, size_t cap, const char *s) { snprintf(d, cap, "%s", s ? s : ""); }
/* cut to n bytes without splitting a UTF-8 character */
static void copy_utf8(char *d, size_t cap, const char *s) {
  size_t n = strlen(s); if (n >= cap) { n = cap - 1; while (n && ((unsigned char)s[n] & 0xc0) == 0x80) n--; }
  memcpy(d, s, n); d[n] = 0;
}
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static void unesc(const char *s, size_t n, char *out, size_t cap) {
  size_t o = 0;
  for (size_t i = 0; i < n && o + 1 < cap; i++) {
    if (s[i] == '%' && i + 2 < n && hexv(s[i + 1]) >= 0 && hexv(s[i + 2]) >= 0) { out[o++] = (char)(hexv(s[i + 1]) * 16 + hexv(s[i + 2])); i += 2; }
    else out[o++] = s[i]; }
  out[o] = 0;
}
static void esc(const char *s, char *out, size_t cap) {
  size_t o = 0;
  for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s;
    if (isalnum(c) || strchr("-_.~", c)) out[o++] = (char)c; else o += (size_t)snprintf(out + o, cap - o, "%%%02X", c); }
  out[o] = 0;
}
/* a value of "a=b&c=d", decoded; 0 when it is not there */
static int arg_of(const char *q, const char *name, char *out, size_t cap) {
  size_t nl = strlen(name); out[0] = 0;
  while (q && *q) { size_t l = strcspn(q, "&");
    if (l > nl && q[nl] == '=' && !strncmp(q, name, nl)) { unesc(q + nl + 1, l - nl - 1, out, cap); return 1; }
    q += l; if (*q == '&') q++; }
  return 0;
}
/* panels write numbers as text and text as numbers: either way */
static void field(const cJSON *o, const char *k, char *out, size_t cap) {
  const cJSON *v = o ? cJSON_GetObjectItemCaseSensitive(o, k) : NULL; out[0] = 0;
  if (cJSON_IsString(v) && v->valuestring) { const char *s = v->valuestring; while (isspace((unsigned char)*s)) s++; copy_utf8(out, cap, s); size_t n = strlen(out); while (n && isspace((unsigned char)out[n - 1])) out[--n] = 0; }
  else if (cJSON_IsNumber(v)) snprintf(out, cap, "%.15g", v->valuedouble);
}
static double num(const cJSON *o, const char *k) { return js_numstr(o, k, 0); }
static void first_field(const cJSON *o, const char *const *ks, char *out, size_t cap) { out[0] = 0; for (; *ks && !out[0]; ks++) { field(o, *ks, out, cap); if (!strcmp(out, "null") || !strcmp(out, "N/A")) out[0] = 0; } }
static int is_http(const char *s) { return !strncasecmp(s, "http://", 7) || !strncasecmp(s, "https://", 8); }
/* a picture's address as a panel gives it: only a real one, spaces encoded */
static void picture(const char *s, char *out, size_t cap) {
  size_t o = 0; out[0] = 0; if (!is_http(s)) return;
  for (; *s && o + 4 < cap; s++) { if (*s == ' ') { memcpy(out + o, "%20", 3); o += 3; } else out[o++] = *s; }
  if (*s) o = 0; /* (too long to keep whole: none) */
  out[o] = 0;
}
/* a year in "2021-03-04" or "Some film (2021)" */
static int year_of(const char *s) {
  for (const char *p = s; *p; p++) if ((p == s || !isdigit((unsigned char)p[-1])) && (!strncmp(p, "19", 2) || !strncmp(p, "20", 2)) && isdigit((unsigned char)p[2]) && isdigit((unsigned char)p[3]) && !isdigit((unsigned char)p[4])) {
    if (p == s ? (!p[4] || p[4] == '-' || p[4] == '/') : (p[-1] == '(' || p[-1] == '[' || p[-1] == '-' || p[-1] == '/' || (p[-1] == ' ' && p - s > 1 && (p[-2] == '(' || p[-2] == '[')))) return atoi(p); }
  return 0;
}
static void split_list(cJSON *to, const char *key, const char *s) { /* "a, b, c" as an array */
  cJSON *a = cJSON_AddArrayToObject(to, key);
  while (*s) { size_t l = strcspn(s, ",/|"); char t[128]; size_t n = l < sizeof t - 1 ? l : sizeof t - 1; memcpy(t, s, n); t[n] = 0;
    char *b = t; while (*b == ' ') b++; size_t m = strlen(b); while (m && b[m - 1] == ' ') b[--m] = 0;
    if (*b) cJSON_AddItemToArray(a, cJSON_CreateString(b));
    s += l; if (*s) s++; }
}
static char *finish(cJSON *o, size_t *len) { char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); if (len) *len = t ? strlen(t) : 0; return t; }

/* ---- the account --------------------------------------------------------------------------- */
typedef struct { IptvLogin l; char formats[64], key[24]; int maxConn, on; unsigned gen; } Acct;
static pthread_mutex_t amu = PTHREAD_MUTEX_INITIALIZER;
static Acct A;
static Acct acct(void) { pthread_mutex_lock(&amu); Acct a = A; pthread_mutex_unlock(&amu); return a; }
static void lists_drop(void);

int iptv_login_parse(const char *server, const char *user, const char *pass, IptvLogin *out) {
  memset(out, 0, sizeof *out); while (*server == ' ') server++;
  char s[1024]; copy(s, sizeof s, server); size_t n = strlen(s); while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
  if (!s[0]) return 0;
  copy(out->user, sizeof out->user, user ? user : ""); copy(out->pass, sizeof out->pass, pass ? pass : "");
  char *q = strchr(s, '?');
  if (q) { *q++ = 0; char v[128]; if (arg_of(q, "username", v, sizeof v) && v[0]) copy(out->user, sizeof out->user, v); if (arg_of(q, "password", v, sizeof v) && v[0]) copy(out->pass, sizeof out->pass, v); }
  char full[1100]; snprintf(full, sizeof full, "%s%s", strstr(s, "://") ? "" : "http://", s); if (!is_http(full)) return 0;
  /* a page of the panel, not a folder it lives in: taken off */
  static const char *const PAGES[] = { "/get.php", "/player_api.php", "/panel_api.php", "/xmltv.php", "/c", NULL };
  char *host = strstr(full, "://") + 3; n = strlen(full); while (n > (size_t)(host - full) && full[n - 1] == '/') full[--n] = 0;
  for (int i = 0; PAGES[i]; i++) { size_t l = strlen(PAGES[i]); if (n > l && full + n - l > host && !strcmp(full + n - l, PAGES[i])) { full[n - l] = 0; break; } }
  n = strlen(full); while (n && full[n - 1] == '/') full[--n] = 0;
  if (!*host || strlen(full) >= sizeof out->server || strpbrk(full, " \"<>")) return 0;
  copy(out->server, sizeof out->server, full); return 1;
}
void iptv_key(const IptvLogin *l, char *out, size_t cap) {
  unsigned long long h = 1469598103934665603ull; const char *p[3] = { l->server, l->user, l->pass };
  for (int i = 0; i < 2; i++) { for (const char *c = p[i]; *c; c++) h = (h ^ (unsigned char)*c) * 1099511628211ull; h = (h ^ 0x1f) * 1099511628211ull; } /* (not the password: changed by the provider, the library stays) */
  snprintf(out, cap, "x%016llx", h);
}
void iptv_account_set(const IptvLogin *l, const char *formats, int maxConn) {
  char key[24]; iptv_key(l, key, sizeof key);
  pthread_mutex_lock(&amu); int same = A.on && !memcmp(&A.l, l, sizeof *l);
  A.l = *l; copy(A.formats, sizeof A.formats, formats); copy(A.key, sizeof A.key, key); A.maxConn = maxConn; A.on = 1; if (!same) A.gen++;
  pthread_mutex_unlock(&amu); if (!same) lists_drop();
}
void iptv_account_clear(void) { pthread_mutex_lock(&amu); unsigned g = A.gen; memset(&A, 0, sizeof A); A.gen = g + 1; pthread_mutex_unlock(&amu); lists_drop(); }
int iptv_max_connections(void) { pthread_mutex_lock(&amu); int m = A.on ? A.maxConn : 0; pthread_mutex_unlock(&amu); return m; }
int iptv_one_connection(void) { return iptv_max_connections() <= 1; }
int iptv_is_id(const char *id) { return id && !strncmp(id, "iptv", 4) && id[4] && id[5] == '_'; }
int iptv_is_stream(const char *url) { int r = 0; pthread_mutex_lock(&amu); size_t n = A.on ? strlen(A.l.server) : 0; r = n && url && !strncmp(url, A.l.server, n) && url[n] == '/'; pthread_mutex_unlock(&amu); return r; }

/* ---- the provider's API -------------------------------------------------------------------- */
/* a few requests at a time: panels answer a burst with a ban */
static pthread_mutex_t smu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t scv = PTHREAD_COND_INITIALIZER; static int slots = 4;
static void slot_take(void) { pthread_mutex_lock(&smu); while (!slots) pthread_cond_wait(&scv, &smu); slots--; pthread_mutex_unlock(&smu); }
static void slot_give(void) { pthread_mutex_lock(&smu); slots++; pthread_cond_signal(&scv); pthread_mutex_unlock(&smu); }
static void api_url(const IptvLogin *l, const char *args, char *out, size_t cap) {
  char u[400], p[400]; esc(l->user, u, sizeof u); esc(l->pass, p, sizeof p);
  snprintf(out, cap, "%s/player_api.php?username=%s&password=%s%s%s", l->server, u, p, args && *args ? "&" : "", args ? args : "");
}
static cJSON *api(const IptvLogin *l, const char *args, int *status) {
  char url[1400]; api_url(l, args, url, sizeof url); size_t n = 0; int st = 0;
  slot_take(); unsigned char *b = net_fetch_sync(url, &n, &st, 25000); slot_give();
  if (status) *status = st; if (!b) return NULL;
  const char *s = (const char *)b; size_t k = n; if (k >= 3 && !memcmp(s, "\xef\xbb\xbf", 3)) { s += 3; k -= 3; }
  cJSON *j = cJSON_ParseWithLength(s, k); free(b); return j;
}

/* ---- signing in ---------------------------------------------------------------------------- */
static char *err_json(const char *msg) { cJSON *o = cJSON_CreateObject(), *e = cJSON_AddObjectToObject(o, "error"); cJSON_AddStringToObject(e, "message", msg); return finish(o, NULL); }
static char *signin(const IptvLogin *l) {
  int st = 0; cJSON *j = api(l, NULL, &st); const cJSON *u = js_obj(j, "user_info");
  if (!u) { cJSON_Delete(j);
    if (st == 401 || st == 403) return err_json("Wrong username or password");
    if (!st) { cJSON *o = cJSON_CreateObject(); cJSON_AddBoolToObject(o, "offline", 1); cJSON_AddStringToObject(cJSON_AddObjectToObject(o, "error"), "message", "Can\xe2\x80\x99t reach the server. Check its address"); return finish(o, NULL); }
    return err_json("This server is not an Xtream Codes IPTV server"); }
  if (num(u, "auth") != 1) { cJSON_Delete(j); return err_json("Wrong username or password"); }
  char stt[32], exp[32]; field(u, "status", stt, sizeof stt); field(u, "exp_date", exp, sizeof exp); double e = atof(exp);
  if ((stt[0] && strcasecmp(stt, "Active") && strcasecmp(stt, "Trial")) || (e > 0 && e < (double)time(NULL) && !stt[0])) {
    const char *m = !strcasecmp(stt, "Expired") || !stt[0] ? "This subscription has expired" : "This account is blocked by the provider"; cJSON_Delete(j); return err_json(m); }
  char key[24]; iptv_key(l, key, sizeof key);
  cJSON *o = cJSON_CreateObject(), *r = cJSON_AddObjectToObject(o, "result"); cJSON_AddStringToObject(r, "authKey", key);
  cJSON *us = cJSON_AddObjectToObject(r, "user"); cJSON_AddStringToObject(us, "_id", key); cJSON_AddStringToObject(us, "email", l->user);
  cJSON_AddNumberToObject(us, "iptvExp", e > 0 ? e : 0); cJSON_AddNumberToObject(us, "iptvMax", num(u, "max_connections"));
  char fm[64] = ""; const cJSON *f; const cJSON *fa = js_arr(u, "allowed_output_formats"); size_t k = 0;
  if (fa) cJSON_ArrayForEach(f, fa) if (cJSON_IsString(f) && k + strlen(f->valuestring) + 2 < sizeof fm) k += (size_t)snprintf(fm + k, sizeof fm - k, "%s%s", k ? "," : "", f->valuestring);
  cJSON_AddStringToObject(us, "iptvFormats", fm); cJSON_Delete(j); return finish(o, NULL);
}

/* ---- the categories ------------------------------------------------------------------------ */
typedef struct { int id; char name[96], genre[48]; } Cat; /* genre: the name as Discover's filter holds it */
typedef struct { Cat *c; int n; unsigned gen; double at; } Cats;
static Cats C[NKIND]; static pthread_mutex_t cmu = PTHREAD_MUTEX_INITIALIZER;
/* the provider's categories of one kind, a copy (malloc'd); *n -1: it did not answer */
static Cat *cats_get(int kind, int *n, int fresh) {
  static const char *const ACT[NKIND] = { "action=get_live_categories", "action=get_vod_categories", "action=get_series_categories" };
  Acct a = acct(); *n = -1; if (!a.on) return NULL;
  pthread_mutex_lock(&cmu); int have = C[kind].c && C[kind].gen == a.gen && (!fresh || mono() - C[kind].at < 60); pthread_mutex_unlock(&cmu);
  if (!have) { cJSON *j = api(&a.l, ACT[kind], NULL), *o;
    if (cJSON_IsArray(j)) { int m = cJSON_GetArraySize(j), k = 0; Cat *c = calloc((size_t)(m ? m : 1), sizeof *c);
      cJSON_ArrayForEach(o, j) { char id[32]; field(o, "category_id", id, sizeof id); field(o, "category_name", c[k].name, sizeof c[k].name); if (!id[0] || !c[k].name[0]) continue;
        c[k].id = atoi(id); copy_utf8(c[k].genre, sizeof c[k].genre, c[k].name); k++; }
      pthread_mutex_lock(&cmu); free(C[kind].c); C[kind].c = c; C[kind].n = k; C[kind].gen = a.gen; C[kind].at = mono(); pthread_mutex_unlock(&cmu); have = 1; }
    cJSON_Delete(j); }
  pthread_mutex_lock(&cmu); Cat *r = NULL; if (C[kind].c && C[kind].gen == a.gen) { *n = C[kind].n; r = malloc(sizeof *r * (size_t)(*n ? *n : 1)); if (r) memcpy(r, C[kind].c, sizeof *r * (size_t)*n); else *n = -1; } pthread_mutex_unlock(&cmu);
  return r;
}
static void cats_name(int kind, int id, char *out, size_t cap) { int n; Cat *c = cats_get(kind, &n, 0); out[0] = 0; for (int i = 0; i < n; i++) if (c[i].id == id) { copy(out, cap, c[i].genre); break; } free(c); }

/* ---- the lists ----------------------------------------------------------------------------- */
/* a title kept small (a provider can list a hundred thousand): its words in one block */
typedef struct { uint32_t id, name, icon, added; int cat[3]; uint16_t rating, year; char ext[8]; } Tit;
typedef struct { int kind, cat; Tit *t; int n, cap; char *mem; size_t used, mcap; double at, useAt; int loading, ok, refs; unsigned gen; } List;
#define NLIST (NKIND + CAT_LISTS)
static List *LS[NLIST]; /* the first NKIND: everything of a kind; then single categories */
static pthread_mutex_t lmu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t lcv = PTHREAD_COND_INITIALIZER;
static void list_free(List *l) { if (!l) return; free(l->t); free(l->mem); free(l); }
static void lists_drop(void) { pthread_mutex_lock(&lmu); for (int i = 0; i < NLIST; i++) if (LS[i] && !LS[i]->refs && !LS[i]->loading) { list_free(LS[i]); LS[i] = NULL; } pthread_mutex_unlock(&lmu); } /* (one in use: its generation says it is old) */

static uint32_t keep(List *l, const char *s) { /* 0: nothing kept */
  size_t n = strlen(s) + 1; if (n == 1) return 0; if (!l->used) l->used = 1;
  if (l->used + n > l->mcap) { size_t c = l->mcap ? l->mcap * 2 : 1u << 16; while (c < l->used + n) c *= 2; if (c > MAX_ARENA) { c = MAX_ARENA; if (l->used + n > c) return 0; } char *m = realloc(l->mem, c); if (!m) return 0; m[0] = 0; l->mem = m; l->mcap = c; }
  memcpy(l->mem + l->used, s, n); uint32_t at = (uint32_t)l->used; l->used += n; return at;
}
static const char *str(const List *l, uint32_t at) { return at && l->mem ? l->mem + at : ""; }
static void take(List *l, const cJSON *o) {
  char b[600], pic[600]; int series = l->kind == K_SERIES; double id = num(o, series ? "series_id" : "stream_id"); if (id <= 0 || l->n >= MAX_ITEMS) return;
  static const char *const NM[] = { "name", "title", NULL }; first_field(o, NM, b, 256); if (!b[0]) return;
  Tit t; memset(&t, 0, sizeof t); t.id = (uint32_t)id; t.cat[0] = t.cat[1] = t.cat[2] = -1;
  { char c[32]; field(o, "category_id", c, sizeof c); int k = 0; if (c[0]) t.cat[k++] = atoi(c);
    const cJSON *e; const cJSON *ids = js_arr(o, "category_ids"); if (ids) cJSON_ArrayForEach(e, ids) { int v = cJSON_IsNumber(e) ? e->valueint : cJSON_IsString(e) ? atoi(e->valuestring) : -1; if (v >= 0 && k < 3 && v != t.cat[0] && v != t.cat[1]) t.cat[k++] = v; } }
  if (l->cat >= 0 && t.cat[0] < 0) t.cat[0] = l->cat;
  if (l->cat >= 0 && t.cat[0] != l->cat && t.cat[1] != l->cat && t.cat[2] != l->cat) return; /* (a panel that ignored the category asked for) */
  t.name = keep(l, b); if (!t.name) return;
  char rel[48] = ""; if (l->kind != K_LIVE) { static const char *const RL[] = { "year", "releaseDate", "release_date", "releasedate", NULL }; first_field(o, RL, rel, sizeof rel); int y = year_of(rel); if (!y) y = year_of(b); t.year = (uint16_t)y; double r = num(o, "rating"); t.rating = (uint16_t)(r > 0 && r <= 10 ? r * 10 + 0.5 : 0); }
  field(o, series ? "cover" : "stream_icon", b, sizeof b); picture(b, pic, sizeof pic); t.icon = keep(l, pic);
  t.added = (uint32_t)num(o, series ? "last_modified" : "added"); field(o, "container_extension", t.ext, sizeof t.ext);
  if (l->n == l->cap) { int c = l->cap ? l->cap * 2 : 512; Tit *g = realloc(l->t, sizeof *g * (size_t)c); if (!g) return; l->t = g; l->cap = c; }
  l->t[l->n++] = t;
}
/* the answer read as it arrives, one title at a time: the whole of it is tens of megabytes and never held at once */
typedef struct { List *l; char *b; size_t n, cap; int depth, str, esc, bad, any; char first; } Reader;
static int on_bytes(const unsigned char *p, size_t n, void *ud) {
  Reader *r = ud; if (!p) return 1;
  for (size_t i = 0; i < n; i++) { char c = (char)p[i];
    if (!r->first) { if (isspace((unsigned char)c) || (unsigned char)c >= 0x80) continue; r->first = c; if (c != '[' && c != '{') { r->bad = 1; return 0; } }
    int in = r->depth >= 2 || (r->depth == 1 && c == '{' && !r->str);
    if (in) { if (r->n + 2 > r->cap) { size_t k = r->cap ? r->cap * 2 : 4096; if (k > (4u << 20)) { r->bad = 1; return 0; } char *g = realloc(r->b, k); if (!g) { r->bad = 1; return 0; } r->b = g; r->cap = k; } r->b[r->n++] = c; }
    if (r->str) { if (r->esc) r->esc = 0; else if (c == '\\') r->esc = 1; else if (c == '"') r->str = 0; continue; }
    if (c == '"') r->str = 1;
    else if (c == '{' || c == '[') r->depth++;
    else if (c == '}' || c == ']') { r->depth--;
      if (r->depth == 1) { if (r->n && r->b[0] == '{') { cJSON *o = cJSON_ParseWithLength(r->b, r->n); if (o) { r->any = 1; take(r->l, o); cJSON_Delete(o); } } r->n = 0; }
      if (r->depth <= 0) { r->depth = -1; return 1; } } }
  return 1;
}
static int newest(const void *x, const void *y) { const Tit *a = x, *b = y; return a->added < b->added ? 1 : a->added > b->added ? -1 : a->id < b->id ? 1 : a->id > b->id ? -1 : 0; }
static int list_load(const Acct *a, List *l) {
  static const char *const ACT[NKIND] = { "get_live_streams", "get_vod_streams", "get_series" };
  char args[96], url[1400]; if (l->cat >= 0) snprintf(args, sizeof args, "action=%s&category_id=%d", ACT[l->kind], l->cat); else snprintf(args, sizeof args, "action=%s", ACT[l->kind]);
  api_url(&a->l, args, url, sizeof url); Reader r; memset(&r, 0, sizeof r); r.l = l; double t0 = mono();
  slot_take(); int st = net_stream_sync_z(url, 180000, on_bytes, &r); slot_give(); free(r.b);
  int ok = st == 200 && !r.bad && r.first && r.depth < 0; /* (cut short: not taken for the whole list) */
  if (ok && l->kind != K_LIVE) qsort(l->t, (size_t)l->n, sizeof *l->t, newest);
  if (l->n && l->n < l->cap) { Tit *g = realloc(l->t, sizeof *g * (size_t)l->n); if (g) { l->t = g; l->cap = l->n; } }
  if (l->used && l->used < l->mcap) { char *g = realloc(l->mem, l->used); if (g) { l->mem = g; l->mcap = l->used; } }
  fprintf(stderr, "[iptv] %s%s: %s, %d entries in %.1f s (%zu KB kept)\n", ACT[l->kind], l->cat >= 0 ? " (one category)" : "", ok ? "answered" : st ? "a wrong answer" : "no answer", l->n, mono() - t0, (l->used + sizeof(Tit) * (size_t)l->n) >> 10);
  return ok;
}
static void list_release(List *l) { pthread_mutex_lock(&lmu); l->refs--; int kept = 0; for (int i = 0; i < NLIST; i++) if (LS[i] == l) kept = 1; if (!kept && !l->refs) list_free(l); pthread_mutex_unlock(&lmu); }
/* a list, held until list_release. cat -1: everything of the kind. A single category comes from the whole list when that
   is in, else on its own (the first rows never wait for a hundred thousand titles). NULL: the provider did not answer */
static List *list_get(int kind, int cat) {
  Acct a = acct(); if (!a.on) return NULL; if (kind == K_LIVE) cat = -1;
  pthread_mutex_lock(&lmu);
  for (;;) { double now = mono(); List *full = LS[kind];
    if (full && full->ok && full->gen == a.gen && now - full->at < LIST_FRESH) { full->refs++; full->useAt = now; pthread_mutex_unlock(&lmu); return full; }
    int at = -1;
    if (cat < 0) at = kind;
    else { int freeAt = -1, old = -1; for (int i = NKIND; i < NLIST; i++) { List *l = LS[i];
        if (!l) { if (freeAt < 0) freeAt = i; continue; }
        if (l->kind == kind && l->cat == cat && l->gen == a.gen) { at = i; break; }
        if (!l->refs && !l->loading && (old < 0 || l->useAt < LS[old]->useAt)) old = i; }
      if (at < 0) { at = freeAt >= 0 ? freeAt : old; if (at >= 0 && LS[at]) { list_free(LS[at]); LS[at] = NULL; } if (at < 0) { pthread_cond_wait(&lcv, &lmu); continue; } } }
    List *l = LS[at];
    if (l && l->loading) { pthread_cond_wait(&lcv, &lmu); if (LS[at] && LS[at] != l) continue; if (!LS[at]) { pthread_mutex_unlock(&lmu); return NULL; } continue; } /* (another thread is on it: its answer is this one's too) */
    if (l && l->ok && l->gen == a.gen && now - l->at < LIST_FRESH) { l->refs++; l->useAt = now; pthread_mutex_unlock(&lmu); return l; }
    /* asked for now, the old one kept to fall back on */
    List *nw = calloc(1, sizeof *nw), *old = l; if (!nw) { pthread_mutex_unlock(&lmu); return NULL; }
    nw->kind = kind; nw->cat = cat; nw->loading = 1; nw->gen = a.gen; LS[at] = nw; pthread_mutex_unlock(&lmu);
    int ok = list_load(&a, nw);
    pthread_mutex_lock(&lmu); nw->loading = 0; nw->ok = ok; nw->at = nw->useAt = mono();
    if (!ok) { LS[at] = NULL; list_free(nw); nw = NULL; if (old && old->gen == a.gen && old->ok) { old->at = mono() - LIST_FRESH + 300; LS[at] = nw = old; old = NULL; } } /* (asked again in five minutes) */
    if (old && !old->refs) list_free(old);
    if (nw) nw->refs++; pthread_cond_broadcast(&lcv); pthread_mutex_unlock(&lmu); return nw; }
}
static int in_cat(const Tit *t, int cat) { return cat < 0 || t->cat[0] == cat || t->cat[1] == cat || t->cat[2] == cat; }

/* ---- the answers --------------------------------------------------------------------------- */
static void no_file(char *u) { char *bar = strchr(u, '|'); if (bar) { char *sl = bar; while (sl > u && sl[-1] != '/') sl--; memmove(sl, bar, strlen(bar) + 1); } } /* (a list's backdrop has the poster to fall back on: the poster's file at TMDB is no backdrop) */
/* a football match or its summary ("ملخص مباراة ...") among the films: only a search brings it, no row and no list */
static int is_match(const char *s) { static const char *const A[] = { "ملخص", "أهداف مبار", "اهداف مبار", "أهداف لقاء", "اهداف لقاء", NULL }, *const B[] = { "دوري", "كأس", "كاس", "الجولة", "الجوله", NULL };
  for (int i = 0; A[i]; i++) if (strstr(s, A[i])) return 1; if (strcasestr(s, "highlights")) return 1;
  if (strstr(s, "مباراة") || strstr(s, "مباراه")) for (int i = 0; B[i]; i++) if (strstr(s, B[i])) return 1; return 0; }
static int is_match_cat(const char *s) { return strstr(s, "ملخص") || strstr(s, "مباريات") || strcasestr(s, "highlights"); }
typedef struct { int id[16], n; } Hidden; /* the categories that are such */
static void hidden_cats(int kind, Hidden *h) { h->n = 0; if (kind == K_LIVE) return; int n; Cat *c = cats_get(kind, &n, 0); for (int i = 0; i < n && h->n < 16; i++) if (is_match_cat(c[i].name)) h->id[h->n++] = c[i].id; free(c); }
static int is_hidden(const List *l, const Tit *t, const Hidden *h) { if (l->kind == K_LIVE) return 0; for (int i = 0; i < h->n; i++) if (in_cat(t, h->id[i])) return 1; return is_match(str(l, t->name)); }

/* "Latest": the provider's titles in the order of what is new in the Middle East (core/fresh.c), each once, then its others,
   the newest added first. Found by name, in Arabic letters or Latin ones, and the year or the one next to it */
typedef struct { const char *nm; int at; } Name;
static int by_name(const void *a, const void *b) { const Name *x = a, *y = b; int c = strcmp(x->nm, y->nm); return c ? c : x->at - y->at; }
static struct { int *ix, n, top; double at; unsigned gen, stamp; } LOS[2][NKIND]; static pthread_mutex_t omu = PTHREAD_MUTEX_INITIALIZER;
static int *latest_order(const List *l, int pop, int *n, int *top) { /* malloc'd places in l->t; *top: how many are the region's. pop: what is popular there, of any year, and nothing after it */
  int nf = 0; unsigned stamp = 0; Fresh *f = fresh_get(l->kind == K_SERIES, pop, &nf, &stamp); int k = l->kind, *r = NULL; *n = *top = 0;
  pthread_mutex_lock(&omu);
  if (!LOS[pop][k].ix || LOS[pop][k].at != l->at || LOS[pop][k].gen != l->gen || LOS[pop][k].stamp != stamp) { Hidden h; hidden_cats(k, &h); double t0 = mono();
    int *ix = malloc(sizeof *ix * (size_t)(l->n + nf + 1)), *got = malloc(sizeof *got * (size_t)(nf + 1)), m = 0, nn = 0; Name *N = malloc(sizeof *N * (size_t)(nf * FRESH_NAMES + 1)); char *used = calloc((size_t)l->n + 1, 1);
    if (ix && got && N && used) { for (int i = 0; i < nf; i++) { got[i] = -1; for (int j = 0; j < FRESH_NAMES && f[i].name[j][0]; j++) N[nn++] = (Name){ f[i].name[j], i }; } qsort(N, (size_t)nn, sizeof *N, by_name);
      time_t now = time(NULL); struct tm tm; gmtime_r(&now, &tm); int thisYear = tm.tm_year + 1900;
      for (int i = 0; i < l->n; i++) { const Tit *t = &l->t[i]; const char *name = str(l, t->name); if (is_hidden(l, t, &h)) { used[i] = 2; continue; }
        double old = difftime(now, (time_t)t->added) / 86400; if (!nn || (pop ? !t->year && k == K_MOVIE : t->year && t->year < thisYear - 2 ? k != K_SERIES || old > 120 : !t->year && old > 400)) continue; /* (an old one: not what is new; a series may be back) */
        int heavy = strstr(name, "4K") || strstr(name, "4k") ? 1 : 0;
        for (int w = 0; w < 2; w++) { char q[96], v[72]; if (w) art_query(name, q, sizeof q); else art_query_ar(name, k == K_SERIES, q, sizeof q, NULL); art_norm(q, v, sizeof v); if (strlen(v) < 2) continue;
          int lo = 0, hi = nn; while (lo < hi) { int mid = (lo + hi) / 2; if (strcmp(N[mid].nm, v) < 0) lo = mid + 1; else hi = mid; }
          int pick = -1; for (; lo < nn && !strcmp(N[lo].nm, v); lo++) { const Fresh *c = &f[N[lo].at]; if (c->year && t->year && abs(c->year - t->year) > 1) continue; if (pick < 0 || (c->year == t->year && f[pick].year != t->year)) pick = N[lo].at; }
          if (pick < 0) continue; int o = got[pick]; if (o < 0 || (!heavy && (strstr(str(l, l->t[o].name), "4K") || strstr(str(l, l->t[o].name), "4k")))) got[pick] = i; break; } } /* (of its copies the plain one: the provider's 4K ones ask for a fast connection) */
      int at[2] = { 0, 0 }, na = 0; /* Arabic ones and the others by turns, each kind best first: neither crowds the other out of the row */
      for (int turn = 1; at[0] < nf || at[1] < nf; turn = !turn) { int *i = &at[turn]; for (; *i < nf; (*i)++) if (!f[*i].arabic == !turn && got[*i] >= 0 && !used[got[*i]]) { ix[m++] = got[*i]; used[got[*i]] = 1; { const Tit *t = &l->t[got[*i]]; art_seed(k == K_SERIES, str(l, t->name), t->year, f[*i].pics); } /* (its pictures need no search) */ na += turn; (*i)++; break; } } int tp = m;
      if (!pop) for (int i = 0; i < l->n; i++) if (!used[i]) ix[m++] = i;
      free(LOS[pop][k].ix); LOS[pop][k].ix = ix; ix = NULL; LOS[pop][k].n = m; LOS[pop][k].top = tp; LOS[pop][k].at = l->at; LOS[pop][k].gen = l->gen; LOS[pop][k].stamp = stamp;
      fprintf(stderr, "[iptv] %s %s: %d of the region's %d are here, %d of them Arabic (%.2f s)\n", pop ? "popular" : "latest", TYPE[k], tp, nf, na, mono() - t0); }
    free(ix); free(got); free(N); free(used); }
  if (LOS[pop][k].ix && (r = malloc(sizeof *r * (size_t)(LOS[pop][k].n + 1)))) { memcpy(r, LOS[pop][k].ix, sizeof *r * (size_t)LOS[pop][k].n); *n = LOS[pop][k].n; *top = LOS[pop][k].top; }
  pthread_mutex_unlock(&omu); free(f); return r; }
static cJSON *tit_json(const List *l, const Tit *t) {
  cJSON *m = cJSON_CreateObject(); char id[32]; snprintf(id, sizeof id, "%s%u", IDP[l->kind], t->id);
  cJSON_AddStringToObject(m, "id", id); cJSON_AddStringToObject(m, "type", TYPE[l->kind]); cJSON_AddStringToObject(m, "name", str(l, t->name));
  const char *ic = str(l, t->icon);
  if (l->kind == K_LIVE) { if (*ic) cJSON_AddStringToObject(m, "logo", ic); cJSON_AddStringToObject(m, "posterShape", "square"); }
  else { char u[500]; const char *nm = str(l, t->name); int sr = l->kind == K_SERIES; art_url('p', sr, nm, t->year, ic, u, sizeof u); if (u[0]) cJSON_AddStringToObject(m, "poster", u);
    if (art_known(nm, sr)) { art_url('b', sr, nm, t->year, ic, u, sizeof u); if (!strncmp(u, ART_SCHEME, 8)) { no_file(u); cJSON_AddStringToObject(m, "background", u); } art_url('l', sr, nm, t->year, "", u, sizeof u); if (u[0]) cJSON_AddStringToObject(m, "logo", u); }
    char y[16]; if (t->year) { snprintf(y, sizeof y, "%d", t->year); cJSON_AddStringToObject(m, "releaseInfo", y); } if (t->rating) { snprintf(y, sizeof y, "%.1f", t->rating / 10.0); cJSON_AddStringToObject(m, "imdbRating", y); } }
  return m;
}
static const char *find_ci(const char *h, const char *n) { size_t k = strlen(n); for (; *h; h++) if (!strncasecmp(h, n, k)) return h; return NULL; }
/* every word asked for is in the name: 0 no, 3 it starts with them all, 2 at a word's start, 1 somewhere */
static int matches(const char *name, const char *q) {
  char t[128]; copy(t, sizeof t, q); int all = 0; char *sv = NULL;
  for (char *w = strtok_r(t, " ", &sv); w; w = strtok_r(NULL, " ", &sv)) { const char *p = find_ci(name, w); if (!p) return 0; if (p == name || !isalnum((unsigned char)p[-1])) all++; else all -= 100; }
  if (!strncasecmp(name, q, strlen(q))) return 3; return all > 0 ? 2 : 1;
}
/* Home's first row: films and series popular in the Middle East, by turns */
static char *ans_popular(int skip, size_t *len, int *status) {
  cJSON *o = cJSON_CreateObject(), *ms = cJSON_AddArrayToObject(o, "metas"); static const int KD[2] = { K_MOVIE, K_SERIES }; List *l[2]; int *ix[2], n[2] = { 0, 0 }, top, seen = 0, k = 0, more = 0;
  for (int i = 0; i < 2; i++) { l[i] = list_get(KD[i], -1); ix[i] = l[i] ? latest_order(l[i], 1, &n[i], &top) : NULL; if (!ix[i]) n[i] = 0; }
  for (int at = 0; !more && (at < n[0] || at < n[1]); at++) for (int i = 0; i < 2; i++) { if (at >= n[i] || seen++ < skip) continue; if (k == PAGE_VOD) { more = 1; break; } cJSON_AddItemToArray(ms, tit_json(l[i], &l[i]->t[ix[i][at]])); k++; }
  int any = l[0] || l[1]; for (int i = 0; i < 2; i++) { free(ix[i]); if (l[i]) list_release(l[i]); }
  if (!any) { cJSON_Delete(o); *status = 502; return NULL; }
  cJSON_AddBoolToObject(o, "hasMore", more); *status = 200; return finish(o, len); }
static char *ans_catalog(int kind, const char *id, const char *extra, size_t *len, int *status) {
  char v[256]; int skip = arg_of(extra, "skip", v, sizeof v) ? atoi(v) : 0, cat = id[0] == 'c' ? atoi(id + 1) : -1; if (skip < 0) skip = 0; if (!strcmp(id, "regionpop")) return ans_popular(skip, len, status);
  char genre[64]; if (cat < 0 && arg_of(extra, "genre", genre, sizeof genre) && genre[0]) { int n; Cat *c = cats_get(kind, &n, 0); cat = -2; for (int i = 0; i < n && cat == -2; i++) if (!strcmp(c[i].genre, genre)) cat = c[i].id; free(c); if (n < 0) { *status = 502; return NULL; } }
  char q[128]; int search = arg_of(extra, "search", q, sizeof q); if (search) { char *b = q; while (*b == ' ') b++; memmove(q, b, strlen(b) + 1); size_t n = strlen(q); while (n && q[n - 1] == ' ') q[--n] = 0; }
  cJSON *o = cJSON_CreateObject(), *ms = cJSON_AddArrayToObject(o, "metas"); int more = 0;
  if (cat != -2 && (!search || q[0])) { List *l = list_get(kind, search ? -1 : cat); if (!l) { cJSON_Delete(o); *status = 502; return NULL; }
    if (search) { int k = 0; for (int want = 3; want >= 1 && k < SEARCH_MAX; want--) for (int i = 0; i < l->n && k < SEARCH_MAX; i++) if (matches(str(l, l->t[i].name), q) == want) { cJSON_AddItemToArray(ms, tit_json(l, &l->t[i])); k++; } }
    else if (cat == -1 && kind != K_LIVE) { int no = 0, top = 0, *ix = latest_order(l, 0, &no, &top), page = PAGE_VOD; if (top >= 15 && skip < top && skip + page > top) page = top - skip; /* (the region's end with their page: a row on Home is theirs alone) */
      for (int i = skip; i < no && i < skip + page; i++) cJSON_AddItemToArray(ms, tit_json(l, &l->t[ix[i]])); more = no > skip + page; free(ix); }
    else { int page = kind == K_LIVE ? PAGE_LIVE : PAGE_VOD, seen = 0, k = 0; Hidden h; hidden_cats(kind, &h);
      for (int i = 0; i < l->n; i++) { if (!in_cat(&l->t[i], cat) || is_hidden(l, &l->t[i], &h)) continue; if (seen++ < skip) continue; if (k == page) { more = 1; break; } cJSON_AddItemToArray(ms, tit_json(l, &l->t[i])); k++; } }
    list_release(l); }
  cJSON_AddBoolToObject(o, "hasMore", more); *status = 200; return finish(o, len);
}
static void add_extra(cJSON *cat, const char *name, int required) { cJSON *a = cJSON_GetObjectItemCaseSensitive(cat, "extra"); if (!a) a = cJSON_AddArrayToObject(cat, "extra"); cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "name", name); if (required) cJSON_AddBoolToObject(e, "isRequired", 1); cJSON_AddItemToArray(a, e); }
static cJSON *add_cat(cJSON *cats, int kind, const char *id, const char *name) { cJSON *c = cJSON_CreateObject(); cJSON_AddStringToObject(c, "type", TYPE[kind]); cJSON_AddStringToObject(c, "id", id); cJSON_AddStringToObject(c, "name", name); cJSON_AddItemToArray(cats, c); return c; }
/* the account as one installed source. The films' and the series' rows come before the channels': the boards read the
   catalogs in this order */
static char *ans_addons(const Acct *a, size_t *len, int *status) {
  Cat *c[NKIND]; int n[NKIND], any = 0; for (int k = 0; k < NKIND; k++) { c[k] = cats_get(k, &n[k], 1); if (n[k] >= 0) any = 1; }
  if (!any) { for (int k = 0; k < NKIND; k++) free(c[k]); *status = 502; return NULL; }
  cJSON *o = cJSON_CreateObject(), *list = cJSON_AddArrayToObject(cJSON_AddObjectToObject(o, "result"), "addons"), *ad = cJSON_CreateObject(); cJSON_AddItemToArray(list, ad);
  char u[64]; snprintf(u, sizeof u, IPTV_SCHEME "%s/manifest.json", a->key); cJSON_AddStringToObject(ad, "transportUrl", u);
  cJSON *m = cJSON_AddObjectToObject(ad, "manifest"); cJSON_AddStringToObject(m, "id", "iptv.xtream"); cJSON_AddStringToObject(m, "name", "IPTV"); cJSON_AddStringToObject(m, "version", "1.0.0"); cJSON_AddStringToObject(m, "description", "Channels, films and series from your IPTV provider");
  static const char *const RES[] = { "catalog", "meta", "stream" }; cJSON_AddItemToObject(m, "resources", cJSON_CreateStringArray(RES, 3)); cJSON_AddItemToObject(m, "types", cJSON_CreateStringArray(TYPE, NKIND)); cJSON_AddItemToObject(m, "idPrefixes", cJSON_CreateStringArray(IDP, NKIND));
  cJSON *cats = cJSON_AddArrayToObject(m, "catalogs"); char id[24];
  for (int k = K_MOVIE; k <= K_SERIES; k++) { int o = 0; for (int i = 0; i < n[k]; i++) if (!is_match_cat(c[k][i].name)) c[k][o++] = c[k][i]; if (n[k] > 0) n[k] = o; } /* (matches and their summaries: found by a search alone) */
  if (art_tmdb_on() && (n[K_MOVIE] > 0 || n[K_SERIES] > 0)) add_extra(add_cat(cats, K_MOVIE, "regionpop", "Popular now"), "skip", 0); /* (films and series in one: core/stremio.c puts it first on Home, by its id) */
  for (int k = K_MOVIE; k <= K_SERIES; k++) if (n[k] > 0) { cJSON *x = add_cat(cats, k, "region", "Latest"); add_extra(x, "genre", 0); add_extra(x, "search", 0); add_extra(x, "skip", 0);
    cJSON *op = cJSON_AddArrayToObject(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(x, "extra"), 0), "options"); for (int i = 0; i < n[k]; i++) cJSON_AddItemToArray(op, cJSON_CreateString(c[k][i].genre)); }
  for (int i = 0; i < HOME_CATS; i++) for (int k = K_MOVIE; k <= K_SERIES; k++) if (i < n[k]) { snprintf(id, sizeof id, "c%d", c[k][i].id); add_extra(add_cat(cats, k, id, c[k][i].name), "skip", 0); }
  for (int i = 0; i < n[K_LIVE]; i++) { snprintf(id, sizeof id, "c%d", c[K_LIVE][i].id); add_extra(add_cat(cats, K_LIVE, id, c[K_LIVE][i].name), "skip", 0); }
  if (n[K_LIVE] > 0) add_extra(add_cat(cats, K_LIVE, "all", "Channels"), "search", 1);
  for (int k = 0; k < NKIND; k++) free(c[k]);
  *status = 200; return finish(o, len);
}

/* the last title pages' answers: the page, then its streams, ask for the same */
typedef struct { int kind; unsigned id, gen; double at; cJSON *j; int refs; } Info;
static Info *IC[8]; static pthread_mutex_t imu = PTHREAD_MUTEX_INITIALIZER;
static void info_free(Info *i) { cJSON_Delete(i->j); free(i); }
static Info *info_get(const Acct *a, int kind, unsigned id) {
  pthread_mutex_lock(&imu); for (int i = 0; i < 8; i++) if (IC[i] && IC[i]->kind == kind && IC[i]->id == id && IC[i]->gen == a->gen && mono() - IC[i]->at < 1800) { IC[i]->refs++; Info *r = IC[i]; pthread_mutex_unlock(&imu); return r; } pthread_mutex_unlock(&imu);
  char args[64]; snprintf(args, sizeof args, kind == K_MOVIE ? "action=get_vod_info&vod_id=%u" : "action=get_series_info&series_id=%u", id);
  cJSON *j = api(&a->l, args, NULL); if (!cJSON_IsObject(j)) { cJSON_Delete(j); return NULL; }
  Info *n = calloc(1, sizeof *n); n->kind = kind; n->id = id; n->gen = a->gen; n->at = mono(); n->j = j; n->refs = 2; /* (the cache's and the caller's) */
  pthread_mutex_lock(&imu); int o = 0; for (int i = 0; i < 8; i++) { if (!IC[i]) { o = i; break; } if (IC[i]->at < IC[o]->at) o = i; } if (IC[o] && !--IC[o]->refs) info_free(IC[o]); IC[o] = n; pthread_mutex_unlock(&imu); return n;
}
static void info_release(Info *i) { if (!i) return; pthread_mutex_lock(&imu); if (!--i->refs) info_free(i); pthread_mutex_unlock(&imu); }

static void add_str(cJSON *o, const char *k, const char *v) { if (v && *v) cJSON_AddStringToObject(o, k, v); }
static void iso_time(time_t t, char *out, size_t cap) { struct tm tm; gmtime_r(&t, &tm); strftime(out, cap, "%Y-%m-%dT%H:%M:%S.000Z", &tm); }
/* "2021-03-04..." as the protocol's date; 0 when it is not one */
static int iso_date(const char *s, char *out, size_t cap) { int y, m, d; if (sscanf(s, "%d-%d-%d", &y, &m, &d) != 3 || y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31) return 0; snprintf(out, cap, "%04d-%02d-%02dT00:00:00.000Z", y, m, d); return 1; }
static int fill_known(cJSON *m, int kind, unsigned id) { /* what the lists in memory already say of it */
  int f = 0; pthread_mutex_lock(&lmu);
  for (int i = 0; i < NLIST && !f; i++) { List *l = LS[i]; if (!l || !l->ok || l->loading || l->kind != kind) continue;
    for (int k = 0; k < l->n; k++) if (l->t[k].id == id) { cJSON *t = tit_json(l, &l->t[k]), *c = t->child; while (c) { cJSON *nx = c->next; if (!cJSON_GetObjectItemCaseSensitive(m, c->string)) { cJSON *d = cJSON_DetachItemViaPointer(t, c); char nm[32]; copy(nm, sizeof nm, d->string); cJSON_AddItemToObject(m, nm, d); } c = nx; }
        if (l->t[k].cat[0] >= 0) cJSON_AddNumberToObject(m, "iptvCat", l->t[k].cat[0]); if (l->t[k].ext[0]) cJSON_AddStringToObject(m, "iptvExt", l->t[k].ext); cJSON_Delete(t); f = 1; break; } }
  pthread_mutex_unlock(&lmu); return f;
}
/* a panel's title for an episode often repeats the show ("Show - S01E02 - The name"): the name alone */
static void ep_title(const char *t, int num, char *out, size_t cap) {
  const char *best = t;
  for (const char *p = t; *p; p++) if ((*p == 'S' || *p == 's') && isdigit((unsigned char)p[1]) && (p == t || !isalnum((unsigned char)p[-1]))) { const char *q = p + 1; while (isdigit((unsigned char)*q)) q++; while (*q == ' ') q++; if (*q != 'E' && *q != 'e') continue; q++; if (!isdigit((unsigned char)*q)) continue; while (isdigit((unsigned char)*q)) q++; best = q; }
  while (*best && strchr(" -:._|", *best)) best++;
  if (*best) copy_utf8(out, cap, best); else snprintf(out, cap, "Episode %d", num);
}
static const cJSON *episode_lists(const cJSON *j) { const cJSON *e = cJSON_GetObjectItemCaseSensitive(j, "episodes"); return cJSON_IsObject(e) || cJSON_IsArray(e) ? e : NULL; }
static int ep_season(const cJSON *list, const cJSON *ep) { double s = js_numstr(ep, "season", -1); if (s >= 0) return (int)s; return list->string ? atoi(list->string) : 1; }
static void common_meta(cJSON *m, const cJSON *in, int kind) {
  static const char *const PIC[] = { "movie_image", "cover_big", "cover", NULL }, *const PLOT[] = { "plot", "description", NULL }, *const CAST[] = { "cast", "actors", NULL }, *const REL[] = { "releasedate", "releaseDate", "release_date", NULL };
  char b[1600], p[600]; first_field(in, PIC, b, 600); picture(b, p, sizeof p); add_str(m, "poster", p);
  const cJSON *bd = cJSON_GetObjectItemCaseSensitive(in, "backdrop_path"); if (cJSON_IsArray(bd)) bd = cJSON_GetArrayItem(bd, 0); if (cJSON_IsString(bd) && bd->valuestring) { picture(bd->valuestring, p, sizeof p); add_str(m, "background", p); }
  first_field(in, PLOT, b, sizeof b); add_str(m, "description", b);
  field(in, "genre", b, sizeof b); if (b[0]) split_list(m, "genres", b);
  first_field(in, CAST, b, sizeof b); if (b[0]) split_list(m, "cast", b); field(in, "director", b, sizeof b); if (b[0]) split_list(m, "director", b);
  first_field(in, REL, b, 64); int y = year_of(b); if (y) { char t[16]; snprintf(t, sizeof t, "%d", y); add_str(m, "releaseInfo", t); } if (iso_date(b, p, sizeof p)) add_str(m, "released", p);
  double r = num(in, "rating"); if (r > 0 && r <= 10) { char t[16]; snprintf(t, sizeof t, "%.1f", r); add_str(m, "imdbRating", t); }
  int sec = (int)num(in, "duration_secs"), mn = sec / 60; if (!mn && kind == K_SERIES) mn = (int)num(in, "episode_run_time"); if (mn > 0) { char t[24]; snprintf(t, sizeof t, "%d min", mn); add_str(m, "runtime", t); }
  field(in, "youtube_trailer", b, 128); if (b[0]) { const char *v = strstr(b, "v="); v = v ? v + 2 : strrchr(b, '/') ? strrchr(b, '/') + 1 : b; char t[24]; size_t l = strspn(v, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_");
    if (l == 11) { memcpy(t, v, 11); t[11] = 0; cJSON *a = cJSON_AddArrayToObject(m, "trailers"), *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "source", t); cJSON_AddStringToObject(o, "type", "Trailer"); cJSON_AddItemToArray(a, o); } }
}
/* the panel sends the guide's words in base64 */
static void b64(const char *s, char *out, size_t cap) { size_t o = 0; unsigned acc = 0; int bits = 0; for (; *s && *s != '='; s++) { int c = *s, v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; if (v < 0) continue; acc = acc << 6 | (unsigned)v; bits += 6; if (bits >= 8) { bits -= 8; if (o + 1 < cap) out[o++] = (char)(acc >> bits & 255); } } out[o] = 0; }
static char *ans_meta(const Acct *a, int kind, const char *id, size_t *len, int *status) {
  unsigned n = (unsigned)strtoul(id + 6, NULL, 10); cJSON *o = cJSON_CreateObject(), *m = cJSON_AddObjectToObject(o, "meta"); char b[600];
  snprintf(b, sizeof b, "%s%u", IDP[kind], n); cJSON_AddStringToObject(m, "id", b); cJSON_AddStringToObject(m, "type", TYPE[kind]);
  if (kind == K_LIVE) { List *l = list_get(K_LIVE, -1); if (l) list_release(l); int known = fill_known(m, kind, n); if (!known) { cJSON_Delete(o); *status = l ? 404 : 502; return NULL; }
    char args[64]; snprintf(args, sizeof args, "action=get_short_epg&stream_id=%u&limit=2", n); cJSON *e = api(&a->l, args, NULL), *p; char text[900] = ""; size_t k = 0;
    cJSON *ls = e ? cJSON_GetObjectItemCaseSensitive(e, "epg_listings") : NULL; if (cJSON_IsArray(ls)) cJSON_ArrayForEach(p, ls) { char t[300]; b64(js_str(p, "title", ""), t, sizeof t); if (t[0] && k + 340 < sizeof text) k += (size_t)snprintf(text + k, sizeof text - k, "%s%s", k ? " \xc2\xb7 " : "", t); }
    cJSON_Delete(e); add_str(m, "description", text); cJSON_AddNumberToObject(o, "cacheMaxAge", 300); *status = 200; return finish(o, len); }
  Info *inf = info_get(a, kind, n); const cJSON *in = inf ? js_obj(inf->j, "info") : NULL, *md = inf ? js_obj(inf->j, "movie_data") : NULL;
  if (in) { common_meta(m, in, kind); static const char *const NM[] = { "name", "title", "o_name", NULL }; first_field(md ? md : in, NM, b, 256); if (!b[0]) first_field(in, NM, b, 256); add_str(m, "name", b);
    field(md ? md : in, "category_id", b, 32); if (b[0]) cJSON_AddNumberToObject(m, "iptvCat", atoi(b)); }
  char *op = NULL; { const char *v = js_str(m, "poster", NULL); if (v) { op = strdup(v); cJSON_DeleteItemFromObjectCaseSensitive(m, "poster"); } }
  int known = fill_known(m, kind, n); if (!js_str(m, "poster", NULL)) add_str(m, "poster", op); free(op);
  if (!js_str(m, "name", NULL) || (!inf && !known)) { info_release(inf); cJSON_Delete(o); *status = inf ? 404 : 502; return NULL; }
  { int cat = (int)js_num(m, "iptvCat", -1); if (cat >= 0) { char g[64]; cats_name(kind, cat, g, sizeof g); add_str(m, "iptvGenre", g); } }
  { char u[500]; const char *nm = js_str(m, "name", ""), *own; int sr = kind == K_SERIES, y = atoi(js_str(m, "releaseInfo", "0")), had = js_str(m, "logo", NULL) != NULL; /* sharper artwork: the list's own address where there is one (the same picture, already loaded), else by this page's name and year */
    if (!had && y) { art_url('l', sr, nm, y, "", u, sizeof u); add_str(m, "logo", u); }
    char ib[24] = ""; if (in) { static const char *const IDK[] = { "tmdb_id", "tmdb", NULL }; first_field(in, IDK, ib, sizeof ib); if (!ib[0] && md) first_field(md, IDK, ib, sizeof ib); } int tid = atoi(ib);
    own = js_str(m, "background", ""); int list = tid > 0 && art_tmdb_on() && !strncmp(own, ART_SCHEME, 8) && strchr(own, '|'); if (list) own = strchr(own, '|') + 1; /* (TMDB's number is surer than the name) */
    if (strncmp(own, ART_SCHEME, 8)) { art_url_id('b', sr, nm, y, tid, own, u, sizeof u); if (list) no_file(u); if (u[0]) { cJSON_DeleteItemFromObjectCaseSensitive(m, "background"); add_str(m, "background", u); } }
    own = js_str(m, "poster", ""); if (strncmp(own, ART_SCHEME, 8)) { art_url('p', sr, nm, y, own, u, sizeof u); if (u[0]) { cJSON_DeleteItemFromObjectCaseSensitive(m, "poster"); add_str(m, "poster", u); } } }
  if (kind == K_SERIES) { cJSON *vs = cJSON_AddArrayToObject(m, "videos"); const cJSON *eps = inf ? episode_lists(inf->j) : NULL, *list, *ep; char show[40]; iso_time(946684800, show, sizeof show); { const char *r = js_str(m, "released", NULL); if (r) copy(show, sizeof show, r); }
    if (eps) cJSON_ArrayForEach(list, eps) if (cJSON_IsArray(list)) { int k = 0; cJSON_ArrayForEach(ep, list) { k++; int s = ep_season(list, ep), e = (int)js_numstr(ep, "episode_num", k); const cJSON *ei = js_obj(ep, "info"); char t[300], u[256];
          int dup = 0; const cJSON *x; cJSON_ArrayForEach(x, vs) if ((int)js_num(x, "season", -1) == s && (int)js_num(x, "episode", -1) == e) dup = 1; if (dup) continue; /* (a second copy of an episode is another stream of it) */
          cJSON *v = cJSON_CreateObject(); snprintf(t, sizeof t, "iptvs_%u:%d:%d", n, s, e); cJSON_AddStringToObject(v, "id", t); cJSON_AddNumberToObject(v, "season", s); cJSON_AddNumberToObject(v, "episode", e);
          field(ep, "title", t, sizeof t); ep_title(t, e, u, sizeof u); cJSON_AddStringToObject(v, "title", u);
          static const char *const DT[] = { "releasedate", "release_date", "air_date", "releaseDate", NULL }; char d[48]; first_field(ei, DT, t, 48); if (!iso_date(t, d, sizeof d)) { double ad = num(ep, "added"); if (ad > 0) iso_time((time_t)ad, d, sizeof d); else copy(d, sizeof d, show); } cJSON_AddStringToObject(v, "released", d);
          field(ei, "movie_image", b, sizeof b); char pic[600]; picture(b, pic, sizeof pic); add_str(v, "thumbnail", pic); char pl[700]; static const char *const PL[] = { "plot", "overview", NULL }; first_field(ei, PL, pl, sizeof pl); add_str(v, "overview", pl);
          cJSON_AddItemToArray(vs, v); } } }
  info_release(inf); cJSON_AddNumberToObject(o, "cacheMaxAge", 3600); *status = 200; return finish(o, len);
}
/* "1080p · H264 · AAC · MKV", as far as the panel says */
static void facts(const cJSON *in, const char *ext, char *out, size_t cap) {
  const cJSON *v = js_obj(in, "video"), *au = js_obj(in, "audio"); int h = (int)num(v, "height"), w = (int)num(v, "width"); size_t k = 0; out[0] = 0; char c[32];
  if (h > 0) { int p = w >= 3200 || h >= 1800 ? 2160 : w >= 1800 || h >= 1000 ? 1080 : w >= 1200 || h >= 700 ? 720 : h; k += (size_t)snprintf(out + k, cap - k, "%dp", p); }
  const char *cd[3] = { js_str(v, "codec_name", ""), js_str(au, "codec_name", ""), ext }; for (int i = 0; i < 3; i++) if (cd[i][0] && k + 40 < cap) { copy(c, sizeof c, cd[i]); for (char *q = c; *q; q++) *q = (char)toupper((unsigned char)*q); k += (size_t)snprintf(out + k, cap - k, "%s%s", k ? " \xc2\xb7 " : "", c); }
}
static void add_stream(cJSON *list, const Acct *a, const char *dir, unsigned long id, const char *ext, const char *name, const char *title) {
  char u[400], p[400], url[1400]; esc(a->l.user, u, sizeof u); esc(a->l.pass, p, sizeof p); snprintf(url, sizeof url, "%s/%s/%s/%s/%lu.%s", a->l.server, dir, u, p, id, ext);
  cJSON *s = cJSON_CreateObject(); cJSON_AddStringToObject(s, "name", name); add_str(s, "description", title); cJSON_AddStringToObject(s, "url", url); cJSON_AddItemToArray(list, s);
}
static void good_ext(char *e, const char *def) { for (char *p = e; *p; p++) if (!isalnum((unsigned char)*p)) *p = 0; if (!e[0]) copy(e, 8, def); }
static char *ans_stream(const Acct *a, int kind, const char *id, size_t *len, int *status) {
  unsigned n = (unsigned)strtoul(id + 6, NULL, 10); cJSON *o = cJSON_CreateObject(), *ss = cJSON_AddArrayToObject(o, "streams"); char ext[8] = "", t[200];
  if (kind == K_LIVE) { int hls = !a->formats[0] || strstr(a->formats, "m3u8") != NULL, ts = !a->formats[0] || strstr(a->formats, "ts") != NULL; if (!hls && !ts) hls = 1;
    if (hls) add_stream(ss, a, "live", n, "m3u8", "IPTV\nHLS", "HLS"); if (ts) add_stream(ss, a, "live", n, "ts", "IPTV\nMPEG-TS", "MPEG-TS"); }
  else { Info *inf = info_get(a, kind, n);
    if (kind == K_MOVIE) { const cJSON *md = inf ? js_obj(inf->j, "movie_data") : NULL; field(md, "container_extension", ext, sizeof ext); if (!ext[0]) { cJSON *k = cJSON_CreateObject(); fill_known(k, kind, n); copy(ext, sizeof ext, js_str(k, "iptvExt", "")); cJSON_Delete(k); }
      good_ext(ext, "mp4"); facts(inf ? js_obj(inf->j, "info") : NULL, ext, t, sizeof t); add_stream(ss, a, "movie", n, ext, "IPTV", t); }
    else { int s = -1, e = -1; const char *c = strchr(id, ':'); if (c) sscanf(c, ":%d:%d", &s, &e); if (!inf) { cJSON_Delete(o); *status = 502; return NULL; }
      const cJSON *eps = episode_lists(inf->j), *list, *ep; if (eps) cJSON_ArrayForEach(list, eps) if (cJSON_IsArray(list)) { int k = 0; cJSON_ArrayForEach(ep, list) { k++; if (ep_season(list, ep) != s || (int)js_numstr(ep, "episode_num", k) != e) continue; double eid = num(ep, "id"); if (eid <= 0) continue;
            field(ep, "container_extension", ext, sizeof ext); good_ext(ext, "mp4"); facts(js_obj(ep, "info"), ext, t, sizeof t); add_stream(ss, a, "series", (unsigned long)eid, ext, "IPTV", t); } } }
    info_release(inf); }
  *status = 200; return finish(o, len);
}
/* a few of each kind for the search field, from the lists already in memory or asked for now */
static char *ans_suggest(const char *q, size_t *len, int *status) {
  cJSON *o = cJSON_CreateObject(), *ms = cJSON_AddArrayToObject(o, "metas"); static const int ORDER[NKIND] = { K_MOVIE, K_SERIES, K_LIVE }; int any = 0;
  for (int x = 0; x < NKIND; x++) { List *l = list_get(ORDER[x], -1); if (!l) continue; any = 1; int k = 0;
    for (int want = 3; want >= 1 && k < 4; want--) for (int i = 0; i < l->n && k < 4; i++) if (matches(str(l, l->t[i].name), q) == want) { cJSON_AddItemToArray(ms, tit_json(l, &l->t[i])); k++; }
    list_release(l); }
  *status = any ? 200 : 502; return finish(o, len);
}
char *iptv_answer(const char *url, const char *post, size_t *len, int *status) {
  if (!strcmp(url, IPTV_SCHEME "signin")) { cJSON *j = cJSON_Parse(post ? post : ""); IptvLogin l; int ok = iptv_login_parse(js_str(j, "server", ""), js_str(j, "user", ""), js_str(j, "pass", ""), &l); cJSON_Delete(j); if (!ok) { *status = 400; return NULL; } char *r = signin(&l); *len = strlen(r); *status = 200; return r; }
  Acct a = acct(); *len = 0; *status = 404; if (strncmp(url, IPTV_SCHEME, 7) || !a.on) { *status = a.on ? 404 : 401; return NULL; }
  const char *p = url + 7; size_t kl = strcspn(p, "/"); if (kl != strlen(a.key) || strncmp(p, a.key, kl) || p[kl] != '/') { *status = 410; return NULL; } /* (asked before the account changed) */
  p += kl + 1; char path[1200]; copy(path, sizeof path, p); size_t n = strlen(path); if (n < 6 || strcmp(path + n - 5, ".json")) return NULL; path[n - 5] = 0;
  if (!strcmp(path, "addons")) return ans_addons(&a, len, status);
  char *part[4] = { path, NULL, NULL, NULL }; int k = 1; for (char *c = path; *c && k < 4; c++) if (*c == '/') { *c = 0; part[k++] = c + 1; } if (k < 3) return NULL;
  char type[32], id[160]; unesc(part[1], strlen(part[1]), type, sizeof type); unesc(part[2], strlen(part[2]), id, sizeof id);
  if (!strcmp(part[0], "suggest")) return ans_suggest(id, len, status);
  int kind = -1; for (int i = 0; i < NKIND; i++) if (!strcmp(type, TYPE[i])) kind = i; if (kind < 0) return NULL;
  if (!strcmp(part[0], "catalog")) return ans_catalog(kind, id, part[3] ? part[3] : "", len, status);
  if (strncmp(id, IDP[kind], 6)) return NULL;
  if (!strcmp(part[0], "meta")) return ans_meta(&a, kind, id, len, status);
  if (!strcmp(part[0], "stream")) return ans_stream(&a, kind, id, len, status);
  return NULL;
}
