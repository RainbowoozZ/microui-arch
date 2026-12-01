/*
** QCustomPlot-style demo shell for the mu_plot module.
**
** SDL2/OpenGL frontend: initializes the window and microui, forwards the
** standard input events (the same pattern as microui/demo/main.c) and
** renders the command stream. All demo content lives in demos.c.
**
** Run:  ./bin/qcp_demo.exe [--frames N]   (render N frames, then exit 0)
*/

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "renderer.h"
#include "microui.h"
#include "demos.h"
#include "sys_mon.h" /* mu_plot add */

#define WIDTH  800
#define HEIGHT 600


/* SDL button -> microui mouse bit; pattern copied from microui/demo/main.c */
static const char button_map[256] = {
  [ SDL_BUTTON_LEFT   & 0xff ] =  MU_MOUSE_LEFT,
  [ SDL_BUTTON_RIGHT  & 0xff ] =  MU_MOUSE_RIGHT,
  [ SDL_BUTTON_MIDDLE & 0xff ] =  MU_MOUSE_MIDDLE,
};

/* SDL key -> microui modifier bit; pattern copied from microui/demo/main.c */
static const char key_map[256] = {
  [ SDLK_LSHIFT       & 0xff ] = MU_KEY_SHIFT,
  [ SDLK_RSHIFT       & 0xff ] = MU_KEY_SHIFT,
  [ SDLK_LCTRL        & 0xff ] = MU_KEY_CTRL,
  [ SDLK_RCTRL        & 0xff ] = MU_KEY_CTRL,
  [ SDLK_LALT         & 0xff ] = MU_KEY_ALT,
  [ SDLK_RALT         & 0xff ] = MU_KEY_ALT,
  [ SDLK_RETURN       & 0xff ] = MU_KEY_RETURN,
  [ SDLK_BACKSPACE    & 0xff ] = MU_KEY_BACKSPACE,
};


/* font metrics callbacks; pattern copied from microui/demo/main.c */
static int text_width(mu_Font font, const char *str, int len) {
  (void) font;
  if (len == -1) { len = strlen(str); }
  return r_get_text_width(str, len);
}


static int text_height(mu_Font font) {
  (void) font;
  return r_get_text_height();
}


static void process_frame(mu_Context *ctx) {
  mu_begin(ctx);
  qcp_demo_ui(ctx);
  mu_end(ctx);
}


/* mu_plot add: meter fill colour by load fraction */
static mu_Color load_color(float frac) {
  if (frac < 0.60f) { return mu_color(80, 200, 120, 255); }
  if (frac < 0.85f) { return mu_color(240, 200, 80, 255); }
  return mu_color(240, 90, 90, 255);
}


/* mu_plot add: label + 1 px framed bar + percentage (+ optional value text);
** advances *x past everything drawn, so layout flows left to right naturally */
static void draw_meter(int *x, int y, const char *label, float frac,
                       const char *value) {
  const int bar_w = 60;
  const mu_Color text_color = { 210, 214, 220, 255 };
  const mu_Color dim_color  = { 150, 156, 166, 255 };
  mu_Rect frame, fill;
  char pct[16];

  if (frac < 0.0f) { frac = 0.0f; }
  if (frac > 1.0f) { frac = 1.0f; }
  snprintf(pct, sizeof(pct), "%.0f%%", frac * 100.0f);

  r_draw_text(label, mu_vec2(*x, y + 2), text_color);
  *x += r_get_text_width(label, -1) + 6;

  frame = mu_rect(*x, y + 6, bar_w, 8);
  r_draw_rect(frame, mu_color(70, 75, 85, 255));      /* 1 px frame */
  fill = mu_rect(frame.x + 1, frame.y + 1,
                 (int) ((frame.w - 2) * frac), frame.h - 2);
  if (fill.w > 0) { r_draw_rect(fill, load_color(frac)); }
  *x += bar_w + 6;

  r_draw_text(pct, mu_vec2(*x, y + 2), text_color);
  *x += r_get_text_width(pct, -1);

  if (value) {
    *x += 6;
    r_draw_text(value, mu_vec2(*x, y + 2), dim_color);
    *x += r_get_text_width(value, -1);
  }
  *x += 14;                                           /* gap to next meter */
}


/* mu_plot add: full-width system resource bar at the bottom of the viewport.
** Drawn after the command stream; the microui window ends at y=570, so this
** 20 px strip at y=580 never overlaps it. */
static void draw_resource_bar(void) {
  const int y = 580;
  const int bar_h = 20;
  const mu_Color text_color = { 210, 214, 220, 255 };
  unsigned long long ram_total, ram_avail, ram_used;
  float ram_frac = 0.0f;
  char buf[48];
  int x = 8;

  r_draw_rect(mu_rect(0, y, WIDTH, bar_h), mu_color(23, 27, 34, 235));

  snprintf(buf, sizeof(buf), "FPS %3.0f", sys_mon_fps());
  r_draw_text(buf, mu_vec2(x, y + 2), text_color);
  x += r_get_text_width(buf, -1) + 16;

  draw_meter(&x, y, "CPU", sys_mon_cpu() / 100.0f, NULL);

  ram_total = sys_mon_ram_total();
  ram_avail = sys_mon_ram_avail();
  ram_used = ram_total > ram_avail ? ram_total - ram_avail : 0;
  if (ram_total) { ram_frac = (float) ram_used / (float) ram_total; }
  snprintf(buf, sizeof(buf), "%.1f/%.1f GB",
           (double) ram_used / (1024.0 * 1024.0 * 1024.0),
           (double) ram_total / (1024.0 * 1024.0 * 1024.0));
  draw_meter(&x, y, "RAM", ram_frac, buf);

  snprintf(buf, sizeof(buf), "prog %.0f MB",
           (double) sys_mon_prog_ws() / (1024.0 * 1024.0));
  r_draw_text(buf, mu_vec2(x, y + 2), text_color);
  x += r_get_text_width(buf, -1) + 16;

  if (sys_mon_gpu_ok()) {
    draw_meter(&x, y, "GPU", sys_mon_gpu() / 100.0f, NULL);
  } else {
    r_draw_text("GPU N/A", mu_vec2(x, y + 2), text_color);
    x += r_get_text_width("GPU N/A", -1) + 14;
  }

  /* The row is laid out with measured text widths; at the default font it
  ** uses roughly 650 of the 800 px, leaving a comfortable trailing margin. */
}


static void render(mu_Context *ctx) {
  mu_Command *cmd = NULL;

  /* the renderer never resets glScissor, so start every frame unclipped;
  ** otherwise a leftover plot clip would corrupt the clear */
  r_set_clip_rect(mu_rect(0, 0, WIDTH, HEIGHT));
  r_clear(mu_color(36, 40, 46, 255));

  while (mu_next_command(ctx, &cmd)) {
    switch (cmd->type) {
      case MU_COMMAND_TEXT:
        r_draw_text(cmd->text.str, cmd->text.pos, cmd->text.color);
        break;
      case MU_COMMAND_RECT:
        r_draw_rect(cmd->rect.rect, cmd->rect.color);
        break;
      case MU_COMMAND_ICON:
        r_draw_icon(cmd->icon.id, cmd->icon.rect, cmd->icon.color);
        break;
      case MU_COMMAND_CLIP:
        r_set_clip_rect(cmd->clip.rect);
        break;
      case MU_COMMAND_LINE:
        r_draw_line(cmd->line.points, cmd->line.count, cmd->line.color);
        break;
      case MU_COMMAND_TRIANGLES:
        r_draw_triangles(cmd->triangles.points, cmd->triangles.count,
                         cmd->triangles.color);
        break;
      case MU_COMMAND_TEXTROT:
        r_draw_text_rot(cmd->textrot.str, cmd->textrot.pos,
                        cmd->textrot.rot, cmd->textrot.color);
        break;
      case MU_COMMAND_JUMP:
        break; /* mu_next_command never delivers JUMP */
    }
  }

  /* mu_plot add: bottom resource strip, unclipped over the whole viewport */
  r_set_clip_rect(mu_rect(0, 0, WIDTH, HEIGHT));
  draw_resource_bar();

  r_present();
}


int main(int argc, char **argv) {
  mu_Context *ctx;
  long max_frames = 0; /* 0 = run until the window is closed */
  long frame_no = 0;
  int running = 1;
  int i;
  Uint32 last_ticks;  /* mu_plot add: per-frame dt source */
  float dt;           /* mu_plot add */

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
      max_frames = strtol(argv[++i], NULL, 10);
    }
  }

  /* init SDL and renderer (pattern copied from microui/demo/main.c) */
  SDL_Init(SDL_INIT_EVERYTHING);
  r_init();
  sys_mon_init();          /* mu_plot add */
  last_ticks = SDL_GetTicks(); /* mu_plot add */

  /* init microui */
  ctx = malloc(sizeof(mu_Context));
  mu_init(ctx);
  ctx->text_width = text_width;
  ctx->text_height = text_height;

  while (running) {
    SDL_Event e;

    while (SDL_PollEvent(&e)) {
      switch (e.type) {
        case SDL_QUIT: running = 0; break;
        case SDL_MOUSEMOTION: mu_input_mousemove(ctx, e.motion.x, e.motion.y); break;
        case SDL_MOUSEWHEEL: mu_input_scroll(ctx, 0, e.wheel.y * -30); break;
        case SDL_TEXTINPUT: mu_input_text(ctx, e.text.text); break;

        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
          int b = button_map[e.button.button & 0xff];
          if (b && e.type == SDL_MOUSEBUTTONDOWN) { mu_input_mousedown(ctx, e.button.x, e.button.y, b); }
          if (b && e.type ==   SDL_MOUSEBUTTONUP) { mu_input_mouseup(ctx, e.button.x, e.button.y, b);   }
          break;
        }

        case SDL_KEYDOWN:
        case SDL_KEYUP: {
          int c = key_map[e.key.keysym.sym & 0xff];
          if (c && e.type == SDL_KEYDOWN) { mu_input_keydown(ctx, c); }
          if (c && e.type ==   SDL_KEYUP) { mu_input_keyup(ctx, c);   }
          break;
        }
      }
    }
    if (!running) { break; }

    /* mu_plot add: seconds since the previous frame (first frame is near 0,
    ** which the sampler ignores); feeds the FPS smoothing. */
    {
      Uint32 now_ticks = SDL_GetTicks();
      dt = (float) (now_ticks - last_ticks) / 1000.0f;
      last_ticks = now_ticks;
    }
    sys_mon_step(dt);

    process_frame(ctx);
    frame_no++;
    render(ctx);

    if (max_frames > 0 && frame_no >= max_frames) { running = 0; }
  }

  free(ctx);
  sys_mon_shutdown();      /* mu_plot add */
  SDL_Quit();
  return 0;
}