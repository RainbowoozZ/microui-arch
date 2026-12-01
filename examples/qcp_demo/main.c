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

    process_frame(ctx);
    frame_no++;
    render(ctx);

    if (max_frames > 0 && frame_no >= max_frames) { running = 0; }
  }

  free(ctx);
  SDL_Quit();
  return 0;
}