/*
** app.h — the only cross-module shared state.
**
** Modules do NOT reach into each other's internals. They may read/write App
** fields (the "public contract") and otherwise keep their own static state.
** Keep this struct small and boring: the more fields here, the more coupling,
** the harder it is to delete a module in 10 minutes.
*/

#ifndef APP_H
#define APP_H

struct mu_Context;   /* microui.h */
struct SDL_Window;   /* SDL2/SDL.h */

typedef struct App {
  struct SDL_Window *window;
  struct mu_Context *mctx;

  int width, height;
  int running;

  /* user-editable scene options (written by ui, read by scene/main) */
  int   cam;           /* 0..3 fixed, 4 = free-fly (CAM_FLY_INDEX) */
  int   fly_active;    /* mouse captured */
  int   show_axes;
  float spin_speed;    /* cube rotation, degrees per second */
  float angle;         /* cube rotation accumulator */
} App;

#endif /* APP_H */