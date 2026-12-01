#ifndef MU_PLOT_H
#define MU_PLOT_H

/*
** mu_plot: immediate-mode plotting on top of microui.
**
** The module draws axes, grids, tick labels, series, a legend and the
** interaction feedback with the public microui drawing commands only
** (LINE, TRIANGLES, TEXTROT, RECT, TEXT). Nothing is retained: sample
** arrays are owned by the caller and passed on every frame.
**
** Usage:
**
**   if (mu_plot_begin(ctx, &plot, canvas)) {
**     mu_plot_line(ctx, &plot, xs, ys, n, color, 2, MU_PLOT_STYLE_LINE, "y");
**     mu_plot_end(ctx, &plot);
**   }
**
** Interaction (wheel zoom at cursor, left-drag pan, right-drag box zoom,
** double-click rescale) is read from the standard mu_Context input fields
** inside mu_plot_begin; no backend hooks are needed.
*/

#include "microui.h"

#define MU_PLOT_MAX_POINTS  4096
#define MU_PLOT_MAX_ENTRIES 8
#define MU_PLOT_MAX_TICKS   32
#define MU_PLOT_LABEL_SIZE  32

/* axis index used by the set_* functions */
enum {
  MU_PLOT_X = 0,
  MU_PLOT_Y
};

/* axis scale */
enum {
  MU_PLOT_LINEAR = 0,
  MU_PLOT_LOG,
  MU_PLOT_TIME          /* x axis only */
};

/* line styles */
enum {
  MU_PLOT_STYLE_LINE = 0,
  MU_PLOT_STYLE_STEP_LEFT,
  MU_PLOT_STYLE_STEP_RIGHT,
  MU_PLOT_STYLE_STEP_CENTER,
  MU_PLOT_STYLE_IMPULSE
};

/* scatter shapes */
enum {
  MU_PLOT_SHAPE_DOT = 0,
  MU_PLOT_SHAPE_DISC,
  MU_PLOT_SHAPE_SQUARE,
  MU_PLOT_SHAPE_CROSS,
  MU_PLOT_SHAPE_PLUS,
  MU_PLOT_SHAPE_DIAMOND
};

typedef struct {
  int mode;
  double min, max;
  int auto_fit;
  char label[MU_PLOT_LABEL_SIZE];
} mu_PlotAxis;

typedef struct {
  mu_Color color;
  char label[MU_PLOT_LABEL_SIZE];
} mu_PlotEntry;

typedef struct {
  mu_Rect frame;              /* widget area handed to mu_plot_begin */
  mu_Rect area;               /* inner data area (excludes labels) */
  mu_PlotAxis x, y;           /* view state for both axes */
  double data_min[2];         /* accumulated data bounds, index MU_PLOT_X/Y */
  double data_max[2];
  int has_data[2];
  /* interaction state */
  int active;                 /* begin succeeded and the clip rect is pushed */
  int dragging;               /* left-drag pan in progress */
  int box_zoom;               /* right-drag box zoom in progress */
  mu_Vec2 drag_start;
  int last_click_frame;
  mu_Vec2 last_click_pos;
  /* per-frame legend entries */
  mu_PlotEntry entries[MU_PLOT_MAX_ENTRIES];
  int entry_count;
  /* style */
  mu_Color bg, fg, grid, axis;
  mu_Font font;
  int flags;
} mu_Plot;

/* lifecycle and view state */
void mu_plot_init(mu_Plot *p);
void mu_plot_set_range(mu_Plot *p, int axis, double lo, double hi);
void mu_plot_set_mode(mu_Plot *p, int axis, int mode);
void mu_plot_set_label(mu_Plot *p, int axis, const char *label);
void mu_plot_set_auto_fit(mu_Plot *p, int axis, int on);
void mu_plot_reset_bounds(mu_Plot *p);
void mu_plot_rescale(mu_Plot *p);
/* format an epoch timestamp for a day-scale time axis ("3 Mar"); the axis
** ticker uses the same formatter, so labels and status text stay in sync */
void mu_plot_format_time(double secs, char *out, int outsz);

/* per-frame drawing; series calls go between begin and end */
int mu_plot_begin(mu_Context *ctx, mu_Plot *p, mu_Rect frame);
void mu_plot_line(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, mu_Color color, int width, int style,
  const char *label);
void mu_plot_scatter(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, mu_Color color, int shape, int size_px,
  const char *label);
/* disc markers at every `stride`-th sample, batched into triangle commands;
** used where a dense curve needs thinned markers on top of a line */
void mu_plot_scatter_discs(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, int stride, int radius, mu_Color color);
void mu_plot_bars(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, double bar_w_data, mu_Color fill,
  mu_Color outline, const char *label);
void mu_plot_stat_box(mu_Context *ctx, mu_Plot *p, double cx, double half_w,
  double min, double q1, double med, double q3, double max,
  mu_Color fill, mu_Color outline);
/* register a legend entry without drawing a series (per frame, before end) */
void mu_plot_legend(mu_Plot *p, mu_Color color, const char *label);
void mu_plot_end(mu_Context *ctx, mu_Plot *p);

/* screen <-> data transforms */
mu_Vec2 mu_plot_to_screen(const mu_Plot *p, double x, double y);
void mu_plot_to_data(const mu_Plot *p, int sx, int sy, double *x, double *y);

#endif