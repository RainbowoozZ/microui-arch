/*
** QCustomPlot-style demo tabs.
**
** Each tab owns a static mu_Plot plus its static sample arrays and exposes a
** setup function (called on tab switch) and a draw function (called every
** frame with the canvas rect). The window layout is shared by all tabs: two
** rows of tab buttons, a 420 px canvas and a one-line status row.
*/

#include <stdio.h>
#include <string.h>
#include "microui.h"
#include "mu_plot.h"
#include "demos.h"

#define QCP_TAB_ROWS     2
#define QCP_TAB_PER_ROW  4
#define QCP_TAB_WIDTH    180
#define QCP_TAB_HEIGHT   20
#define QCP_CANVAS_HEIGHT 420
#define QCP_STATUS_HEIGHT 18
#define QCP_SAMPLES      401

typedef struct {
  const char *id;
  const char *label;
  void (*setup)(void);
  void (*draw)(mu_Context *ctx, mu_Rect canvas, char *status, int status_size);
} qcp_Tab;


/*============================================================================
** Quadratic tab (y = x^2 over [-10, 10], 401 samples)
**============================================================================*/

static mu_Plot quadratic_plot;
static double quadratic_x[QCP_SAMPLES];
static double quadratic_y[QCP_SAMPLES];


static void quadratic_setup(void) {
  int i;
  for (i = 0; i < QCP_SAMPLES; i++) {
    double x = -10.0 + 20.0 * i / (QCP_SAMPLES - 1);
    quadratic_x[i] = x;
    quadratic_y[i] = x * x;
  }
  mu_plot_init(&quadratic_plot);
  mu_plot_reset_bounds(&quadratic_plot);
  mu_plot_set_mode(&quadratic_plot, MU_PLOT_X, MU_PLOT_LINEAR);
  mu_plot_set_mode(&quadratic_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  mu_plot_set_range(&quadratic_plot, MU_PLOT_X, -11.0, 11.0);
  mu_plot_set_range(&quadratic_plot, MU_PLOT_Y, -5.0, 105.0);
  mu_plot_set_label(&quadratic_plot, MU_PLOT_X, "x");
  mu_plot_set_label(&quadratic_plot, MU_PLOT_Y, "y");
  mu_plot_set_auto_fit(&quadratic_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&quadratic_plot, MU_PLOT_Y, 0);
}


static void quadratic_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  status[0] = '\0';
  if (!mu_plot_begin(ctx, &quadratic_plot, canvas)) { return; }

  mu_plot_line(ctx, &quadratic_plot, quadratic_x, quadratic_y, QCP_SAMPLES,
    mu_color(40, 90, 200, 255), 2, MU_PLOT_STYLE_LINE, "Quadratic");

  if (mu_mouse_over(ctx, quadratic_plot.area)) {
    double dx, dy;
    mu_plot_to_data(&quadratic_plot, ctx->mouse_pos.x, ctx->mouse_pos.y,
                    &dx, &dy);
    snprintf(status, status_size, "cursor: (%.2f, %.2f)", dx, dy);
  }

  mu_plot_end(ctx, &quadratic_plot);
}


static const qcp_Tab tabs[] = {
  { "quadratic", "Quadratic", quadratic_setup, quadratic_draw }
};

#define QCP_TAB_COUNT ((int) (sizeof(tabs) / sizeof(tabs[0])))


/*============================================================================
** shell layout
**============================================================================*/

void qcp_demo_ui(mu_Context *ctx) {
  static int active = 0;
  static int ready = 0;
  static const int widths[QCP_TAB_PER_ROW] = {
    QCP_TAB_WIDTH, QCP_TAB_WIDTH, QCP_TAB_WIDTH, QCP_TAB_WIDTH
  };
  const int opt = MU_OPT_NORESIZE | MU_OPT_NOSCROLL | MU_OPT_NOCLOSE;
  char status[128];
  int selected, r, c, i;

  if (!ready) {
    tabs[active].setup();
    ready = 1;
  }

  if (!mu_begin_window_ex(ctx, "QCustomPlot-style demo",
      mu_rect(10, 10, 780, 560), opt)) {
    return;
  }

  /* two rows of tab buttons (the table may not fill them yet) */
  selected = active;
  for (r = 0; r < QCP_TAB_ROWS; r++) {
    mu_layout_row(ctx, QCP_TAB_PER_ROW, widths, QCP_TAB_HEIGHT);
    for (c = 0; c < QCP_TAB_PER_ROW; c++) {
      i = r * QCP_TAB_PER_ROW + c;
      if (i < QCP_TAB_COUNT) {
        if (mu_button(ctx, tabs[i].label)) { selected = i; }
      } else {
        mu_layout_next(ctx); /* reserve the empty cell */
      }
    }
  }

  if (selected != active) {
    active = selected;
    tabs[active].setup();
  }

  /* plot canvas; the wheel belongs to the plot (window has MU_OPT_NOSCROLL) */
  status[0] = '\0';
  mu_layout_row(ctx, 1, (int[]) { -1 }, QCP_CANVAS_HEIGHT);
  tabs[active].draw(ctx, mu_layout_next(ctx), status, sizeof(status));

  /* one-line status row: tab name, cursor data coordinates, controls */
  mu_layout_row(ctx, 1, (int[]) { -1 }, QCP_STATUS_HEIGHT);
  {
    char line[256];
    snprintf(line, sizeof(line),
      "%s  |  %s  |  wheel: zoom  left-drag: pan  "
      "right-drag: box  double-click: fit",
      tabs[active].label, status[0] ? status : "cursor: --");
    mu_label(ctx, line);
  }

  mu_end_window(ctx);
}