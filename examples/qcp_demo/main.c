/*
** mu_plot M1 smoke application.
**
** Minimal SDL2/OpenGL frontend used to prove the three new microui plot
** commands (LINE, TRIANGLES, TEXTROT) work end to end: it draws one sine
** polyline, one flat-filled quad emitted as two triangles and one
** quarter-turned label inside a single window. The full QCustomPlot-style
** demo shell and its eight tabs are added in milestone M2.
**
** Run:  ./bin/qcp_demo.exe [--frames N]     (render N frames, then exit)
*/

#include <SDL2/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "renderer.h"
#include "microui.h"
#include "mu_plot.h" /* API placeholder, populated in M2 */

#define WIDTH  800
#define HEIGHT 600


/* SDL button -> microui mouse bit; pattern copied from microui/demo/main.c */
static const char button_map[256] = {
  [ SDL_BUTTON_LEFT   & 0xff ] =  MU_MOUSE_LEFT,
  [ SDL_BUTTON_RIGHT  & 0xff ] =  MU_MOUSE_RIGHT,
  [ SDL_BUTTON_MIDDLE & 0xff ] =  MU_MOUSE_MIDDLE,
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
  if (mu_begin_window(ctx, "mu_plot M1 smoke", mu_rect(10, 10, 780, 560))) {
    mu_Rect area = mu_get_current_container(ctx)->body;
    mu_Vec2 pts[100];
    int i;

    /* 100-point sine polyline across the window body */
    for (i = 0; i < 100; i++) {
      int x = area.x + (area.w - 1) * i / 99;
      int y = area.y + area.h / 2
            - (int) (sin(i * 0.25) * (area.h / 3.0));
      pts[i] = mu_vec2(x, y);
    }
    mu_draw_line(ctx, pts, 100, mu_color(40, 90, 200, 255));

    /* one flat-filled quad, emitted as two triangles */
    {
      int x = area.x + 40;
      int y = area.y + 40;
      mu_Vec2 tris[6] = {
        { x, y }, { x + 120, y }, { x, y + 80 },
        { x + 120, y }, { x + 120, y + 80 }, { x, y + 80 }
      };
      mu_draw_triangles(ctx, tris, 6, mu_color(60, 160, 80, 160));
    }

    /* rotated label: one quarter turn clockwise, reads bottom-to-top */
    mu_draw_text_rot(ctx, NULL, "MU PLOT", -1,
      mu_vec2(area.x + area.w - 30, area.y + area.h - 30),
      mu_color(220, 60, 60, 255), 3);

    mu_end_window(ctx);
  }
  mu_end(ctx);
}


static void render(mu_Context *ctx) {
  mu_Command *cmd = NULL;

  /* the renderer never resets glScissor, so start every frame unclipped */
  r_set_clip_rect(mu_rect(0, 0, WIDTH, HEIGHT));
  r_clear(mu_color(40, 44, 52, 255));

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

  r_present();
}


int main(int argc, char **argv) {
  mu_Context *ctx;
  long max_frames = 0; /* 0 = run until the window is closed */
  long frame_no = 0;
  int running = 1;
  int i;

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
      max_frames = strtol(argv[++i], NULL, 10);
    }
  }

  /* init SDL and renderer (pattern copied from microui/demo/main.c) */
  SDL_Init(SDL_INIT_EVERYTHING);
  r_init();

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
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
          int b = button_map[e.button.button & 0xff];
          if (b && e.type == SDL_MOUSEBUTTONDOWN) { mu_input_mousedown(ctx, e.button.x, e.button.y, b); }
          if (b && e.type ==   SDL_MOUSEBUTTONUP) { mu_input_mouseup(ctx, e.button.x, e.button.y, b);   }
          break;
        }
      }
    }
    if (!running) { break; }

    process_frame(ctx);
    frame_no++;
    render(ctx);

    if (max_frames > 0 && frame_no >= max_frames) { running = 0; }
  }

  free(ctx);
  SDL_Quit();
  return 0;
}