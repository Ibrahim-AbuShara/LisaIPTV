/* core/art.c: what is looked up for a provider's title, and the address made of it (nothing is asked over the network) */
#include "core/art.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, n;
const char *store_get(const char *k, const char *d) { (void)k; return d; }
unsigned char *cache_read(const char *k, long a, size_t *l) { (void)k; (void)a; (void)l; return NULL; }
void cache_write(const char *k, const unsigned char *d, size_t l) { (void)k; (void)d; (void)l; }
static char asked[8][700]; static int na; static const char *search; static int down;
unsigned char *net_fetch_sync(const char *u, size_t *l, int *st, int ms) { (void)ms; snprintf(asked[na++ & 7], 700, "%s", u); *st = down ? 0 : 404; *l = 0; if (down) return NULL;
  if (strstr(u, "cinemeta")) { *st = 200; *l = strlen(search); return (unsigned char *)strdup(search); } if (strstr(u, "metahub") || strstr(u, "tmdb") || strstr(u, "own.jpg")) { *st = 200; *l = 2000; return calloc(1, 2000); } return NULL; }
static void q(const char *in, const char *want) { char o[96]; art_query(in, o, sizeof o); n++; if (strcmp(o, want)) { bad++; printf("FAILED \"%s\": \"%s\", not \"%s\"\n", in, o, want); } }
static void f(const char *what, const char *u, const char *want) { size_t l; int st, k; na = 0; free(art_fetch(u, &l, &st, &k)); n++; const char *last = na ? asked[(na - 1) & 7] : ""; if (strcmp(last, want)) { bad++; printf("FAILED %s: %s, not %s\n", what, last, want); } }
int main(void) {
  q("Verity ( 2026 )", "Verity"); q("Mendocino (2026)", "Mendocino"); q("EN - Some Film (2024) [4K]", "Some Film"); q("Haysiyet - الكرامة", "Haysiyet"); q("الارض لك اكسبها - The Floor", "The Floor");
  q("مطبخ المدينة", ""); q("Hamtaro (مدبلج)", "Hamtaro"); q("Roswell, New Mexico", "Roswell, New Mexico"); q("Mission - Impossible", "Mission - Impossible"); q("Dune 1080p WEB-DL", "Dune"); q("Lost S01", "Lost"); q("Güller ve Günahlar - ورود وذنوب (مترجم)", "Güller ve Günahlar"); q("", ""); q("UP", "UP"); q("AR | Movie Name | 4K", "Movie Name"); q("((((", "");
  char u[512], b[40]; art_url('p', 0, "Verity ( 2026 )", 2026, "http://x/own.jpg", u, sizeof u); n++; if (strcmp(u, "hdart://p/m/2026/Verity/|http://x/own.jpg")) { bad++; printf("FAILED url %s\n", u); }
  art_url('p', 0, "مطبخ", 0, "http://x/own.jpg", u, sizeof u); n++; if (strcmp(u, "http://x/own.jpg")) { bad++; printf("FAILED plain %s\n", u); }
  art_url('p', 0, "مطبخ", 0, "http://x/A3HWCWXA1PA94rPFOv4o1rsGuc8_big.jpg", u, sizeof u); f("TMDB's own file", u, "https://image.tmdb.org/t/p/w500/A3HWCWXA1PA94rPFOv4o1rsGuc8.jpg"); (void)b;
  search = "{\"metas\":[{\"imdb_id\":\"tt1\",\"name\":\"Verity\",\"releaseInfo\":\"1990\"},{\"imdb_id\":\"tt2\",\"name\":\"Verity\",\"releaseInfo\":\"2026\"},{\"imdb_id\":\"tt3\",\"name\":\"Verity Two\",\"releaseInfo\":\"2026\"}]}";
  f("by name and year", "hdart://p/m/2026/Verity/|http://x/own.jpg", "https://images.metahub.space/poster/medium/tt2/img"); f("no such year", "hdart://p/m/2005/Verity/|http://x/own.jpg", "http://x/own.jpg"); f("two of a name, no year", "hdart://p/m/0/Verity/|http://x/own.jpg", "http://x/own.jpg"); f("only like it", "hdart://p/m/2026/Verit/|http://x/own.jpg", "http://x/own.jpg");
  art_hd = 1; f("4K", "hdart://p/m/2026/Verity/|http://x/own.jpg", "https://images.metahub.space/poster/big/tt2/img"); f("a logo", "hdart://l/m/2026/Verity/|", "https://images.metahub.space/logo/medium/tt2/img");
  down = 1; size_t l; int st, k; for (int i = 0; i < 4; i++) art_fetch("hdart://p/m/2026/Verity/|http://x/own.jpg", &l, &st, &k); n++; if (k) { bad++; printf("FAILED kept while offline\n"); }
  printf("art: %d checks, %d failed\n", n, bad); return bad != 0; }
