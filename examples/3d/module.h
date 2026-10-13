/*
** module.h — the compose-time module registry.
**
** This is what makes the "add a module ~2 days / remove a module ~10 minutes"
** principle concrete. A module is ONE file (or one small file pair) that:
**   * keeps all of its own mutable state in static variables inside its .c,
**   * shares cross-module data only through the App struct (see app.h),
**   * exposes an entry in the g_modules[] table in main.c.
**
** To ADD a feature module:    create feat.c/.h, add its { } row to g_modules[].
** To REMOVE a feature module: delete feat.c/.h + its row (+ its link libs).
** No other file needs to change — that is the whole point.
*/

#ifndef MODULE_H
#define MODULE_H

typedef struct App App;

typedef struct Module {
  const char *name;
  int  (*init)(App *app);          /* 0 = ok, non-zero = abort startup */
  void (*step)(App *app, float dt);   /* per-frame update, pre-render       */
  void (*render)(App *app);           /* per-frame draw (table order == z)  */
  void (*shutdown)(App *app);
} Module;

/* NULL-terminated. Defined in main.c; table order is execution order for
** init / step / render (render order matters: 3D scene before 2D overlay). */
extern const Module g_modules[];

#endif /* MODULE_H */