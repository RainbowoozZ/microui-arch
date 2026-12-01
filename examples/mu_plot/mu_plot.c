/*
** mu_plot: immediate-mode plotting on top of microui.
**
** Everything is emitted through the public microui drawing API, so this
** translation unit depends on microui.h alone and can be deleted as a whole
** without leaving anything behind.
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mu_plot.h"

#define PLOT_PI 3.14159265358979323846
#define PLOT_SEG_BATCH 128     /* segments per triangle command */
#define PLOT_SCATTER_BATCH 64  /* points per scatter triangle command */

/* margin between the widget frame and the inner data area */
#define PLOT_MARGIN_LEFT   52
#define PLOT_MARGIN_RIGHT  10
#define PLOT_MARGIN_TOP    8
#define PLOT_MARGIN_BOTTOM 44

/* double-click window, in frames and pixels */
#define PLOT_DOUBLE_FRAMES 20
#define PLOT_DOUBLE_DIST   15
#define PLOT_BOX_MIN       4


/*============================================================================
** small helpers
**============================================================================*/

static int plot_round(double v) {
  return (int) floor(v + 0.5);
}


/* normalize and store an axis range, guarding non-finite and degenerate
** values as well as non-positive bounds on a log axis */
static void plot_axis_set_range(mu_PlotAxis *a, double lo, double hi) {
  double t, d;
  if (!isfinite(lo) || !isfinite(hi)) { return; }
  if (hi < lo) { t = lo; lo = hi; hi = t; }
  if (a->mode == MU_PLOT_LOG) {
    if (!(lo > 1e-9)) { lo = 1e-9; }
    if (!(hi > lo)) { hi = lo * 10.0; }
  } else if (hi == lo) {
    d = fabs(lo) * 0.1;
    if (!(d > 1e-9)) { d = 1.0; }
    lo -= d;
    hi += d;
  }
  if (!isfinite(lo) || !isfinite(hi) || !(hi > lo)) { return; }
  a->min = lo;
  a->max = hi;
}


/* map a data value to its axis coordinate: log10 for LOG, identity
** otherwise; returns 0 for values that cannot be shown on the axis */
static int plot_tval(double v, int mode, double *out) {
  if (!isfinite(v)) { return 0; }
  if (mode == MU_PLOT_LOG) {
    if (!(v > 0.0)) { return 0; }
    *out = log10(v);
  } else {
    *out = v;
  }
  return 1;
}


/* axis fraction in [0,1] for a data value */
static int plot_axis_frac(const mu_PlotAxis *a, double v, double *f) {
  double lo, hi, t;
  if (!plot_tval(a->min, a->mode, &lo)) { return 0; }
  if (!plot_tval(a->max, a->mode, &hi)) { return 0; }
  if (!plot_tval(v, a->mode, &t)) { return 0; }
  if (!(hi > lo)) { *f = 0.0; return 0; }
  *f = (t - lo) / (hi - lo);
  return 1;
}


/* data value for an axis fraction (inverse of plot_axis_frac) */
static double plot_axis_value(const mu_PlotAxis *a, double f) {
  double lo, hi, t;
  if (!plot_tval(a->min, a->mode, &lo)) { return 0.0; }
  if (!plot_tval(a->max, a->mode, &hi)) { return 0.0; }
  t = lo + f * (hi - lo);
  return a->mode == MU_PLOT_LOG ? pow(10.0, t) : t;
}


/* fit an axis to data bounds with 5% padding */
static void plot_axis_fit(mu_PlotAxis *a, double lo, double hi) {
  double t, pad;
  if (!isfinite(lo) || !isfinite(hi)) { return; }
  if (hi < lo) { t = lo; lo = hi; hi = t; }
  if (a->mode == MU_PLOT_LOG) {
    double llo, lhi;
    if (!(lo > 0.0)) { return; }
    llo = log10(lo);
    lhi = log10(hi);
    pad = (lhi - llo) * 0.05;
    if (!(pad > 0.0)) { pad = 0.1; }
    plot_axis_set_range(a, pow(10.0, llo - pad), pow(10.0, lhi + pad));
  } else {
    pad = (hi - lo) * 0.05;
    if (!(pad > 0.0)) { pad = fabs(lo) * 0.1; }
    if (!(pad > 0.0)) { pad = 1.0; }
    plot_axis_set_range(a, lo - pad, hi + pad);
  }
}


/* zoom an axis about `anchor` (a data value); factor < 1 zooms in */
static void plot_axis_zoom(mu_PlotAxis *a, double anchor, double factor) {
  double lo, hi, t;
  if (!plot_tval(a->min, a->mode, &lo)) { return; }
  if (!plot_tval(a->max, a->mode, &hi)) { return; }
  if (!plot_tval(anchor, a->mode, &t)) { t = 0.5 * (lo + hi); }
  lo = t + (lo - t) * factor;
  hi = t + (hi - t) * factor;
  if (a->mode == MU_PLOT_LOG) {
    plot_axis_set_range(a, pow(10.0, lo), pow(10.0, hi));
  } else {
    plot_axis_set_range(a, lo, hi);
  }
}


/* shift an axis by a fraction of its span */
static void plot_axis_pan(mu_PlotAxis *a, double frac) {
  double lo, hi, d;
  if (!plot_tval(a->min, a->mode, &lo)) { return; }
  if (!plot_tval(a->max, a->mode, &hi)) { return; }
  d = (hi - lo) * frac;
  if (a->mode == MU_PLOT_LOG) {
    plot_axis_set_range(a, pow(10.0, lo + d), pow(10.0, hi + d));
  } else {
    plot_axis_set_range(a, lo + d, hi + d);
  }
}


/*============================================================================
** bounds and legend bookkeeping
**============================================================================*/

static void plot_entry_add(mu_Plot *p, mu_Color color, const char *label) {
  mu_PlotEntry *e;
  if (!label || !label[0] || p->entry_count >= MU_PLOT_MAX_ENTRIES) { return; }
  e = &p->entries[p->entry_count++];
  e->color = color;
  strncpy(e->label, label, MU_PLOT_LABEL_SIZE - 1);
  e->label[MU_PLOT_LABEL_SIZE - 1] = '\0';
}


static void plot_accum_axis(const mu_PlotAxis *a, double v, double *mn,
  double *mx, int *has)
{
  if (!isfinite(v)) { return; }
  if (a->mode == MU_PLOT_LOG && !(v > 0.0)) { return; }
  if (!*has) {
    *mn = v;
    *mx = v;
    *has = 1;
  } else {
    if (v < *mn) { *mn = v; }
    if (v > *mx) { *mx = v; }
  }
}


static void plot_accum(mu_Plot *p, double x, double y) {
  plot_accum_axis(&p->x, x, &p->data_min[0], &p->data_max[0], &p->has_data[0]);
  plot_accum_axis(&p->y, y, &p->data_min[1], &p->data_max[1], &p->has_data[1]);
}


/* map data coordinates to a screen pixel inside p->area */
static int plot_map(const mu_Plot *p, double x, double y, mu_Vec2 *out) {
  double fx, fy;
  if (!plot_axis_frac(&p->x, x, &fx)) { return 0; }
  if (!plot_axis_frac(&p->y, y, &fy)) { return 0; }
  out->x = p->area.x + plot_round(fx * (p->area.w - 1));
  out->y = p->area.y + (p->area.h - 1) - plot_round(fy * (p->area.h - 1));
  return 1;
}


/* baseline data value for impulse / bars: zero, or the axis minimum on a
** log axis (where zero has no representation) */
static double plot_baseline(const mu_PlotAxis *a) {
  return a->mode == MU_PLOT_LOG ? a->min : 0.0;
}


/*============================================================================
** tickers
**============================================================================*/

typedef struct {
  double pos[MU_PLOT_MAX_TICKS];
  char label[MU_PLOT_MAX_TICKS][MU_PLOT_LABEL_SIZE];
  int count;
} plot_Ticks;

static const char *plot_months[12] = {
  "Jan", "Feb", "Mar", "Apr", "May", "Jun",
  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

static const double plot_time_steps[] = {
  1, 2, 5, 10, 15, 30,                         /* seconds */
  60, 120, 300, 600, 900, 1800,                /* minutes */
  3600, 7200, 10800, 21600, 43200,             /* hours */
  86400, 172800, 604800, 1209600,              /* days */
  2592000, 7776000, 15552000, 31536000         /* 30d, 90d, 180d, 365d */
};


static int plot_target(int pixels, double per_tick) {
  return mu_clamp((int) (pixels / per_tick), 2, 12);
}


static void plot_format_linear(double v, int dec, char *out, int outsz) {
  if (v == 0.0) {
    snprintf(out, outsz, "0");
  } else if (fabs(v) >= 1e-3 && fabs(v) < 1e6) {
    snprintf(out, outsz, "%.*f", dec, v);
  } else {
    snprintf(out, outsz, "%.3e", v);
  }
}


static void plot_ticks_linear(double lo, double hi, int target,
  plot_Ticks *t)
{
  double raw, mag, norm, step, choice, v;
  int dec;
  t->count = 0;
  if (!isfinite(lo) || !isfinite(hi) || !(hi > lo)) { return; }
  raw = (hi - lo) / target;
  if (!isfinite(raw) || !(raw > 0.0)) { return; }
  mag = pow(10.0, floor(log10(raw)));
  norm = raw / mag;
  if (norm <= 1.0)       { choice = 1.0; }
  else if (norm <= 2.0)  { choice = 2.0; }
  else if (norm <= 5.0)  { choice = 5.0; }
  else                   { choice = 10.0; }
  step = choice * mag;
  if (!isfinite(step) || !(step > 0.0)) { return; }
  dec = step >= 1.0 ? 0 : (int) ceil(-log10(step));
  dec = mu_clamp(dec, 0, 6);
  v = ceil(lo / step) * step;
  while (v <= hi + step * 1e-9 && t->count < MU_PLOT_MAX_TICKS) {
    t->pos[t->count] = v;
    plot_format_linear(v, dec, t->label[t->count], MU_PLOT_LABEL_SIZE);
    t->count++;
    v += step;
    if (!isfinite(v)) { break; }
  }
}


/* major ticks at decades, plus unlabeled 2*10^k / 5*10^k minor ticks */
static void plot_ticks_log(double lo, double hi, plot_Ticks *t) {
  int k, k0, k1;
  t->count = 0;
  if (!isfinite(lo) || !isfinite(hi) || !(lo > 0.0) || !(hi > lo)) {
    return;
  }
  k0 = (int) floor(log10(lo));
  k1 = (int) ceil(log10(hi));
  if (k1 - k0 > MU_PLOT_MAX_TICKS) { k1 = k0 + MU_PLOT_MAX_TICKS - 1; }
  for (k = k0; k <= k1 && t->count < MU_PLOT_MAX_TICKS; k++) {
    double v = pow(10.0, k);
    if (v < lo * (1.0 - 1e-9) || v > hi * (1.0 + 1e-9)) { continue; }
    t->pos[t->count] = v;
    snprintf(t->label[t->count], MU_PLOT_LABEL_SIZE, "1e%d", k);
    t->count++;
  }
}


static int plot_minor_log(double lo, double hi, double *out, int max) {
  int k, k0, k1, j, n = 0;
  static const double mul[2] = { 2.0, 5.0 };
  if (!isfinite(lo) || !isfinite(hi) || !(lo > 0.0) || !(hi > lo)) {
    return 0;
  }
  k0 = (int) floor(log10(lo));
  k1 = (int) ceil(log10(hi));
  for (k = k0; k <= k1; k++) {
    double decade = pow(10.0, k);
    for (j = 0; j < 2; j++) {
      double v = decade * mul[j];
      if (v >= lo && v <= hi && n < max) { out[n++] = v; }
    }
  }
  return n;
}


static void plot_format_time(double v, double step, char *out, int outsz) {
  time_t tt = (time_t) floor(v);
  struct tm *tmv = gmtime(&tt);
  if (!tmv) {
    snprintf(out, outsz, "%.0f", v);
    return;
  }
  if (step < 60.0) {
    snprintf(out, outsz, "%02d:%02d:%02d",
      tmv->tm_hour, tmv->tm_min, tmv->tm_sec);
  } else if (step < 86400.0) {
    snprintf(out, outsz, "%02d:%02d", tmv->tm_hour, tmv->tm_min);
  } else if (step < 30.0 * 86400.0) {
    snprintf(out, outsz, "%d %s", tmv->tm_mday, plot_months[tmv->tm_mon]);
  } else {
    snprintf(out, outsz, "%s %d", plot_months[tmv->tm_mon],
      tmv->tm_year + 1900);
  }
}


static void plot_ticks_time(double lo, double hi, int target,
  plot_Ticks *t)
{
  int i, n = (int) (sizeof(plot_time_steps) / sizeof(plot_time_steps[0]));
  double raw, step, v;
  t->count = 0;
  if (!isfinite(lo) || !isfinite(hi) || !(hi > lo)) { return; }
  raw = (hi - lo) / target;
  step = plot_time_steps[n - 1];
  for (i = 0; i < n; i++) {
    if (plot_time_steps[i] >= raw) { step = plot_time_steps[i]; break; }
  }
  v = floor(lo / step) * step;
  while (v <= hi + step * 1e-9 && t->count < MU_PLOT_MAX_TICKS) {
    t->pos[t->count] = v;
    plot_format_time(v, step, t->label[t->count], MU_PLOT_LABEL_SIZE);
    t->count++;
    v += step;
    if (!isfinite(v)) { break; }
  }
}


/*============================================================================
** axes, grid, legend
**============================================================================*/

static void plot_vline(mu_Context *ctx, const mu_Plot *p, double v,
  mu_Color color)
{
  mu_Vec2 pts[2];
  double f;
  int x;
  if (!plot_axis_frac(&p->x, v, &f)) { return; }
  /* ticks may fall just outside the range (floor-aligned time ticks) */
  if (f < 0.0 || f > 1.0) { return; }
  x = p->area.x + plot_round(f * (p->area.w - 1));
  pts[0] = mu_vec2(x, p->area.y);
  pts[1] = mu_vec2(x, p->area.y + p->area.h - 1);
  mu_draw_line(ctx, pts, 2, color);
}


static void plot_hline(mu_Context *ctx, const mu_Plot *p, double v,
  mu_Color color)
{
  mu_Vec2 pts[2];
  double f;
  int y;
  if (!plot_axis_frac(&p->y, v, &f)) { return; }
  if (f < 0.0 || f > 1.0) { return; }
  y = p->area.y + (p->area.h - 1) - plot_round(f * (p->area.h - 1));
  pts[0] = mu_vec2(p->area.x, y);
  pts[1] = mu_vec2(p->area.x + p->area.w - 1, y);
  mu_draw_line(ctx, pts, 2, color);
}


static void plot_draw_axes(mu_Context *ctx, mu_Plot *p) {
  plot_Ticks xt, yt;
  double xminor[2 * MU_PLOT_MAX_TICKS];
  double yminor[2 * MU_PLOT_MAX_TICKS];
  int xn = 0, yn = 0, i, tw, th;

  if (p->x.mode == MU_PLOT_LOG) {
    plot_ticks_log(p->x.min, p->x.max, &xt);
    xn = plot_minor_log(p->x.min, p->x.max, xminor, 2 * MU_PLOT_MAX_TICKS);
  } else if (p->x.mode == MU_PLOT_TIME) {
    plot_ticks_time(p->x.min, p->x.max, plot_target(p->area.w, 80.0), &xt);
  } else {
    plot_ticks_linear(p->x.min, p->x.max, plot_target(p->area.w, 80.0), &xt);
  }
  if (p->y.mode == MU_PLOT_LOG) {
    plot_ticks_log(p->y.min, p->y.max, &yt);
    yn = plot_minor_log(p->y.min, p->y.max, yminor, 2 * MU_PLOT_MAX_TICKS);
  } else {
    plot_ticks_linear(p->y.min, p->y.max, plot_target(p->area.h, 50.0), &yt);
  }

  /* grid lines under the series */
  for (i = 0; i < xn; i++) { plot_vline(ctx, p, xminor[i], p->grid); }
  for (i = 0; i < yn; i++) { plot_hline(ctx, p, yminor[i], p->grid); }
  for (i = 0; i < xt.count; i++) { plot_vline(ctx, p, xt.pos[i], p->grid); }
  for (i = 0; i < yt.count; i++) { plot_hline(ctx, p, yt.pos[i], p->grid); }

  /* plot border */
  mu_draw_box(ctx, p->area, p->axis);

  /* x tick labels, centered below the plot */
  for (i = 0; i < xt.count; i++) {
    double f;
    int sx;
    if (!plot_axis_frac(&p->x, xt.pos[i], &f)) { continue; }
    if (f < 0.0 || f > 1.0) { continue; }
    sx = p->area.x + plot_round(f * (p->area.w - 1));
    tw = ctx->text_width(p->font, xt.label[i], -1);
    mu_draw_text(ctx, p->font, xt.label[i], -1,
      mu_vec2(sx - tw / 2, p->area.y + p->area.h + 4), p->fg);
  }

  /* y tick labels, rotated a quarter turn to the left of the plot */
  th = ctx->text_height(p->font);
  for (i = 0; i < yt.count; i++) {
    double f;
    int sy;
    if (!plot_axis_frac(&p->y, yt.pos[i], &f)) { continue; }
    sy = p->area.y + (p->area.h - 1) - plot_round(f * (p->area.h - 1));
    tw = ctx->text_width(p->font, yt.label[i], -1);
    mu_draw_text_rot(ctx, p->font, yt.label[i], -1,
      mu_vec2(p->area.x - 6 - th, sy + tw / 2), p->fg, 3);
  }

  /* axis titles */
  if (p->x.label[0]) {
    tw = ctx->text_width(p->font, p->x.label, -1);
    mu_draw_text(ctx, p->font, p->x.label, -1,
      mu_vec2(p->area.x + (p->area.w - tw) / 2,
              p->area.y + p->area.h + 24), p->fg);
  }
  if (p->y.label[0]) {
    tw = ctx->text_width(p->font, p->y.label, -1);
    mu_draw_text_rot(ctx, p->font, p->y.label, -1,
      mu_vec2(p->frame.x + 2, p->area.y + p->area.h / 2 + tw / 2),
      p->fg, 3);
  }
}


static void plot_draw_legend(mu_Context *ctx, mu_Plot *p) {
  int i, w = 0, th, lh, lw, lh_total, lx, ly;
  if (p->entry_count == 0) { return; }
  th = ctx->text_height(p->font);
  for (i = 0; i < p->entry_count; i++) {
    w = mu_max(w, ctx->text_width(p->font, p->entries[i].label, -1));
  }
  lh = mu_max(12, th) + 4;
  lw = w + 8 + 18;
  lh_total = p->entry_count * lh + 6;
  lx = p->area.x + p->area.w - lw - 6;
  ly = p->area.y + 6;
  if (lx < p->area.x + 2) { lx = p->area.x + 2; }
  mu_draw_rect(ctx, mu_rect(lx, ly, lw, lh_total), mu_color(255, 255, 255, 235));
  mu_draw_box(ctx, mu_rect(lx, ly, lw, lh_total), p->axis);
  for (i = 0; i < p->entry_count; i++) {
    int ey = ly + 4 + i * lh;
    mu_draw_rect(ctx, mu_rect(lx + 4, ey + 2, 10, 10), p->entries[i].color);
    mu_draw_text(ctx, p->font, p->entries[i].label, -1,
      mu_vec2(lx + 18, ey), p->fg);
  }
}


/*============================================================================
** interaction (all input read from mu_Context, no backend hooks)
**============================================================================*/

static void plot_interact(mu_Context *ctx, mu_Plot *p) {
  int hovered = mu_mouse_over(ctx, p->area);

  /* finish a box zoom on release, before the transforms are used again */
  if (p->box_zoom && !(ctx->mouse_down & MU_MOUSE_RIGHT)) {
    int x0 = mu_min(p->drag_start.x, ctx->mouse_pos.x);
    int y0 = mu_min(p->drag_start.y, ctx->mouse_pos.y);
    int w = abs(ctx->mouse_pos.x - p->drag_start.x);
    int h = abs(ctx->mouse_pos.y - p->drag_start.y);
    if (w >= PLOT_BOX_MIN && h >= PLOT_BOX_MIN) {
      double dx0, dy0, dx1, dy1;
      mu_plot_to_data(p, x0, y0, &dx0, &dy0);
      mu_plot_to_data(p, x0 + w, y0 + h, &dx1, &dy1);
      plot_axis_set_range(&p->x, dx0, dx1);
      plot_axis_set_range(&p->y, dy1, dy0); /* screen y is inverted */
    }
    p->box_zoom = 0;
  }

  if (hovered && (ctx->mouse_pressed & MU_MOUSE_RIGHT) && !p->box_zoom) {
    p->box_zoom = 1;
    p->drag_start = ctx->mouse_pos;
  }

  /* wheel zoom anchored at the data coordinate under the cursor */
  if (hovered && ctx->scroll_delta.y != 0) {
    double steps = -ctx->scroll_delta.y / 30.0;
    double factor = pow(0.85, steps);
    if (isfinite(factor) && factor > 0.0) {
      double ax, ay;
      mu_plot_to_data(p, ctx->mouse_pos.x, ctx->mouse_pos.y, &ax, &ay);
      plot_axis_zoom(&p->x, ax, factor);
      plot_axis_zoom(&p->y, ay, factor);
    }
  }

  /* left press: start panning, or rescale on a double click */
  if (hovered && (ctx->mouse_pressed & MU_MOUSE_LEFT)) {
    int double_click =
      (ctx->frame - p->last_click_frame <= PLOT_DOUBLE_FRAMES) &&
      abs(ctx->mouse_pos.x - p->last_click_pos.x) <= PLOT_DOUBLE_DIST &&
      abs(ctx->mouse_pos.y - p->last_click_pos.y) <= PLOT_DOUBLE_DIST;
    p->last_click_frame = ctx->frame;
    p->last_click_pos = ctx->mouse_pos;
    if (double_click) {
      mu_plot_rescale(p);
      p->dragging = 0; /* suppress the pan for this press */
    } else {
      p->dragging = 1;
      p->drag_start = ctx->mouse_pos;
    }
  }

  /* pan while the left button is held, even outside the plot area */
  if (p->dragging) {
    if (ctx->mouse_down & MU_MOUSE_LEFT) {
      int w = p->area.w - 1;
      int h = p->area.h - 1;
      if (w > 0) { plot_axis_pan(&p->x, -ctx->mouse_delta.x / (double) w); }
      if (h > 0) { plot_axis_pan(&p->y, ctx->mouse_delta.y / (double) h); }
    } else {
      p->dragging = 0;
    }
  }
}


/*============================================================================
** polyline emission
**============================================================================*/

static void plot_emit_polyline(mu_Context *ctx, const mu_Vec2 *pts, int n,
  mu_Color color, int width)
{
  mu_Vec2 tris[PLOT_SEG_BATCH * 6];
  int i, count = 0;
  if (n < 2) { return; }
  if (width <= 1) {
    mu_draw_line(ctx, pts, n, color);
    return;
  }
  for (i = 0; i + 1 < n; i++) {
    double dx = pts[i + 1].x - pts[i].x;
    double dy = pts[i + 1].y - pts[i].y;
    double len = sqrt(dx * dx + dy * dy);
    double nx, ny;
    if (len < 1e-6) { continue; }
    nx = -dy / len * (width * 0.5);
    ny = dx / len * (width * 0.5);
    tris[count++] = mu_vec2(plot_round(pts[i].x + nx),
                            plot_round(pts[i].y + ny));
    tris[count++] = mu_vec2(plot_round(pts[i + 1].x + nx),
                            plot_round(pts[i + 1].y + ny));
    tris[count++] = mu_vec2(plot_round(pts[i + 1].x - nx),
                            plot_round(pts[i + 1].y - ny));
    tris[count++] = mu_vec2(plot_round(pts[i].x + nx),
                            plot_round(pts[i].y + ny));
    tris[count++] = mu_vec2(plot_round(pts[i + 1].x - nx),
                            plot_round(pts[i + 1].y - ny));
    tris[count++] = mu_vec2(plot_round(pts[i].x - nx),
                            plot_round(pts[i].y - ny));
    if (count >= PLOT_SEG_BATCH * 6) {
      mu_draw_triangles(ctx, tris, count, color);
      count = 0;
    }
  }
  if (count > 0) { mu_draw_triangles(ctx, tris, count, color); }
}


static int plot_line_stride(int n) {
  int stride = (n + MU_PLOT_MAX_POINTS - 1) / MU_PLOT_MAX_POINTS;
  return stride < 1 ? 1 : stride;
}


static void plot_line_impulse(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, int stride, mu_Color color, int width)
{
  double base = plot_baseline(&p->y);
  int i;
  for (i = 0; i < n; i += stride) {
    mu_Vec2 pair[2];
    if (!plot_map(p, xs[i], base, &pair[0])) { continue; }
    if (!plot_map(p, xs[i], ys[i], &pair[1])) { continue; }
    plot_emit_polyline(ctx, pair, 2, color, width);
  }
}


/*============================================================================
** lifecycle and view state
**============================================================================*/

void mu_plot_init(mu_Plot *p) {
  if (!p) { return; }
  memset(p, 0, sizeof(*p));
  p->x.mode = MU_PLOT_LINEAR;
  p->y.mode = MU_PLOT_LINEAR;
  p->x.min = 0.0; p->x.max = 1.0;
  p->y.min = 0.0; p->y.max = 1.0;
  p->bg   = mu_color(255, 255, 255, 255);
  p->fg   = mu_color(20, 20, 20, 255);
  p->grid = mu_color(220, 220, 220, 255);
  p->axis = mu_color(60, 60, 60, 255);
  p->font = NULL;
  p->last_click_frame = -1000;
}


void mu_plot_set_range(mu_Plot *p, int axis, double lo, double hi) {
  if (!p) { return; }
  plot_axis_set_range(axis == MU_PLOT_Y ? &p->y : &p->x, lo, hi);
}


void mu_plot_set_mode(mu_Plot *p, int axis, int mode) {
  mu_PlotAxis *a;
  if (!p) { return; }
  if (axis == MU_PLOT_Y && mode == MU_PLOT_TIME) { return; } /* x only */
  a = axis == MU_PLOT_Y ? &p->y : &p->x;
  a->mode = mode;
  plot_axis_set_range(a, a->min, a->max);
}


void mu_plot_set_label(mu_Plot *p, int axis, const char *label) {
  mu_PlotAxis *a;
  if (!p) { return; }
  a = axis == MU_PLOT_Y ? &p->y : &p->x;
  if (!label) {
    a->label[0] = '\0';
    return;
  }
  strncpy(a->label, label, MU_PLOT_LABEL_SIZE - 1);
  a->label[MU_PLOT_LABEL_SIZE - 1] = '\0';
}


void mu_plot_set_auto_fit(mu_Plot *p, int axis, int on) {
  if (!p) { return; }
  if (axis == MU_PLOT_Y) { p->y.auto_fit = !!on; }
  else                   { p->x.auto_fit = !!on; }
}


void mu_plot_reset_bounds(mu_Plot *p) {
  if (!p) { return; }
  p->data_min[0] = p->data_min[1] = 0.0;
  p->data_max[0] = p->data_max[1] = 0.0;
  p->has_data[0] = p->has_data[1] = 0;
}


void mu_plot_rescale(mu_Plot *p) {
  if (!p) { return; }
  if (p->has_data[0]) {
    plot_axis_fit(&p->x, p->data_min[0], p->data_max[0]);
  }
  if (p->has_data[1]) {
    plot_axis_fit(&p->y, p->data_min[1], p->data_max[1]);
  }
}


/* public day-scale formatter; reuses the ticker formatter so the demo's
** status text cannot drift from the axis labels */
void mu_plot_format_time(double secs, char *out, int outsz) {
  if (!out || outsz <= 0) { return; }
  plot_format_time(secs, 86400.0, out, outsz);
}


/*============================================================================
** per-frame drawing
**============================================================================*/

int mu_plot_begin(mu_Context *ctx, mu_Plot *p, mu_Rect frame) {
  if (!ctx || !p) { return 0; }
  p->frame = frame;
  p->entry_count = 0;
  p->area = mu_rect(frame.x + PLOT_MARGIN_LEFT,
                    frame.y + PLOT_MARGIN_TOP,
                    frame.w - PLOT_MARGIN_LEFT - PLOT_MARGIN_RIGHT,
                    frame.h - PLOT_MARGIN_TOP - PLOT_MARGIN_BOTTOM);
  if (p->area.w < 8 || p->area.h < 8) { return 0; }
  if (mu_check_clip(ctx, frame) == MU_CLIP_ALL) { return 0; }

  /* apply auto-fit from bounds accumulated on previous frames */
  if (p->x.auto_fit && p->has_data[0]) {
    plot_axis_fit(&p->x, p->data_min[0], p->data_max[0]);
  }
  if (p->y.auto_fit && p->has_data[1]) {
    plot_axis_fit(&p->y, p->data_min[1], p->data_max[1]);
  }

  plot_interact(ctx, p);

  mu_draw_rect(ctx, p->area, p->bg);
  plot_draw_axes(ctx, p);

  /* everything the caller draws between begin and end is clipped to the
  ** data area; mu_plot_end pops this clip rect */
  mu_push_clip_rect(ctx, p->area);
  p->active = 1;
  return 1;
}


void mu_plot_line(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, mu_Color color, int width, int style,
  const char *label)
{
  mu_Vec2 pts[MU_PLOT_MAX_POINTS * 2 + 4];
  const int cap = MU_PLOT_MAX_POINTS * 2 + 4;
  mu_Vec2 prev = mu_vec2(0, 0);
  int have_prev = 0, count = 0, stride, i;

  if (!ctx || !p || !xs || !ys || n <= 0) { return; }
  plot_entry_add(p, color, label);
  for (i = 0; i < n; i++) { plot_accum(p, xs[i], ys[i]); }
  stride = plot_line_stride(n);

  if (style == MU_PLOT_STYLE_IMPULSE) {
    plot_line_impulse(ctx, p, xs, ys, n, stride, color, width);
    return;
  }

  i = 0;
  while (i < n) {
    mu_Vec2 sp;
    if (!plot_map(p, xs[i], ys[i], &sp)) {
      /* a gap ends the current run */
      if (count >= 2) { plot_emit_polyline(ctx, pts, count, color, width); }
      count = 0;
      have_prev = 0;
    } else if (style == MU_PLOT_STYLE_LINE) {
      if (count >= cap) {
        plot_emit_polyline(ctx, pts, count, color, width);
        count = 0;
      }
      pts[count++] = sp;
    } else {
      /* step styles expand every sample into up to three vertices */
      int add = style == MU_PLOT_STYLE_STEP_CENTER ? 3 : 2;
      if (!have_prev) {
        if (count >= cap) {
          plot_emit_polyline(ctx, pts, count, color, width);
          count = 0;
        }
        pts[count++] = sp;
      } else {
        if (count + add > cap) {
          plot_emit_polyline(ctx, pts, count, color, width);
          count = 0;
          pts[count++] = prev;
        }
        if (style == MU_PLOT_STYLE_STEP_LEFT) {
          pts[count++] = mu_vec2(sp.x, prev.y);
        } else if (style == MU_PLOT_STYLE_STEP_RIGHT) {
          pts[count++] = mu_vec2(prev.x, sp.y);
        } else {
          int mx = (prev.x + sp.x) / 2;
          pts[count++] = mu_vec2(mx, prev.y);
          pts[count++] = mu_vec2(mx, sp.y);
        }
        pts[count++] = sp;
      }
      prev = sp;
      have_prev = 1;
    }
    if (i == n - 1) { break; }
    if (i + stride >= n) { i = n - 1; } else { i += stride; }
  }
  if (count >= 2) { plot_emit_polyline(ctx, pts, count, color, width); }
}


/* fill one 8-gon disc marker as 8 triangles (24 vertices); the caller
** appends the vertices to its own triangle batch */
static int plot_disc_fan(mu_Vec2 sp, int radius, mu_Vec2 *out) {
  int k;
  for (k = 0; k < 8; k++) {
    double a0 = k * PLOT_PI / 4.0;
    double a1 = (k + 1) * PLOT_PI / 4.0;
    out[3 * k + 0] = sp;
    out[3 * k + 1] = mu_vec2(sp.x + plot_round(cos(a0) * radius),
                             sp.y + plot_round(sin(a0) * radius));
    out[3 * k + 2] = mu_vec2(sp.x + plot_round(cos(a1) * radius),
                             sp.y + plot_round(sin(a1) * radius));
  }
  return 24;
}


void mu_plot_scatter(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, mu_Color color, int shape, int size_px,
  const char *label)
{
  mu_Vec2 tris[PLOT_SCATTER_BATCH * 6];
  int tris_cap = PLOT_SCATTER_BATCH * 6;
  int tris_count = 0, stride, i, radius;

  if (!ctx || !p || !xs || !ys || n <= 0) { return; }
  plot_entry_add(p, color, label);
  for (i = 0; i < n; i++) { plot_accum(p, xs[i], ys[i]); }
  stride = plot_line_stride(n);
  radius = size_px / 2;
  if (radius < 1) { radius = 1; }

  for (i = 0; i < n; i += stride) {
    mu_Vec2 sp;
    if (!plot_map(p, xs[i], ys[i], &sp)) { continue; }
    switch (shape) {
      case MU_PLOT_SHAPE_DOT:
        mu_draw_rect(ctx, mu_rect(sp.x, sp.y, 1, 1), color);
        break;
      case MU_PLOT_SHAPE_SQUARE:
        mu_draw_rect(ctx, mu_rect(sp.x - radius, sp.y - radius,
          radius * 2 + 1, radius * 2 + 1), color);
        break;
      case MU_PLOT_SHAPE_CROSS: {
        mu_Vec2 a[2], b[2];
        a[0] = mu_vec2(sp.x - radius, sp.y - radius);
        a[1] = mu_vec2(sp.x + radius, sp.y + radius);
        b[0] = mu_vec2(sp.x - radius, sp.y + radius);
        b[1] = mu_vec2(sp.x + radius, sp.y - radius);
        mu_draw_line(ctx, a, 2, color);
        mu_draw_line(ctx, b, 2, color);
        break;
      }
      case MU_PLOT_SHAPE_PLUS: {
        mu_Vec2 a[2], b[2];
        a[0] = mu_vec2(sp.x - radius, sp.y);
        a[1] = mu_vec2(sp.x + radius, sp.y);
        b[0] = mu_vec2(sp.x, sp.y - radius);
        b[1] = mu_vec2(sp.x, sp.y + radius);
        mu_draw_line(ctx, a, 2, color);
        mu_draw_line(ctx, b, 2, color);
        break;
      }
      case MU_PLOT_SHAPE_DISC: {
        int m;
        if (tris_count + 24 > tris_cap) {
          mu_draw_triangles(ctx, tris, tris_count, color);
          tris_count = 0;
        }
        m = plot_disc_fan(sp, radius, tris + tris_count);
        tris_count += m;
        break;
      }
      case MU_PLOT_SHAPE_DIAMOND:
      default: {
        if (tris_count + 6 > tris_cap) {
          mu_draw_triangles(ctx, tris, tris_count, color);
          tris_count = 0;
        }
        tris[tris_count++] = mu_vec2(sp.x, sp.y - radius);
        tris[tris_count++] = mu_vec2(sp.x - radius, sp.y);
        tris[tris_count++] = mu_vec2(sp.x + radius, sp.y);
        tris[tris_count++] = mu_vec2(sp.x, sp.y + radius);
        tris[tris_count++] = mu_vec2(sp.x - radius, sp.y);
        tris[tris_count++] = mu_vec2(sp.x + radius, sp.y);
        break;
      }
    }
  }
  if (tris_count > 0) { mu_draw_triangles(ctx, tris, tris_count, color); }
}


void mu_plot_scatter_discs(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, int stride, int radius, mu_Color color)
{
  mu_Vec2 tris[PLOT_SCATTER_BATCH * 6];
  int count = 0, i;

  if (!ctx || !p || !xs || !ys || n <= 0) { return; }
  if (stride < 1) { stride = 1; }
  if (radius < 1) { radius = 1; }
  for (i = 0; i < n; i++) { plot_accum(p, xs[i], ys[i]); }

  for (i = 0; i < n; i += stride) {
    mu_Vec2 sp;
    if (!plot_map(p, xs[i], ys[i], &sp)) { continue; }
    if (count + 24 > (int) (sizeof(tris) / sizeof(tris[0]))) {
      mu_draw_triangles(ctx, tris, count, color);
      count = 0;
    }
    count += plot_disc_fan(sp, radius, tris + count);
  }
  if (count > 0) { mu_draw_triangles(ctx, tris, count, color); }
}


void mu_plot_bars(mu_Context *ctx, mu_Plot *p, const double *xs,
  const double *ys, int n, double bar_w_data, mu_Color fill,
  mu_Color outline, const char *label)
{
  double base = plot_baseline(&p->y);
  int stride, i;

  if (!ctx || !p || !xs || !ys || n <= 0) { return; }
  plot_entry_add(p, fill, label);
  for (i = 0; i < n; i++) { plot_accum(p, xs[i], ys[i]); }
  stride = plot_line_stride(n);

  for (i = 0; i < n; i += stride) {
    mu_Vec2 left, right, top;
    mu_Rect r;
    if (!plot_map(p, xs[i] - bar_w_data * 0.5, base, &left)) { continue; }
    if (!plot_map(p, xs[i] + bar_w_data * 0.5, base, &right)) { continue; }
    if (!plot_map(p, xs[i], ys[i], &top)) { continue; }
    r.x = mu_min(left.x, right.x);
    r.w = abs(right.x - left.x) + 1;
    r.y = mu_min(left.y, top.y);
    r.h = abs(left.y - top.y) + 1;
    mu_draw_rect(ctx, r, fill);
    mu_draw_box(ctx, r, outline);
  }
}


void mu_plot_stat_box(mu_Context *ctx, mu_Plot *p, double cx, double half_w,
  double min, double q1, double med, double q3, double max,
  mu_Color fill, mu_Color outline)
{
  mu_Vec2 left, right, yq1, yq3, ymin, ymax, ymed;
  mu_Rect box;
  mu_Vec2 line[2];
  int x0, x1, cx_px, capw;

  if (!ctx || !p) { return; }
  plot_accum(p, cx - half_w, min);
  plot_accum(p, cx + half_w, max);
  plot_accum(p, cx, q1);
  plot_accum(p, cx, q3);

  if (!plot_map(p, cx - half_w, med, &left)) { return; }
  if (!plot_map(p, cx + half_w, med, &right)) { return; }
  if (!plot_map(p, cx, q1, &yq1)) { return; }
  if (!plot_map(p, cx, q3, &yq3)) { return; }
  if (!plot_map(p, cx, min, &ymin)) { return; }
  if (!plot_map(p, cx, max, &ymax)) { return; }
  if (!plot_map(p, cx, med, &ymed)) { return; }

  x0 = mu_min(left.x, right.x);
  x1 = mu_max(left.x, right.x);
  cx_px = (x0 + x1) / 2;

  /* interquartile box */
  box = mu_rect(x0, mu_min(yq1.y, yq3.y), x1 - x0 + 1,
                abs(yq3.y - yq1.y) + 1);
  mu_draw_rect(ctx, box, fill);
  mu_draw_box(ctx, box, outline);

  /* median across the box */
  line[0] = mu_vec2(x0, ymed.y);
  line[1] = mu_vec2(x1, ymed.y);
  mu_draw_line(ctx, line, 2, outline);

  /* whiskers: q1 down to the minimum and q3 up to the maximum, so the
  ** line never cuts through the box interior */
  line[0] = mu_vec2(cx_px, ymin.y);
  line[1] = mu_vec2(cx_px, yq1.y);
  mu_draw_line(ctx, line, 2, outline);
  line[0] = mu_vec2(cx_px, yq3.y);
  line[1] = mu_vec2(cx_px, ymax.y);
  mu_draw_line(ctx, line, 2, outline);

  capw = (x1 - x0) / 4;
  line[0] = mu_vec2(cx_px - capw, ymin.y);
  line[1] = mu_vec2(cx_px + capw, ymin.y);
  mu_draw_line(ctx, line, 2, outline);
  line[0] = mu_vec2(cx_px - capw, ymax.y);
  line[1] = mu_vec2(cx_px + capw, ymax.y);
  mu_draw_line(ctx, line, 2, outline);
}


/* some callers draw their own geometry (e.g. candlesticks) but still want
** the legend; this registers an entry without emitting anything */
void mu_plot_legend(mu_Plot *p, mu_Color color, const char *label) {
  if (!p) { return; }
  plot_entry_add(p, color, label);
}


void mu_plot_end(mu_Context *ctx, mu_Plot *p) {
  /* only pop the clip rect when begin actually pushed it */
  if (!ctx || !p || !p->active) { return; }
  plot_draw_legend(ctx, p);
  if (p->box_zoom) {
    int x0 = mu_min(p->drag_start.x, ctx->mouse_pos.x);
    int y0 = mu_min(p->drag_start.y, ctx->mouse_pos.y);
    int w = abs(ctx->mouse_pos.x - p->drag_start.x);
    int h = abs(ctx->mouse_pos.y - p->drag_start.y);
    mu_draw_box(ctx, mu_rect(x0, y0, w + 1, h + 1), p->axis);
  }
  mu_pop_clip_rect(ctx);
  p->active = 0;
}


/*============================================================================
** transforms
**============================================================================*/

mu_Vec2 mu_plot_to_screen(const mu_Plot *p, double x, double y) {
  mu_Vec2 res = mu_vec2(p->area.x, p->area.y + p->area.h - 1);
  double f;
  if (plot_axis_frac(&p->x, x, &f)) {
    res.x += plot_round(f * (p->area.w - 1));
  }
  if (plot_axis_frac(&p->y, y, &f)) {
    res.y -= plot_round(f * (p->area.h - 1));
  }
  return res;
}


void mu_plot_to_data(const mu_Plot *p, int sx, int sy, double *x, double *y) {
  double fx = p->area.w > 1 ? (sx - p->area.x) / (double) (p->area.w - 1) : 0.0;
  double fy = p->area.h > 1
    ? (p->area.y + p->area.h - 1 - sy) / (double) (p->area.h - 1)
    : 0.0;
  if (x) { *x = plot_axis_value(&p->x, fx); }
  if (y) { *y = plot_axis_value(&p->y, fy); }
}