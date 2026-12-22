/* core/art.c: what is looked up for a provider's title, and the address made of it (nothing is asked over the network) */
#include "core/art.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, n;
const char *store_get(const char *k, const char *d) { (void)k; return d; }
unsigned char *cache_read(const char *k, long a, size_t *l) { (void)a; extern char ck[800], cv_[200]; if (!ck[0] || strcmp(k, ck)) return NULL; *l = strlen(cv_); return (unsigned char *)strdup(cv_); }
char ck[800], cv_[200]; static int keepIt; void cache_write(const char *k, const unsigned char *d, size_t l) { if (keepIt) { snprintf(ck, sizeof ck, "%s", k); snprintf(cv_, sizeof cv_, "%.*s", (int)l, (const char *)d); } }
static char asked[8][700]; static int na, gone; static const char *search; static int down;
unsigned char *net_fetch_sync(const char *u, size_t *l, int *st, int ms) { (void)ms; snprintf(asked[na++ & 7], 700, "%s", u); *st = down ? 0 : 404; *l = 0; if (down) return NULL;
  if (strstr(u, "gone.example")) { gone++; *st = 0; return NULL; }
  if (strstr(u, "cinemeta")) { *st = 200; *l = strlen(search); return (unsigned char *)strdup(search); } if (strstr(u, "metahub") || strstr(u, "tmdb") || strstr(u, "own.jpg")) { *st = 200; *l = 2000; return calloc(1, 2000); } return NULL; }
static const char *tm; static char tmAsked[700];
unsigned char *net_fetch_sync_hdr(const char *u, const char *h, size_t *l, int *st, int ms) { (void)h; (void)ms; snprintf(tmAsked, sizeof tmAsked, "%s", u); *st = down ? 0 : strstr(u, "/movie/404") ? 404 : 200; if (*st != 200) return NULL; *l = strlen(tm); return (unsigned char *)strdup(tm); }
static int call(const char *path, char *u, size_t uc, char *h, size_t hc) { snprintf(u, uc, "http://api%s", path); snprintf(h, hc, "K: test"); return 1; }
static void a(const char *in, int series, const char *want, int wl) { char o[96]; int l; art_query_ar(in, series, o, sizeof o, &l); n++; if (strcmp(o, want) || l != wl) { bad++; printf("FAILED ar \"%s\": \"%s\" (%d), not \"%s\"\n", in, o, l, want); } }
static void q(const char *in, const char *want) { char o[96]; art_query(in, o, sizeof o); n++; if (strcmp(o, want)) { bad++; printf("FAILED \"%s\": \"%s\", not \"%s\"\n", in, o, want); } }
static void f(const char *what, const char *u, const char *want) { size_t l; int st, k; na = 0; free(art_fetch(u, 0, &l, &st, &k)); n++; const char *last = na ? asked[(na - 1) & 7] : ""; if (strcmp(last, want)) { bad++; printf("FAILED %s: %s, not %s\n", what, last, want); } }
int main(void) {
  q("Verity ( 2026 )", "Verity"); q("Mendocino (2026)", "Mendocino"); q("EN - Some Film (2024) [4K]", "Some Film"); q("Haysiyet - الكرامة", "Haysiyet"); q("الارض لك اكسبها - The Floor", "The Floor");
  q("مطبخ المدينة", ""); q("Hamtaro (مدبلج)", "Hamtaro"); q("Roswell, New Mexico", "Roswell, New Mexico"); q("Mission - Impossible", "Mission - Impossible"); q("Dune 1080p WEB-DL", "Dune"); q("Lost S01", "Lost"); q("Güller ve Günahlar - ورود وذنوب (مترجم)", "Güller ve Günahlar"); q("", ""); q("UP", "UP"); q("AR | Movie Name | 4K", "Movie Name"); q("((((", "");
  char u[512], b[40]; art_url('p', 0, "Verity ( 2026 )", 2026, "http://x/own.jpg", u, sizeof u); n++; if (strcmp(u, "hdart://p/m/2026/Verity/|http://x/own.jpg")) { bad++; printf("FAILED url %s\n", u); }
  art_url('p', 0, "مطبخ", 0, "http://x/own.jpg", u, sizeof u); n++; if (strcmp(u, "http://x/own.jpg")) { bad++; printf("FAILED plain %s\n", u); }
  art_url('p', 0, "مطبخ", 0, "http://x/A3HWCWXA1PA94rPFOv4o1rsGuc8_big.jpg", u, sizeof u); f("TMDB's own file", u, "https://image.tmdb.org/t/p/w500/A3HWCWXA1PA94rPFOv4o1rsGuc8.jpg"); (void)b;
  search = "{\"metas\":[{\"imdb_id\":\"tt1\",\"name\":\"Verity\",\"releaseInfo\":\"1990\"},{\"imdb_id\":\"tt2\",\"name\":\"Verity\",\"releaseInfo\":\"2026\"},{\"imdb_id\":\"tt3\",\"name\":\"Verity Two\",\"releaseInfo\":\"2026\"}]}";
  f("by name and year", "hdart://p/m/2026/Verity/|http://x/own.jpg", "https://images.metahub.space/poster/medium/tt2/img"); f("no such year", "hdart://p/m/2005/Verity/|http://x/own.jpg", "http://x/own.jpg"); f("two of a name, no year", "hdart://p/m/0/Verity/|http://x/own.jpg", "http://x/own.jpg"); f("only like it", "hdart://p/m/2026/Verit/|http://x/own.jpg", "http://x/own.jpg");
  art_hd = 1; f("4K", "hdart://p/m/2026/Verity/|http://x/own.jpg", "https://images.metahub.space/poster/big/tt2/img"); f("a logo", "hdart://l/m/2026/Verity/|", "https://images.metahub.space/logo/medium/tt2/img");
  a("مطبخ المدينة", 1, "مطبخ المدينة", 0); a("مسلسل المداح ج4 (مترجم)", 1, "المداح", 1); a("المداح : أسطورة النهاية", 1, "المداح: أسطورة النهاية", 0); a("شباب البومب 3 ( 2026 )", 0, "شباب البومب 3", 0); a("شباب البومب 3", 1, "شباب البومب", 1);
  a("الليوان 2026", 1, "الليوان", 0); a("Güller ve Günahlar - ورود وذنوب (مترجم)", 1, "ورود وذنوب", 0); a("The Florists بائعة الزهور مترجم", 1, "بائعة الزهور", 0); a("رمضان كريم الموسم الثاني", 1, "رمضان كريم", 1); a("ولنا في الخيال حب (2025) 4K", 0, "ولنا في الخيال حب", 0); a("ولاد رزق ج3", 0, "ولاد رزق 3", 0); a("برنامج", 1, "برنامج", 0); a("Dark", 1, "", 0); a("", 0, "", 0); a("مسلسل", 0, "مسلسل", 0);
  { char x[96], y[96]; art_norm("الفيل الأزرق", x, sizeof x); art_norm("الفِيل الازرق", y, sizeof y); n++; if (strcmp(x, y) || !x[0]) { bad++; printf("FAILED one spelling\n"); } art_norm("القاهرة", x, sizeof x); art_norm("القاهره", y, sizeof y); n++; if (strcmp(x, y)) { bad++; printf("FAILED spelling of ة\n"); } }
  #define BIG "https://image.tmdb.org/t/p/original/"
  #define OWN "http://x/own.jpg"
  art_tmdb = call; char w[600]; art_url('b', 0, "الشاطر (2025)", 2025, OWN, w, sizeof w); n++; if (strcmp(w, "hdart://b/m/2025/~الشاطر~/|" OWN)) { bad++; printf("FAILED ar url %s\n", w); }
  tm = "{\"results\":[{\"title\":\"الشاطر حسن\",\"release_date\":\"2025-01-01\",\"backdrop_path\":\"/no.jpg\"},{\"title\":\"x\",\"original_title\":\"الشاطر\",\"original_language\":\"ar\",\"release_date\":\"2025-07-16\",\"backdrop_path\":\"/yes.jpg\",\"poster_path\":\"/po.jpg\"},{\"title\":\"الشاطر\",\"original_language\":\"tr\",\"release_date\":\"1990-07-16\",\"backdrop_path\":\"/old.jpg\"}]}";
  f("an Arabic film's backdrop", w, BIG "yes.jpg"); n++; if (!strstr(tmAsked, "query=%D8%A7%D9%84%D8%B4%D8%A7%D8%B7%D8%B1&") || !strstr(tmAsked, "language=ar")) { bad++; printf("FAILED asked %s\n", tmAsked); }
  f("its poster", "hdart://p/m/2025/~الشاطر~/|" OWN, "https://image.tmdb.org/t/p/w780/po.jpg"); f("another year", "hdart://b/m/2010/~الشاطر~/|" OWN, OWN); f("no year: the Arabic one", "hdart://b/m/0/~الشاطر~/|" OWN, BIG "yes.jpg"); f("not nearly the name", "hdart://b/m/2025/~الشا~/|" OWN, OWN);
  art_hd = 0; f("on a 1080p screen", w, "https://image.tmdb.org/t/p/w1920_and_h1080_multi_faces/yes.jpg"); art_hd = 1;
  tm = "{\"results\":[{\"name\":\"المداح\",\"original_language\":\"ar\",\"first_air_date\":\"2021-04-13\",\"backdrop_path\":null,\"poster_path\":\"/po.jpg\"}]}"; f("a later season, only a poster there", "hdart://b/s/2026/~المداح%20%3A%20أسطورة~/|" OWN, BIG "po.jpg"); f("a series of another year", "hdart://b/s/2026/~المداح~/|" OWN, OWN);
  tm = "{\"results\":[{\"title\":\"حب\",\"original_language\":\"ar\",\"backdrop_path\":\"/a.jpg\"},{\"title\":\"حب\",\"original_language\":\"ar\",\"backdrop_path\":\"/b.jpg\"}]}"; f("two of a name, no year", "hdart://b/m/0/~حب~/|" OWN, OWN);
  tm = "{\"backdrop_path\":\"/id.jpg\"}"; art_url_id('b', 0, "Verity", 2026, 77, OWN, w, sizeof w); f("by TMDB's number", w, BIG "id.jpg"); n++; if (!strstr(tmAsked, "/movie/77?")) { bad++; printf("FAILED asked %s\n", tmAsked); }
  tm = "{\"results\":[]}"; f("TMDB without it, Cinemeta with it", "hdart://b/m/2026/Verity~~/|" OWN, "https://images.metahub.space/background/medium/tt2/img");
  art_url('l', 0, "Verity", 2026, "", w, sizeof w); n++; if (strcmp(w, "hdart://l/m/2026/Verity/|")) { bad++; printf("FAILED logo url %s\n", w); }
  /* the quick picture, and titles whose files are known already */
  #define OK(c, m) { n++; if (!(c)) { bad++; printf("FAILED %s\n", m); } }
  art_url('p', 0, "الشاطر (2025)", 2025, OWN, w, sizeof w); const char *qs = art_standin(w); OK(qs && !strcmp(qs, OWN), "the provider's own meanwhile");
  keepIt = 1; art_seed(0, "الشاطر (2025)", 2025, "bd.jpg|kn.jpg"); keepIt = 0; OK(ck[0], "a known title kept"); OK(!art_standin(w), "known: no picture meanwhile"); tmAsked[0] = 0; f("known: its poster", w, "https://image.tmdb.org/t/p/w780/kn.jpg"); OK(!tmAsked[0], "known: nothing searched");
  { size_t l2; int s2, k2; na = 0; free(art_fetch(w, 326, &l2, &s2, &k2)); OK(!strcmp(asked[0], "https://image.tmdb.org/t/p/w342/kn.jpg"), "a card's size"); }
  art_url('b', 0, "الشاطر (2025)", 2025, OWN, w, sizeof w); f("known: its backdrop", w, BIG "bd.jpg"); OK(!art_standin(w), "a backdrop: none meanwhile"); ck[0] = 0;
  { size_t l3; int s3; free(art_file("http://x/own.jpg", &l3, &s3)); art_file("http://gone.example/1.jpg", &l3, &s3); art_file("http://gone.example/2.jpg", &l3, &s3); OK(gone == 1, "a server gone: asked once"); unsigned char *d3 = art_file("http://x/own.jpg", &l3, &s3); OK(d3, "the others go on"); free(d3); }
  { char q2[96], u2[300], id2[16]; int y2 = 2025; OK(art_imdb_ask("EN - Verity ( 2026 ) [4K]", 0, &y2, q2, sizeof q2, u2, sizeof u2) && !strcmp(u2, "https://v3-cinemeta.strem.io/catalog/movie/top/search=Verity.json"), "asked for its IMDb id"); OK(y2 == 2026, "the title's own year");
    y2 = 0; OK(art_imdb_ask("The Watcher 2026", 0, &y2, q2, sizeof q2, u2, sizeof u2) && !strcmp(q2, "The Watcher") && y2 == 2026, "a year at the end"); y2 = 2020; OK(art_imdb_ask("Wonder Woman 1984", 0, &y2, q2, sizeof q2, u2, sizeof u2) && !strcmp(q2, "Wonder Woman 1984") && y2 == 2020, "a number that is no year"); y2 = 0; OK(art_imdb_ask("1984", 0, &y2, q2, sizeof q2, u2, sizeof u2) && !strcmp(q2, "1984") && !y2, "a title that is a year");
    snprintf(q2, sizeof q2, "Verity"); cJSON *j2 = cJSON_Parse(search);
    art_imdb_in(j2, q2, 2026, id2, sizeof id2); OK(!strcmp(id2, "tt2"), "its IMDb id"); art_imdb_in(j2, q2, 0, id2, sizeof id2); OK(!id2[0], "two of a name: none"); OK(!art_imdb_ask("مطبخ المدينة", 1, &y2, q2, sizeof q2, u2, sizeof u2), "no Latin name: not asked"); cJSON_Delete(j2); }
  down = 1; size_t l; int st, k; for (int i = 0; i < 4; i++) art_fetch("hdart://p/m/2026/Verity/|http://x/own.jpg", 0, &l, &st, &k); n++; if (k) { bad++; printf("FAILED kept while offline\n"); }
  printf("art: %d checks, %d failed\n", n, bad); return bad != 0; }
