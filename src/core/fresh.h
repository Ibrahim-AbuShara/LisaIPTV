/* What is new in the Middle East: recent films and series from TMDB (with the user's key), for the "Latest" rows. The
   provider's own order (when it added a file) says nothing of that; core/iptv.c puts the titles it has in this order. */
#ifndef SB_FRESH_H
#define SB_FRESH_H
#define FRESH_NAMES 4
typedef struct { int id, year, arabic; double score; char name[FRESH_NAMES][72], pics[72]; } Fresh; /* pics: "<backdrop>|<poster>" at TMDB */ /* names: as art_norm writes them ("" none). year 0: any (a series back with a new season) */
/* popular 0: what is new; 1: what is watched there now, of any year. Worker threads. The list, best first (malloc'd), or NULL: no key, or nobody answered. *stamp changes with the list.
   The first call asks TMDB (a few seconds); later ones have the kept list, renewed behind their back after 12 hours */
Fresh *fresh_get(int series, int popular, int *n, unsigned *stamp);
#endif
