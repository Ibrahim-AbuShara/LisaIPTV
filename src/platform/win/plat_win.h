/* What main.c asks of the Windows platform beyond platform/plat.h. */
#ifndef SB_PLAT_WIN_H
#define SB_PLAT_WIN_H
#include <SDL2/SDL.h>
int  win_gl_load(void);                                  /* the OpenGL calls newer than 1.1; 0 when the driver has none of them */
void win_fit(SDL_Window *w, int *dw, int *dh);           /* the picture is always 16:9: the size to draw at in this window */
int  win_layout_point(float *x, float *y);               /* a point of the window in the app's 1920x1080 layout; 0 outside the picture */
void win_present(SDL_Window *w);                         /* the finished frame, in the middle of a window of another shape; then shown */
void win_shutdown(void);                                 /* before the OpenGL context goes: the player lets go of it */
#endif
