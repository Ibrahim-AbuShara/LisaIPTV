/* Sharper artwork for the account's films and series. A provider's own pictures are small (often 200x300), so a title with
   a name that can be looked up gets an "hdart://" picture instead, which the picture workers (ui/img.c) turn into the best
   one there is: the same poster at TMDB when the provider's file carries TMDB's name, else the title's artwork at Metahub,
   found by its name and year in Cinemeta (both as the original app uses them), else the provider's own picture. With a TMDB
   key (Settings, Keys) TMDB is asked first: it knows Arabic names, and keeps backdrops of up to 3840x2160. */
#ifndef SB_ART_H
#define SB_ART_H
#include "cJSON.h"
#include <stddef.h>
#define ART_SCHEME "hdart://"
extern int art_hd;                       /* the screen has more pixels than 1080p: larger files are asked for */
int art_on(void);                        /* Settings: sharper artwork (on unless switched off) */
/* what: 'p' poster, 'b' backdrop, 'l' title logo. fallback: the provider's own picture, or "". out gets the address to use
   (the fallback itself when nothing better can be looked for) */
void art_url(char what, int series, const char *name, int year, const char *fallback, char *out, size_t cap);
void art_url_id(char what, int series, const char *name, int year, int tmdbId, const char *fallback, char *out, size_t cap); /* the same, the provider having told TMDB's number for the title (0: not) */
int art_known(const char *name, int series); /* something can be looked up for this name */
int art_tmdb_on(void); /* there is a TMDB key */
extern int (*art_tmdb)(const char *path, char *url, size_t ucap, char *hdr, size_t hcap); /* a TMDB call with the user's key (core/tmdb.c tmdb_call_any), 0 without one; set at start */
/* a worker's fetch of such an address. *keep 0: what came is a stand-in for now (no answer from a server), not to be kept */
unsigned char *art_fetch(const char *url, int w, size_t *len, int *status, int *keep); /* w: how wide it is shown (0: not said); a small poster is asked for small */
unsigned char *art_file(const char *url, size_t *len, int *status); /* any picture's file; a server that does not answer is not waited for again and again */
/* a poster whose title has still to be looked up: the provider's own picture, to show meanwhile. NULL: nothing to wait for */
const char *art_standin(const char *url);
/* a title whose TMDB files ("<backdrop>|<poster>") are known already: kept as if it had been looked up */
void art_seed(int series, const char *name, int year, const char *files);
/* a provider's title at IMDb, for its trailers: the words to look for (q) and the address to ask, 0 when it has none (year: what the
   page says, the title's own year put in its place); then its id
   ("tt...", or "") out of the answer */
int art_imdb_ask(const char *name, int series, int *year, char *q, size_t qcap, char *url, size_t ucap);
void art_imdb_in(const cJSON *answer, const char *q, int year, char *out, size_t cap);
/* (tests) the words of a provider's title that can be looked up, and what two titles are compared by */
void art_query(const char *name, char *out, size_t cap);
void art_query_ar(const char *name, int series, char *out, size_t cap, int *later);
void art_norm(const char *name, char *out, size_t cap);
#endif
