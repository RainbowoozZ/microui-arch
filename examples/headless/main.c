/*
** mini headless runner for microui
**
** microui is pure ANSI C and never allocates memory or touches a GPU by
** itself — it only *describes* the UI by appending commands to a fixed
** buffer. This tiny program proves that: it runs the library without SDL2 or
** OpenGL, provides the two callbacks microui requires (text width/height),
** builds a window full of controls for a couple of frames and then pretty-
** prints every drawing command the library produced.
**
** Build (from the project root):
**   gcc -I microui/src examples/headless/main.c microui/src/microui.c -o bin/microui_headless
**
** Run:  ./bin/microui_headless
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "microui.h"

/* ------------------------------------------------------------------ */
/* minimal "font metrics" --- every glyph is 8px wide, 16px tall      */
/* ------------------------------------------------------------------ */
static int text_width(mu_Font font, const char *str, int len) {
  (void) font;
  if (len == -1) { len = (int) strlen(str); }
  return len * 8;
}
static int text_height(mu_Font font) {
  (void) font;
  return 16;
}

/* dump a command list as human-readable text */
static const char *cmd_name(int type) {
  switch (type) {
    case MU_COMMAND_JUMP: return "JUMP";
    case MU_COMMAND_CLIP: return "CLIP";
    case MU_COMMAND_RECT: return "RECT";
    case MU_COMMAND_TEXT: return "TEXT";
    case MU_COMMAND_ICON: return "ICON";
    case MU_COMMAND_LINE: return "LINE";         /* mu_plot add */
    case MU_COMMAND_TRIANGLES: return "TRIS";    /* mu_plot add */
    case MU_COMMAND_TEXTROT: return "TROT";      /* mu_plot add */
  }
  return "????";
}

static void dump_commands(mu_Context *ctx) {
  mu_Command *cmd = NULL;
  int n = 0;
  printf("    # command list (queue) ----------------------------------\n");
  while (mu_next_command(ctx, &cmd)) {
    printf("      %2d. %-4s", n++, cmd_name(cmd->type));
    switch (cmd->type) {
      case MU_COMMAND_CLIP:
        printf("  clip  [%d,%d %dx%d]",
               cmd->clip.rect.x, cmd->clip.rect.y,
               cmd->clip.rect.w, cmd->clip.rect.h);
        break;
      case MU_COMMAND_RECT:
        printf("  rect  [%d,%d %dx%d] rgba(%d,%d,%d,%d)",
               cmd->rect.rect.x, cmd->rect.rect.y,
               cmd->rect.rect.w, cmd->rect.rect.h,
               cmd->rect.color.r, cmd->rect.color.g,
               cmd->rect.color.b, cmd->rect.color.a);
        break;
      case MU_COMMAND_TEXT:
        printf("  text  \"%s\" @(%d,%d)",
               cmd->text.str, cmd->text.pos.x, cmd->text.pos.y);
        break;
      case MU_COMMAND_ICON:
        printf("  icon  #%d [%d,%d %dx%d]",
               cmd->icon.id, cmd->icon.rect.x, cmd->icon.rect.y,
               cmd->icon.rect.w, cmd->icon.rect.h);
        break;
      case MU_COMMAND_JUMP:
        printf("  jump  -> %p", (void*) cmd->jump.dst);
        break;
      /* mu_plot add */
      case MU_COMMAND_LINE:
        printf("  line  %d pts bbox [%d,%d %dx%d]", cmd->line.count,
               cmd->line.rect.x, cmd->line.rect.y,
               cmd->line.rect.w, cmd->line.rect.h);
        break;
      /* mu_plot add */
      case MU_COMMAND_TRIANGLES:
        printf("  tris  %d pts bbox [%d,%d %dx%d]", cmd->triangles.count,
               cmd->triangles.rect.x, cmd->triangles.rect.y,
               cmd->triangles.rect.w, cmd->triangles.rect.h);
        break;
      /* mu_plot add */
      case MU_COMMAND_TEXTROT:
        printf("  trot  \"%s\" @(%d,%d) rot %d",
               cmd->textrot.str, cmd->textrot.pos.x, cmd->textrot.pos.y,
               cmd->textrot.rot);
        break;
    }
    printf("\n");
  }
  printf("    -----------------------------------------------------------\n");
  printf("    total: %d commands (command_list.idx = %d bytes)\n\n",
         n, ctx->command_list.idx);
}

static void build_ui(mu_Context *ctx, mu_Rect *saved_button) {
  if (mu_begin_window(ctx, "Demo Window", mu_rect(40, 40, 300, 450))) {
    mu_layout_row(ctx, 2, (int[]) { 60, -1 }, 0);

    mu_label(ctx, "Name:");
    if (mu_textbox(ctx, (char*) "microui", 8) & MU_RES_SUBMIT) {
      printf("    -> textbox submitted\n");
    }

    mu_label(ctx, "Toggle:");
    { static int checked = 1;
      if (mu_checkbox(ctx, "Enabled", &checked) & MU_RES_CHANGE) {
        printf("    -> checkbox toggled (now %d)\n", checked);
      }
    }

    mu_label(ctx, "Volume:");
    { static float vol = 0.5f;
      if (mu_slider(ctx, &vol, 0, 1) & MU_RES_CHANGE) {
        printf("    -> slider changed to %.2f\n", vol);
      }
    }

    mu_label(ctx, "Action:");
    if (mu_button(ctx, "Press Me")) {
      printf("    -> BUTTON CLICKED!\n");
    }
    if (saved_button) { *saved_button = ctx->last_rect; }

    mu_end_window(ctx);
  }
}

int main(void) {
  mu_Context *ctx = malloc(sizeof(mu_Context));
  mu_init(ctx);
  ctx->text_width = text_width;
  ctx->text_height = text_height;

  mu_Rect button_rect = { 0, 0, 0, 0 };
  int cx, cy;

  printf("=== frame 1: build UI, dump commands =========================\n");
  mu_begin(ctx);
  build_ui(ctx, &button_rect);
  mu_end(ctx);
  dump_commands(ctx);

  cx = button_rect.x + button_rect.w / 2;
  cy = button_rect.y + button_rect.h / 2;
  printf("=== click the button @(%d,%d) ================================\n", cx, cy);

  /* hover/focus resolve over two frames:
  **   frame 2 -> next_hover_root is recorded; frame 3 -> mouse_over() sees a
  **   valid hover_root and the button becomes `hover`; frame 4 -> press makes
  **   it `focus` and the button returns MU_RES_SUBMIT. */
  mu_begin(ctx);  /* frame 2: position the mouse */
  mu_input_mousemove(ctx, cx, cy);
  build_ui(ctx, NULL);
  mu_end(ctx);

  mu_begin(ctx);  /* frame 3: mouse-over establishes hover */
  build_ui(ctx, NULL);
  mu_end(ctx);

  mu_begin(ctx);  /* frame 4: press + release = click */
  mu_input_mousedown(ctx, cx, cy, MU_MOUSE_LEFT);
  build_ui(ctx, NULL);
  mu_end(ctx);
  mu_input_mouseup(ctx, cx, cy, MU_MOUSE_LEFT);

  printf("\n(done) microui ran 4 frames headlessly with no renderer.\n");
  free(ctx);
  return 0;
}