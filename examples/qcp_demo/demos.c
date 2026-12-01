/*
** QCustomPlot-style demo tabs.
**
** Each tab owns a static mu_Plot plus its static sample arrays and exposes a
** setup function (called on tab switch) and a draw function (called every
** frame with the canvas rect). The window layout is shared by all tabs: two
** rows of tab buttons, a 420 px canvas and a one-line status row.
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <SDL2/SDL.h>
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

#define QCP_PI 3.14159265358979323846


/* deterministic pseudo-random value in [0, 1) from a small LCG */
static double qcp_rand(unsigned int *seed) {
  *seed = *seed * 1664525u + 1013904223u;
  return (*seed >> 8) / 16777216.0;
}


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


/*============================================================================
** Bars tab (4 categories x 2 grouped series)
**============================================================================*/

#define BARS_COUNT  4
#define BARS_WIDTH  0.36   /* bar width in data units */
#define BARS_OFFSET 0.19   /* shift of one series from the category center */

static mu_Plot bars_plot;
static double bars_cat[BARS_COUNT] = { 1.0, 2.0, 3.0, 4.0 };
static double bars_x_a[BARS_COUNT];
static double bars_x_b[BARS_COUNT];
static double bars_a[BARS_COUNT] = { 3.0, 5.5, 2.5, 6.0 };
static double bars_b[BARS_COUNT] = { 4.0, 3.0, 6.5, 4.5 };


static void bars_setup(void) {
  int i;
  for (i = 0; i < BARS_COUNT; i++) {
    bars_x_a[i] = bars_cat[i] - BARS_OFFSET;
    bars_x_b[i] = bars_cat[i] + BARS_OFFSET;
  }
  mu_plot_init(&bars_plot);
  mu_plot_reset_bounds(&bars_plot);
  mu_plot_set_mode(&bars_plot, MU_PLOT_X, MU_PLOT_LINEAR);
  mu_plot_set_mode(&bars_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  /* categories sit at x = 1..4 and the linear ticker labels those integer
  ** positions horizontally. QCustomPlot rotates its categorical bar labels
  ** by about 60 degrees; the quarter-turn text support cannot express that,
  ** so this replica keeps the category labels horizontal. */
  mu_plot_set_range(&bars_plot, MU_PLOT_X, 0.4, 4.6);
  mu_plot_set_range(&bars_plot, MU_PLOT_Y, 0.0, 8.0);
  mu_plot_set_label(&bars_plot, MU_PLOT_X, "category");
  mu_plot_set_label(&bars_plot, MU_PLOT_Y, "value");
  mu_plot_set_auto_fit(&bars_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&bars_plot, MU_PLOT_Y, 0);
}


static void bars_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  const mu_Color fill_a = mu_color(60, 170, 90, 140);
  const mu_Color line_a = mu_color(25, 110, 55, 255);
  const mu_Color fill_b = mu_color(70, 120, 210, 140);
  const mu_Color line_b = mu_color(30, 70, 150, 255);

  status[0] = '\0';
  if (!mu_plot_begin(ctx, &bars_plot, canvas)) { return; }

  mu_plot_bars(ctx, &bars_plot, bars_x_a, bars_a, BARS_COUNT, BARS_WIDTH,
    fill_a, line_a, "Series A");
  mu_plot_bars(ctx, &bars_plot, bars_x_b, bars_b, BARS_COUNT, BARS_WIDTH,
    fill_b, line_b, "Series B");

  if (mu_mouse_over(ctx, bars_plot.area)) {
    double dx, dy;
    mu_plot_to_data(&bars_plot, ctx->mouse_pos.x, ctx->mouse_pos.y, &dx, &dy);
    snprintf(status, status_size, "cursor: (%.2f, %.2f)", dx, dy);
  }

  mu_plot_end(ctx, &bars_plot);
}


/*============================================================================
** Candlestick tab (daily OHLC bars on an epoch-time x axis)
**============================================================================*/

#define CANDLE_COUNT 28
#define CANDLE_DAY   86400.0              /* one day in epoch seconds */
#define CANDLE_START 1704067200.0         /* 2024-01-01 00:00:00 UTC */

static mu_Plot candle_plot;
static double candle_time[CANDLE_COUNT];
static double candle_open[CANDLE_COUNT];
static double candle_close[CANDLE_COUNT];
static double candle_high[CANDLE_COUNT];
static double candle_low[CANDLE_COUNT];


static void candlestick_setup(void) {
  unsigned int seed = 20240101u;
  double price = 100.0;
  double lo = 0.0, hi = 0.0;
  int i;

  for (i = 0; i < CANDLE_COUNT; i++) {
    double o = price;
    double c = o + (qcp_rand(&seed) - 0.48) * 5.0;
    double h = mu_max(o, c) + qcp_rand(&seed) * 1.8;
    double l = mu_min(o, c) - qcp_rand(&seed) * 1.8;
    candle_time[i] = CANDLE_START + (i + 0.5) * CANDLE_DAY;
    candle_open[i] = o;
    candle_close[i] = c;
    candle_high[i] = h;
    candle_low[i] = l;
    price = c;
    if (i == 0 || l < lo) { lo = l; }
    if (i == 0 || h > hi) { hi = h; }
  }

  mu_plot_init(&candle_plot);
  mu_plot_reset_bounds(&candle_plot);
  mu_plot_set_mode(&candle_plot, MU_PLOT_X, MU_PLOT_TIME);
  mu_plot_set_mode(&candle_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  mu_plot_set_range(&candle_plot, MU_PLOT_X,
    CANDLE_START, CANDLE_START + CANDLE_COUNT * CANDLE_DAY);
  mu_plot_set_range(&candle_plot, MU_PLOT_Y, lo - 2.0, hi + 2.0);
  mu_plot_set_label(&candle_plot, MU_PLOT_X, "date");
  mu_plot_set_label(&candle_plot, MU_PLOT_Y, "price");
  mu_plot_set_auto_fit(&candle_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&candle_plot, MU_PLOT_Y, 0);
}


static void candlestick_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  const mu_Color up = mu_color(40, 160, 70, 255);
  const mu_Color up_edge = mu_color(20, 100, 40, 255);
  const mu_Color down = mu_color(200, 60, 60, 255);
  const mu_Color down_edge = mu_color(140, 30, 30, 255);
  const double half_w = CANDLE_DAY * 0.3;
  int i;

  status[0] = '\0';
  if (!mu_plot_begin(ctx, &candle_plot, canvas)) { return; }

  for (i = 0; i < CANDLE_COUNT; i++) {
    double t = candle_time[i];
    double xs[2] = { t, t };
    double ys[2] = { candle_low[i], candle_high[i] };
    int rising = candle_close[i] >= candle_open[i];
    mu_Color body_color = rising ? up : down;
    mu_Color edge_color = rising ? up_edge : down_edge;
    mu_Vec2 a, b;
    mu_Rect body;

    /* high-low wick; the two-point line also feeds the fit data bounds */
    mu_plot_line(ctx, &candle_plot, xs, ys, 2, body_color, 1,
      MU_PLOT_STYLE_LINE, NULL);

    a = mu_plot_to_screen(&candle_plot, t - half_w, candle_open[i]);
    b = mu_plot_to_screen(&candle_plot, t + half_w, candle_close[i]);
    body.x = mu_min(a.x, b.x);
    body.y = mu_min(a.y, b.y);
    body.w = abs(b.x - a.x) + 1;
    body.h = abs(b.y - a.y) + 1;
    mu_draw_rect(ctx, body, body_color);
    mu_draw_box(ctx, body, edge_color);
  }

  /* the candle colors are not tied to a single series call, so the two
  ** legend entries are registered explicitly */
  mu_plot_legend(&candle_plot, up, "Up");
  mu_plot_legend(&candle_plot, down, "Down");

  if (mu_mouse_over(ctx, candle_plot.area)) {
    double dx, dy;
    mu_plot_to_data(&candle_plot, ctx->mouse_pos.x, ctx->mouse_pos.y,
      &dx, &dy);
    snprintf(status, status_size, "cursor: price %.2f", dy);
  }

  mu_plot_end(ctx, &candle_plot);
}


/*============================================================================
** Line Style tab (one dataset drawn with the five line styles)
**============================================================================*/

#define LINE_STYLE_COUNT 8

static mu_Plot line_style_plot;
static double line_style_x[LINE_STYLE_COUNT] = { 1, 2, 3, 4, 5, 6, 7, 8 };
static double line_style_y[LINE_STYLE_COUNT] =
  { 3.0, 6.0, 4.5, 8.0, 5.5, 9.0, 6.5, 9.5 };


static void line_style_setup(void) {
  mu_plot_init(&line_style_plot);
  mu_plot_reset_bounds(&line_style_plot);
  mu_plot_set_mode(&line_style_plot, MU_PLOT_X, MU_PLOT_LINEAR);
  mu_plot_set_mode(&line_style_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  mu_plot_set_range(&line_style_plot, MU_PLOT_X, 0.0, 9.0);
  mu_plot_set_range(&line_style_plot, MU_PLOT_Y, 0.0, 10.0);
  mu_plot_set_label(&line_style_plot, MU_PLOT_X, "x");
  mu_plot_set_label(&line_style_plot, MU_PLOT_Y, "y");
  mu_plot_set_auto_fit(&line_style_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&line_style_plot, MU_PLOT_Y, 0);
}


static void line_style_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  static const struct {
    int style;
    const char *label;
    mu_Color color;
  } series[] = {
    { MU_PLOT_STYLE_LINE,        "Line",        { 200, 40, 40, 255 } },
    { MU_PLOT_STYLE_STEP_LEFT,   "Step Left",   { 40, 140, 60, 255 } },
    { MU_PLOT_STYLE_STEP_RIGHT,  "Step Right",  { 40, 90, 200, 255 } },
    { MU_PLOT_STYLE_STEP_CENTER, "Step Center", { 210, 130, 20, 255 } },
    { MU_PLOT_STYLE_IMPULSE,     "Impulse",     { 140, 60, 170, 255 } }
  };
  int i;

  status[0] = '\0';
  if (!mu_plot_begin(ctx, &line_style_plot, canvas)) { return; }

  for (i = 0; i < (int) (sizeof(series) / sizeof(series[0])); i++) {
    mu_plot_line(ctx, &line_style_plot, line_style_x, line_style_y,
      LINE_STYLE_COUNT, series[i].color, 2, series[i].style,
      series[i].label);
  }

  if (mu_mouse_over(ctx, line_style_plot.area)) {
    double dx, dy;
    mu_plot_to_data(&line_style_plot, ctx->mouse_pos.x, ctx->mouse_pos.y,
      &dx, &dy);
    snprintf(status, status_size, "cursor: (%.2f, %.2f)", dx, dy);
  }

  mu_plot_end(ctx, &line_style_plot);
}


/*============================================================================
** Realtime tab (two scrolling series over a rolling ~8 s window)
**============================================================================*/

#define RT_POINTS 300
#define RT_WINDOW 8.0    /* seconds shown on the x axis */
#define RT_STEP   0.025  /* 40 Hz sample spacing: 300 points = 7.5 s */

static mu_Plot realtime_plot;
static double rt_time[RT_POINTS];
static double rt_walk[RT_POINTS];
static double rt_sine[RT_POINTS];
static int rt_start;              /* index of the oldest ring sample */
static int rt_count;              /* number of valid ring samples */
static unsigned int rt_seed;
static int rt_have_last;
static Uint32 rt_last_ms;
static double rt_residual;        /* elapsed time not yet turned into samples */
static double rt_clock;           /* seconds since setup */
static double rt_epoch;           /* epoch seconds added for TIME labels */
static double rt_walk_value;


static void realtime_append(double t, double walk, double sine) {
  int idx;
  if (rt_count == RT_POINTS) {
    rt_start = (rt_start + 1) % RT_POINTS;
    rt_count--;
  }
  idx = (rt_start + rt_count) % RT_POINTS;
  rt_time[idx] = t;
  rt_walk[idx] = walk;
  rt_sine[idx] = sine;
  rt_count++;
}


static void realtime_advance(void) {
  Uint32 now_ms = SDL_GetTicks();
  double elapsed;
  if (!rt_have_last) {
    rt_have_last = 1;
    rt_last_ms = now_ms;
    realtime_append(rt_epoch + rt_clock, rt_walk_value, 0.0);
    return;
  }
  elapsed = (now_ms - rt_last_ms) / 1000.0;
  rt_last_ms = now_ms;
  if (elapsed < 0.0) { elapsed = 0.0; }
  if (elapsed > 1.0) { elapsed = 1.0; } /* skip a long stall */
  rt_residual += elapsed;
  while (rt_residual >= RT_STEP) {
    rt_residual -= RT_STEP;
    rt_clock += RT_STEP;
    rt_walk_value += (qcp_rand(&rt_seed) - 0.5) * 0.35;
    if (rt_walk_value > 3.0) { rt_walk_value = 3.0; }
    if (rt_walk_value < -3.0) { rt_walk_value = -3.0; }
    realtime_append(rt_epoch + rt_clock, rt_walk_value,
      sin(2.0 * QCP_PI * rt_clock / 4.0) * 2.0);
  }
}


/* copy the ring into chronological order for the polyline emitter */
static int realtime_collect(double *ts, double *walk, double *sine) {
  int i;
  for (i = 0; i < rt_count; i++) {
    int idx = (rt_start + i) % RT_POINTS;
    ts[i] = rt_time[idx];
    walk[i] = rt_walk[idx];
    sine[i] = rt_sine[idx];
  }
  return rt_count;
}


static void realtime_setup(void) {
  double now = (double) time(NULL);
  mu_plot_init(&realtime_plot);
  mu_plot_reset_bounds(&realtime_plot);
  mu_plot_set_mode(&realtime_plot, MU_PLOT_X, MU_PLOT_TIME);
  mu_plot_set_mode(&realtime_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  mu_plot_set_label(&realtime_plot, MU_PLOT_X, "time");
  mu_plot_set_label(&realtime_plot, MU_PLOT_Y, "value");
  mu_plot_set_auto_fit(&realtime_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&realtime_plot, MU_PLOT_Y, 0);
  mu_plot_set_range(&realtime_plot, MU_PLOT_X, now - RT_WINDOW, now);
  mu_plot_set_range(&realtime_plot, MU_PLOT_Y, -4.0, 4.0);
  rt_start = 0;
  rt_count = 0;
  rt_seed = 20240501u;
  rt_have_last = 0;
  rt_last_ms = 0;
  rt_residual = 0.0;
  rt_clock = 0.0;
  rt_epoch = now;
  rt_walk_value = 0.0;
}


static void realtime_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  double ts[RT_POINTS], walk[RT_POINTS], sine[RT_POINTS];
  double lo = 0.0, hi = 0.0, pad, now;
  int n, i;

  realtime_advance();
  n = realtime_collect(ts, walk, sine);

  status[0] = '\0';
  if (n > 0) { lo = hi = walk[0]; }
  for (i = 0; i < n; i++) {
    if (walk[i] < lo) { lo = walk[i]; }
    if (walk[i] > hi) { hi = walk[i]; }
    if (sine[i] < lo) { lo = sine[i]; }
    if (sine[i] > hi) { hi = sine[i]; }
  }
  pad = (hi - lo) * 0.1;
  if (pad < 0.5) { pad = 0.5; }

  /* the rolling window owns both ranges and re-sets them from the live data
  ** every frame; pan/zoom therefore never sticks on this tab */
  now = rt_epoch + rt_clock;
  mu_plot_set_range(&realtime_plot, MU_PLOT_X, now - RT_WINDOW, now);
  mu_plot_set_range(&realtime_plot, MU_PLOT_Y, lo - pad, hi + pad);

  if (!mu_plot_begin(ctx, &realtime_plot, canvas)) { return; }

  if (n > 1) {
    mu_plot_line(ctx, &realtime_plot, ts, walk, n,
      mu_color(30, 110, 220, 255), 1, MU_PLOT_STYLE_LINE, "Random walk");
    mu_plot_line(ctx, &realtime_plot, ts, sine, n,
      mu_color(220, 90, 40, 255), 2, MU_PLOT_STYLE_LINE, "Sine");
  }
  if (n > 0) {
    snprintf(status, status_size, "live: walk %.2f  sine %.2f",
      walk[n - 1], sine[n - 1]);
  }

  mu_plot_end(ctx, &realtime_plot);
}


/*============================================================================
** Sinc Scatter tab (y = sin(x)/x, thin line plus disc markers)
**============================================================================*/

#define SINC_SAMPLES   300
#define SINC_MAX_MARKS ((SINC_SAMPLES + 1) / 2)  /* stride >= 2 caps the count */

static mu_Plot sinc_plot;
static double sinc_x[SINC_SAMPLES];
static double sinc_y[SINC_SAMPLES];


static void sinc_setup(void) {
  int i;
  for (i = 0; i < SINC_SAMPLES; i++) {
    double x = -15.0 + 30.0 * i / (SINC_SAMPLES - 1);
    sinc_x[i] = x;
    sinc_y[i] = fabs(x) < 1e-12 ? 1.0 : sin(x) / x;
  }
  mu_plot_init(&sinc_plot);
  mu_plot_reset_bounds(&sinc_plot);
  mu_plot_set_mode(&sinc_plot, MU_PLOT_X, MU_PLOT_LINEAR);
  mu_plot_set_mode(&sinc_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  mu_plot_set_range(&sinc_plot, MU_PLOT_X, -15.5, 15.5);
  mu_plot_set_range(&sinc_plot, MU_PLOT_Y, -1.15, 1.15);
  mu_plot_set_label(&sinc_plot, MU_PLOT_X, "x");
  mu_plot_set_label(&sinc_plot, MU_PLOT_Y, "y");
  mu_plot_set_auto_fit(&sinc_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&sinc_plot, MU_PLOT_Y, 0);
}


/* Every disc marker goes into a single triangle array that is emitted as ONE
** MU_COMMAND_TRIANGLES command: each marker is an 8-gon triangle fan (8
** triangles = 24 vertices), so SINC_MAX_MARKS markers cost at most
** 32 + 8 * 24 * SINC_MAX_MARKS = ~28.8 KB of the 256 KB command buffer. */
static void sinc_draw_markers(mu_Context *ctx, const mu_Plot *p,
  const double *xs, const double *ys, int n, int stride, int radius,
  mu_Color color)
{
  mu_Vec2 tris[SINC_MAX_MARKS * 24];
  int count = 0, i, k;

  for (i = 0; i < n; i += stride) {
    mu_Vec2 sp = mu_plot_to_screen(p, xs[i], ys[i]);
    for (k = 0; k < 8; k++) {
      double a0 = k * QCP_PI / 4.0;
      double a1 = (k + 1) * QCP_PI / 4.0;
      tris[count++] = sp;
      tris[count++] = mu_vec2(sp.x + (int) floor(cos(a0) * radius + 0.5),
                              sp.y + (int) floor(sin(a0) * radius + 0.5));
      tris[count++] = mu_vec2(sp.x + (int) floor(cos(a1) * radius + 0.5),
                              sp.y + (int) floor(sin(a1) * radius + 0.5));
    }
  }
  if (count >= 3) { mu_draw_triangles(ctx, tris, count, color); }
}


static void sinc_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  double px_per_sample;
  int stride;

  status[0] = '\0';
  if (!mu_plot_begin(ctx, &sinc_plot, canvas)) { return; }

  mu_plot_line(ctx, &sinc_plot, sinc_x, sinc_y, SINC_SAMPLES,
    mu_color(60, 120, 200, 255), 1, MU_PLOT_STYLE_LINE, "Sinc");

  /* about one marker per 4-6 px along the curve */
  px_per_sample = (double) (sinc_plot.area.w - 1) / (SINC_SAMPLES - 1);
  stride = px_per_sample > 0.0 ? (int) (5.0 / px_per_sample + 0.5) : 1;
  if (stride < 2) { stride = 2; }
  sinc_draw_markers(ctx, &sinc_plot, sinc_x, sinc_y, SINC_SAMPLES, stride, 2,
    mu_color(200, 70, 50, 255));

  if (mu_mouse_over(ctx, sinc_plot.area)) {
    double dx, dy;
    mu_plot_to_data(&sinc_plot, ctx->mouse_pos.x, ctx->mouse_pos.y,
      &dx, &dy);
    snprintf(status, status_size, "cursor: (%.2f, %.2f)", dx, dy);
  }

  mu_plot_end(ctx, &sinc_plot);
}


/*============================================================================
** Date tab (10 points over ~8 months on a TIME x axis)
**============================================================================*/

#define DATE_COUNT 10
#define DATE_STEP  (27.0 * 86400.0)   /* ~27 days between samples */
#define DATE_START 1704067200.0       /* 2024-01-01 00:00:00 UTC */

static mu_Plot date_plot;
static double date_time[DATE_COUNT];
static double date_value[DATE_COUNT] =
  { 3.2, 4.1, 3.6, 5.0, 4.4, 5.8, 5.1, 6.3, 5.7, 6.9 };
static const char *date_months[12] = {
  "Jan", "Feb", "Mar", "Apr", "May", "Jun",
  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};


static void date_setup(void) {
  int i;
  for (i = 0; i < DATE_COUNT; i++) {
    date_time[i] = DATE_START + i * DATE_STEP;
  }
  mu_plot_init(&date_plot);
  mu_plot_reset_bounds(&date_plot);
  mu_plot_set_mode(&date_plot, MU_PLOT_X, MU_PLOT_TIME);
  mu_plot_set_mode(&date_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  /* over an eight-month span the shared ticker picks 30-day steps and prints
  ** the month/year ("3 Mar" style labels appear for the shorter spans of the
  ** candlestick and realtime tabs) */
  mu_plot_set_range(&date_plot, MU_PLOT_X, DATE_START - DATE_STEP * 0.4,
    DATE_START + (DATE_COUNT - 1) * DATE_STEP + DATE_STEP * 0.4);
  mu_plot_set_range(&date_plot, MU_PLOT_Y, 2.0, 8.0);
  mu_plot_set_label(&date_plot, MU_PLOT_X, "date");
  mu_plot_set_label(&date_plot, MU_PLOT_Y, "value");
  mu_plot_set_auto_fit(&date_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&date_plot, MU_PLOT_Y, 0);
}


/* vertical dashed "now" marker: a run of short 2-point polylines */
static void date_draw_now_marker(mu_Context *ctx, const mu_Plot *p, double t,
  mu_Color color)
{
  mu_Vec2 top = mu_plot_to_screen(p, t, p->y.max);
  mu_Vec2 bottom = mu_plot_to_screen(p, t, p->y.min);
  int y0 = mu_min(top.y, bottom.y);
  int y1 = mu_max(top.y, bottom.y);
  int y;

  for (y = y0; y < y1; y += 8) {
    mu_Vec2 dash[2];
    dash[0] = mu_vec2(top.x, y);
    dash[1] = mu_vec2(top.x, mu_min(y + 4, y1));
    mu_draw_line(ctx, dash, 2, color);
  }
}


static void date_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  double now = date_time[DATE_COUNT - 1];

  status[0] = '\0';
  if (!mu_plot_begin(ctx, &date_plot, canvas)) { return; }

  /* the marker goes first so the series stays on top of it */
  date_draw_now_marker(ctx, &date_plot, now, mu_color(190, 70, 60, 255));

  mu_plot_line(ctx, &date_plot, date_time, date_value, DATE_COUNT,
    mu_color(40, 90, 200, 255), 2, MU_PLOT_STYLE_LINE, "Date");
  mu_plot_scatter(ctx, &date_plot, date_time, date_value, DATE_COUNT,
    mu_color(30, 60, 150, 255), MU_PLOT_SHAPE_DISC, 7, NULL);

  if (mu_mouse_over(ctx, date_plot.area)) {
    double dx, dy;
    time_t tt;
    struct tm *tmv;
    mu_plot_to_data(&date_plot, ctx->mouse_pos.x, ctx->mouse_pos.y,
      &dx, &dy);
    tt = (time_t) dx;
    tmv = gmtime(&tt);
    if (tmv) {
      snprintf(status, status_size, "cursor: %d %s, value %.2f",
        tmv->tm_mday, date_months[tmv->tm_mon], dy);
    }
  }

  mu_plot_end(ctx, &date_plot);
}


/*============================================================================
** Statistical Box tab (four box-and-whisker samples)
**============================================================================*/

#define STAT_COUNT   4
#define STAT_HALF_W  0.28
#define STAT_OUTLIERS 3

typedef struct {
  double min, q1, med, q3, max;
} stat_Sample;

static mu_Plot stat_plot;
static const stat_Sample stat_samples[STAT_COUNT] = {
  { 1.2, 2.8, 3.6, 4.4, 6.5 },
  { 2.0, 3.4, 4.5, 5.8, 8.0 },
  { 0.8, 2.2, 3.0, 4.1, 5.6 },
  { 2.4, 4.0, 5.2, 6.4, 9.0 }
};
static double stat_out_x[STAT_OUTLIERS] = { 2.0, 3.0, 4.0 };
static double stat_out_y[STAT_OUTLIERS] = { 8.9, 0.3, 9.7 };


static void statistical_setup(void) {
  mu_plot_init(&stat_plot);
  mu_plot_reset_bounds(&stat_plot);
  mu_plot_set_mode(&stat_plot, MU_PLOT_X, MU_PLOT_LINEAR);
  mu_plot_set_mode(&stat_plot, MU_PLOT_Y, MU_PLOT_LINEAR);
  /* categories sit at x = 1..4, so the linear ticker labels them 1, 2, 3, 4 */
  mu_plot_set_range(&stat_plot, MU_PLOT_X, 0.4, 4.6);
  mu_plot_set_range(&stat_plot, MU_PLOT_Y, 0.0, 11.0);
  mu_plot_set_label(&stat_plot, MU_PLOT_X, "sample");
  mu_plot_set_label(&stat_plot, MU_PLOT_Y, "value");
  mu_plot_set_auto_fit(&stat_plot, MU_PLOT_X, 0);
  mu_plot_set_auto_fit(&stat_plot, MU_PLOT_Y, 0);
}


static void statistical_draw(mu_Context *ctx, mu_Rect canvas, char *status,
  int status_size)
{
  const mu_Color fill = mu_color(70, 120, 210, 90);
  const mu_Color outline = mu_color(30, 70, 160, 255);
  int i;

  status[0] = '\0';
  if (!mu_plot_begin(ctx, &stat_plot, canvas)) { return; }

  for (i = 0; i < STAT_COUNT; i++) {
    double cx = (double) (i + 1);
    mu_Vec2 a, b, thick[2];

    mu_plot_stat_box(ctx, &stat_plot, cx, STAT_HALF_W,
      stat_samples[i].min, stat_samples[i].q1, stat_samples[i].med,
      stat_samples[i].q3, stat_samples[i].max, fill, outline);

    /* a second 1-px line one pixel below the module's median line: the two
    ** stacked lines read as the thick median of the QCustomPlot box */
    a = mu_plot_to_screen(&stat_plot, cx - STAT_HALF_W, stat_samples[i].med);
    b = mu_plot_to_screen(&stat_plot, cx + STAT_HALF_W, stat_samples[i].med);
    thick[0] = mu_vec2(a.x, a.y + 1);
    thick[1] = mu_vec2(b.x, b.y + 1);
    mu_draw_line(ctx, thick, 2, outline);
  }

  /* outlier discs drawn through the scatter path (one triangle command) */
  mu_plot_scatter(ctx, &stat_plot, stat_out_x, stat_out_y, STAT_OUTLIERS,
    outline, MU_PLOT_SHAPE_DISC, 5, NULL);
  mu_plot_legend(&stat_plot, fill, "Samples");

  if (mu_mouse_over(ctx, stat_plot.area)) {
    double dx, dy;
    mu_plot_to_data(&stat_plot, ctx->mouse_pos.x, ctx->mouse_pos.y,
      &dx, &dy);
    snprintf(status, status_size, "cursor: sample %.2f, value %.2f", dx, dy);
  }

  mu_plot_end(ctx, &stat_plot);
}


static const qcp_Tab tabs[] = {
  { "quadratic", "Quadratic", quadratic_setup, quadratic_draw },
  { "bars", "Bars", bars_setup, bars_draw },
  { "candlestick", "Candlestick", candlestick_setup, candlestick_draw },
  { "line_style", "Line Style", line_style_setup, line_style_draw },
  { "realtime", "Realtime", realtime_setup, realtime_draw },
  { "sinc_scatter", "Sinc Scatter", sinc_setup, sinc_draw },
  { "date", "Date", date_setup, date_draw },
  { "statistical", "Statistical", statistical_setup, statistical_draw }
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