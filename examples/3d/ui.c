#include "ui.h"
#include "app.h"
#include "camera.h"
#include "eventlog.h"
#include "metrics.h"
#include "renderer.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "microui.h"

#define STATUS_BAR_H 26

static mu_Rect s_ui_rect     = { 10,  10, 260, 360 };
static mu_Rect s_events_rect = { 280, 10, 340, 300 };

/* last-logged values, to emit one event per transition */
static int   s_last_cam = 0, s_last_fly = 0, s_last_axes = 1;
static float s_last_speed = 45.0f;
static Uint64 s_start = 0;

static double now_sec(void) { return (SDL_GetTicks64() - s_start) / 1000.0; }

static int text_width(mu_Font font, const char *s, int len) {
  (void) font; if (len == -1) { len = (int) strlen(s); }
  return r_text_width(s, len);
}
static int text_height(mu_Font font) { (void) font; return r_text_height(); }

void ui_init(App *app) {
  app->mctx->text_width = text_width;
  app->mctx->text_height = text_height;
  s_start = SDL_GetTicks64();
  evlog_push_at(0.0, "started (modular, fixed-function GL)");
  evlog_push_at(0.0, "camera -> %s", cam_name(app->cam));
}

/* ---- panels --------------------------------------------------------------- */

static void panel_camera(App *app) {
  mu_Context *ctx = app->mctx;
  char buf[128];
  if (mu_begin_window(ctx, "3D Camera", s_ui_rect)) {
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "Camera:");
    for (int i = 0; i < cam_count(); i++) {
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      if (mu_button(ctx, cam_name(i))) { app->cam = i; }
    }

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "Spin speed (deg/s):");
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_slider(ctx, &app->spin_speed, 0, 200);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_checkbox(ctx, "Show axes", &app->show_axes);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    sprintf(buf, "Cam: %s%s", cam_name(app->cam),
            (app->cam == CAM_FLY_INDEX && app->fly_active) ? " (locked)" : "");
    mu_label(ctx, buf);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "Click 3D view: mouse-look");
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "WASD move, ESC release");
    mu_end_window(ctx);
  }
}

static void panel_events(App *app) {
  mu_Context *ctx = app->mctx;
  if (mu_begin_window(ctx, "Event log", s_events_rect)) {
    int lines = 12;
    for (int n = 0; n < lines; n++) {
      int k = evlog_size() - lines + n;
      if (k < 0) { continue; }
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      mu_label(ctx, evlog_get_recent(k));
    }
    mu_end_window(ctx);
  }
}

static void detect_events(App *app) {
  if (app->cam != s_last_cam) {
    s_last_cam = app->cam;
    evlog_push_at(now_sec(), "camera -> %s", cam_name(app->cam));
  }
  if (app->fly_active != s_last_fly) {
    s_last_fly = app->fly_active;
    evlog_push_at(now_sec(), "mouse-look %s", app->fly_active ? "ON" : "OFF");
  }
  if (app->show_axes != s_last_axes) {
    s_last_axes = app->show_axes;
    evlog_push_at(now_sec(), "axes %s", app->show_axes ? "ON" : "OFF");
  }
  if (fabsf(app->spin_speed - s_last_speed) >= 10.0f) {
    s_last_speed = app->spin_speed;
    evlog_push_at(now_sec(), "spin -> %.0f deg/s", app->spin_speed);
  }
}

void ui_build(App *app) {
  mu_Context *ctx = app->mctx;
  mu_begin(ctx);
  panel_camera(app);
  panel_events(app);
  mu_end(ctx);
  detect_events(app);
}

/* ---- status bar ----------------------------------------------------------- */

static const mu_Color C_BG = { 23, 27, 34, 235 };
static const mu_Color C_FG = { 225, 230, 240, 255 };

static void draw_status_bar(void) {
  int w = renderer_width(), h = renderer_height();
  int y = h - STATUS_BAR_H;
  r_draw_rect(mu_rect(0, y, w, STATUS_BAR_H), C_BG);

  char gpu[16];
  if (metrics_gpu_ok()) { snprintf(gpu, sizeof(gpu), "%.0f%%", metrics_gpu()); }
  else                  { snprintf(gpu, sizeof(gpu), "N/A"); }

  char line[512];
  snprintf(line, sizeof(line),
      "FPS %3.0f   |   CPU %3.0f%%   |   RAM total %.1f GB   |   prog %.1f MB   |   GPU %s",
      metrics_fps(), metrics_cpu(),
      (double) metrics_ram_total() / (1024.0 * 1024.0 * 1024.0),
      (double) metrics_prog_ws() / (1024.0 * 1024.0),
      gpu);
  r_draw_text(line, (mu_Vec2) { 8, y + (STATUS_BAR_H - 18) / 2 }, C_FG);
}

void ui_draw(App *app) {
  mu_Command *cmd = NULL;
  while (mu_next_command(app->mctx, &cmd)) {
    switch (cmd->type) {
      case MU_COMMAND_TEXT: r_draw_text(cmd->text.str, cmd->text.pos, cmd->text.color); break;
      case MU_COMMAND_RECT: r_draw_rect(cmd->rect.rect, cmd->rect.color); break;
      case MU_COMMAND_ICON: r_draw_icon(cmd->icon.id, cmd->icon.rect, cmd->icon.color); break;
      case MU_COMMAND_CLIP: r_set_clip_rect(cmd->clip.rect); break;
    }
  }
  /* status bar in its own full-screen clip, drawn last */
  r_set_clip_rect(mu_rect(0, 0, renderer_width(), renderer_height()));
  draw_status_bar();
}

/* ---- input routing -------------------------------------------------------- */

static int in_rect(int x, int y, mu_Rect r) {
  return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}
int ui_over_point(int x, int y) {
  if (in_rect(x, y, s_ui_rect))     { return 1; }
  if (in_rect(x, y, s_events_rect)) { return 1; }
  if (y >= renderer_height() - STATUS_BAR_H) { return 1; }
  return 0;
}
void ui_motion(App *app, int x, int y) {
  mu_input_mousemove(app->mctx, x, y);
}
void ui_scroll(App *app, int dy) {
  mu_input_scroll(app->mctx, 0, dy);
}
void ui_mouse_down(App *app, int x, int y, int mu_button) {
  mu_input_mousedown(app->mctx, x, y, mu_button);
}
void ui_mouse_up(App *app, int x, int y, int mu_button) {
  mu_input_mouseup(app->mctx, x, y, mu_button);
}