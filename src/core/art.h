/* Sharper artwork for the account's films and series. A provider's own pictures are small (often 200x300), so a title with
   a name that can be looked up gets an "hdart://" picture instead, which the picture workers (ui/img.c) turn into the best
   one there is: the same poster at TMDB when the provider's file carries TMDB's name, else the title's artwork at Metahub,
   found by its name and year in Cinemeta (both as the original app uses them), else the provider's own picture. */
#ifndef SB_ART_H
#define SB_ART_H
#include <stddef.h>
#define ART_SCHEME "hdart://"
extern int art_hd;                       /* the screen has more pixels than 1080p: larger files are asked for */
int art_on(void);                        /* Settings: sharper artwork (on unless switched off) */
/* what: 'p' poster, 'b' backdrop, 'l' title logo. fallback: the provider's own picture, or "". out gets the address to use
   (the fallback itself when nothing better can be looked for) */
void art_url(char what, int series, const char *name, int year, const char *fallback, char *out, size_t cap);
/* a worker's fetch of such an address. *keep 0: what came is a stand-in for now (no answer from a server), not to be kept */
unsigned char *art_fetch(const char *url, size_t *len, int *status, int *keep);
/* (tests) the words of a provider's title that can be looked up, and what two titles are compared by */
void art_query(const char *name, char *out, size_t cap);
void art_norm(const char *name, char *out, size_t cap);
#endif
