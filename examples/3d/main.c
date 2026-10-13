/*
** 3D demo — the composition root.
**
** main.c owns: SDL init, the event loop, input -> camera mapping, and the
** module registry g_modules[]. Everything else is a module (see module.h).
**
** Controls:
**   click 3D view (outside the panels) -> enter mouse-look (fly camera)
**   W/A/S/D move        , move mouse = look around
**   ESC                 -> release mouse-look (panels clickable again)
**   close window (X)    -> quit
**
** Build (from project root):
**   python scripts/build.py 3d     (or: build.py all)
*/

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

#include "module.h"
#include "app.h"
#include "camera.h"
#include "eventlog.h"
#include "metrics.h"
#include "renderer.h"
#include "scene.h"
#include "ui.h"
#include "microui.h"

/* ---- module adapters (signature -> App-centric public API) ---------------- */

static int  m_metrics_init(App *a) { (void) a; metrics_init(); return 0; }
static void m_metrics_step(App *a, float dt) { (void) a; metrics_step(dt); }
static void m_metrics_shutdown(App *a) { (void) a; metrics_shutdown(); }

static void m_scene_render(App *a) { scene_render(a); }

static int  m_ui_init(App *a) { ui_init(a); return 0; }
static void m_ui_step(App *a, float dt) { (void) dt; ui_build(a); }
static void m_ui_render(App *a) { ui_draw(a); }

static int  m_renderer_init(App *a) { return renderer_init("microui 3D demo", a->width, a->height); }
static void m_renderer_render(App *a) { (void) a; r_flush(); }
static void m_renderer_shutdown(App *a) { (void) a; renderer_shutdown(); }

/*
** Compose-time registry. Table order == execution order for init/step/render.
** render order matters: scene (3D) -> ui (2D overlay) -> renderer flush.
** Add a module:   create feat.c/.h + add its row here (+ link libs if any).
** Remove a module: delete feat.c/.h + this row (that is the 10-minute story).
*/
const Module g_modules[] = {
  { "metrics",  m_metrics_init,  m_metrics_step,  NULL,             m_metrics_shutdown  },
  { "scene",    NULL,            NULL,            m_scene_render,   NULL                },
  { "ui",       m_ui_init,       m_ui_step,       m_ui_render,      NULL                },
  { "renderer", m_renderer_init, NULL,            m_renderer_render,m_renderer_shutdown },
  { NULL, NULL, NULL, NULL, NULL },
};

static const char button_map[256] = {
  [ SDL_BUTTON_LEFT   & 0xff ] = MU_MOUSE_LEFT,
  [ SDL_BUTTON_RIGHT  & 0xff ] = MU_MOUSE_RIGHT,
  [ SDL_BUTTON_MIDDLE & 0xff ] = MU_MOUSE_MIDDLE,
};

int main(int argc, char **argv) {
  (void) argc; (void) argv;

  App app;
  app.cam = 0;
  app.fly_active = 0;
  app.show_axes = 1;
  app.spin_speed = 45.0f;
  app.angle = 0.0f;
  app.width = 900;
  app.height = 600;
  app.running = 1;
  app.window = NULL;

  if (SDL_Init(SDL_INIT_VIDEO) != 0) { return 1; }
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

  mu_Context *mctx = (mu_Context *) malloc(sizeof(mu_Context));
  if (!mctx) { return 1; }
  mu_init(mctx);
  app.mctx = mctx;

  cam_init();
  evlog_init();

  /* startup: run every module's init (renderer creates the GL context) */
  for (const Module *m = g_modules; m && m->name; m++) {
    if (m->init && m->init(&app) != 0) {
      fprintf(stderr, "module init failed: %s\n", m->name);
      return 1;
    }
  }
  app.window = NULL;   /* renderer holds the window; App does not expose it */

  Uint64 last = SDL_GetTicks64();

  while (app.running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      switch (e.type) {
        case SDL_QUIT:
          app.running = 0;
          break;
        case SDL_KEYDOWN:
          if (e.key.keysym.sym == SDLK_ESCAPE && app.fly_active) {
            app.fly_active = 0;
            SDL_SetRelativeMouseMode(SDL_FALSE);
          }
          break;
        case SDL_MOUSEMOTION:
          if (app.fly_active) {
            float dx = e.motion.xrel, dy = e.motion.yrel;
            /* skip the one big warp spike SDL emits on entering/leaving lock */
            if (dx > -200 && dx < 200 && dy > -200 && dy < 200) {
              cam_fly_look(dx * 0.0025f, dy * 0.0025f);
            }
          } else {
            ui_motion(&app, e.motion.x, e.motion.y);
          }
          break;
        case SDL_MOUSEWHEEL:
          if (!app.fly_active) { ui_scroll(&app, e.wheel.y * -30); }
          break;
        case SDL_MOUSEBUTTONDOWN: {
          int b = button_map[e.button.button & 0xff];
          if (e.button.button == SDL_BUTTON_LEFT && !app.fly_active &&
              !ui_over_point(e.button.x, e.button.y)) {
            app.cam = CAM_FLY_INDEX;
            app.fly_active = 1;
            SDL_SetRelativeMouseMode(SDL_TRUE);
          } else if (b) {
            ui_mouse_down(&app, e.button.x, e.button.y, b);
          }
          break;
        }
        case SDL_MOUSEBUTTONUP: {
          int b = button_map[e.button.button & 0xff];
          if (b && !app.fly_active) { ui_mouse_up(&app, e.button.x, e.button.y, b); }
          break;
        }
        case SDL_WINDOWEVENT:
          if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
            app.width = e.window.data1;
            app.height = e.window.data2;
            renderer_resize(app.width, app.height);
          }
          break;
      }
    }

    Uint64 now = SDL_GetTicks64();
    float dt = (now - last) / 1000.0f;
    last = now;
    if (dt > 0.1f) { dt = 0.1f; }
    app.angle = fmodf(app.angle + app.spin_speed * dt, 360.0f);

    /* free-fly movement (WASD) */
    if (app.fly_active) {
      const Uint8 *ks = SDL_GetKeyboardState(NULL);
      float ms = 4.0f * dt;
      v3 d = cam_fly_dir(), r = cam_fly_right(), eye = cam_fly_eye();
      if (ks[SDL_SCANCODE_W]) { eye = v3add(eye, v3scale(d,  ms)); }
      if (ks[SDL_SCANCODE_S]) { eye = v3add(eye, v3scale(d, -ms)); }
      if (ks[SDL_SCANCODE_A]) { eye = v3add(eye, v3scale(r, -ms)); }
      if (ks[SDL_SCANCODE_D]) { eye = v3add(eye, v3scale(r,  ms)); }
      cam_fly_set_eye(eye);
    }

    /* step then render every module, in registry order */
    for (const Module *m = g_modules; m && m->name; m++) {
      if (m->step) { m->step(&app, dt); }
    }
    glClearColor(0.14f, 0.16f, 0.20f, 1.0f);
    for (const Module *m = g_modules; m && m->name; m++) {
      if (m->render) { m->render(&app); }
    }
    renderer_present();
  }

  if (app.fly_active) { SDL_SetRelativeMouseMode(SDL_FALSE); }
  for (const Module *m = g_modules; m && m->name; m++) {
    if (m->shutdown) { m->shutdown(&app); }
  }
  free(mctx);
  SDL_Quit();
  return 0;
}