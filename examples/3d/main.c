/*
** 3D demo: rotating cube + a cone + RGB axes, switchable cameras, free-fly
** mouse-look, a live status bar (FPS / CPU / RAM / GPU) and an event log.
**
** Renders the 3D scene with OpenGL **fixed-function** (immediate mode), then
** overlays a microui panel for: camera switching, rotation speed, axis toggle.
** microui only produces the 2D overlay; the 3D geometry is drawn directly.
**
** Controls:
**   click 3D view (outside the panels) -> enter mouse-look (fly camera)
**   W/A/S/D move        , move mouse = look around
**   ESC                 -> release mouse-look (panels become clickable again)
**   close window (X)    -> quit
**
** Status metrics are Windows-specific (GetSystemTimes / GlobalMemoryStatusEx /
** GetProcessMemoryInfo / PDH "GPU Engine" counters); they need -lpsapi -lpdh.
** NOTE: microui's bundled font atlas (atlas.inl) is ASCII-only (no CJK glyphs),
** so all on-screen text is kept ASCII to avoid rendering garbage.
**
** Build (from project root):
**   python scripts/build.py 3d     (or: build.py all)
** Run:
**   ./bin/microui_3d_demo.exe
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <pdh.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "microui.h"
#include "atlas.inl"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

typedef struct { float x, y, z; } v3;

static int width  = 900;
static int height = 600;
static SDL_Window *window;

/* shared scene state (file scope, updated by UI + events) */
static int   cam = 0;          /* 0..3 fixed cameras, 4 = free-fly (FLY_CAM) */
static int   fly_active = 0;   /* mouse captured for free-fly look */
static v3    fly_eye;          /* free-fly eye position */
static float fly_yaw = 0.0f, fly_pitch = 0.0f;
static int   show_axes = 1;
static float spin_speed = 45.0f;   /* cube rotation, degrees / second */
static float angle = 0.0f;
static mu_Rect ui_rect     = { 10,  10, 260, 360 };  /* camera panel (click routing) */
static mu_Rect events_rect = { 280, 10, 340, 300 };  /* event log panel */

#define STATUS_BAR_H 26

/* ---- status-bar metrics ---- */
static float fps_ema = 0.0f;        /* smoothed FPS */
static float cpu_usage = 0.0f;      /* total CPU % (GetSystemTimes delta) */
static ULONGLONG cpu_idle = 0, cpu_total = 0;
static MEMORYSTATUSEX mem_stat;
static SIZE_T prog_ws = 0;          /* this process working-set bytes */
static int   gpu_ok = 0;
static float gpu_usage = 0.0f;
static PDH_HQUERY   gpu_query;
static PDH_HCOUNTER gpu_counter;
static Uint64 metrics_last = 0;

/* ---- event log ---- */
#define MAX_EVENTS 64
static char events[MAX_EVENTS][160];
static int  ev_count = 0;
static int  last_cam_log = 0, last_fly_log = 0, last_axes_log = 1;
static float last_speed_log = 45.0f;
static Uint64 start_ticks = 0;

/* ============================================================================
** 2D overlay renderer (quad batching, from microui's demo/renderer.c style)
** ============================================================================ */

#define BUFFER_SIZE 16384
static GLfloat   tex_buf[BUFFER_SIZE *  8];
static GLfloat  vert_buf[BUFFER_SIZE *  8];
static GLubyte color_buf[BUFFER_SIZE * 16];
static GLuint  index_buf[BUFFER_SIZE *  6];
static int buf_idx;

static void r_init(void) {
  window = SDL_CreateWindow("microui 3D demo", SDL_WINDOWPOS_UNDEFINED,
                            SDL_WINDOWPOS_UNDEFINED, width, height,
                            SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
  SDL_GL_CreateContext(window);

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_SCISSOR_TEST);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glEnableClientState(GL_COLOR_ARRAY);

  GLuint id;
  glGenTextures(1, &id);
  glBindTexture(GL_TEXTURE_2D, id);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, ATLAS_WIDTH, ATLAS_HEIGHT, 0,
               GL_ALPHA, GL_UNSIGNED_BYTE, atlas_texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

static void flush(void) {
  if (buf_idx == 0) { return; }
  glViewport(0, 0, width, height);
  glEnable(GL_TEXTURE_2D);
  glMatrixMode(GL_PROJECTION);
  glPushMatrix(); glLoadIdentity();
  glOrtho(0.0f, width, height, 0.0f, -1.0f, +1.0f);
  glMatrixMode(GL_MODELVIEW);
  glPushMatrix(); glLoadIdentity();

  glTexCoordPointer(2, GL_FLOAT, 0, tex_buf);
  glVertexPointer(2, GL_FLOAT, 0, vert_buf);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, color_buf);
  glDrawElements(GL_TRIANGLES, buf_idx * 6, GL_UNSIGNED_INT, index_buf);

  glMatrixMode(GL_MODELVIEW); glPopMatrix();
  glMatrixMode(GL_PROJECTION); glPopMatrix();
  buf_idx = 0;
}

static void push_quad(mu_Rect dst, mu_Rect src, mu_Color color) {
  if (buf_idx == BUFFER_SIZE) { flush(); }
  int t = buf_idx * 8, c = buf_idx * 16, e = buf_idx * 4, ix = buf_idx * 6;
  buf_idx++;

  float x = src.x / (float) ATLAS_WIDTH;
  float y = src.y / (float) ATLAS_HEIGHT;
  float w = src.w / (float) ATLAS_WIDTH;
  float h = src.h / (float) ATLAS_HEIGHT;
  tex_buf[t+0]=x;     tex_buf[t+1]=y;
  tex_buf[t+2]=x+w;   tex_buf[t+3]=y;
  tex_buf[t+4]=x;     tex_buf[t+5]=y+h;
  tex_buf[t+6]=x+w;   tex_buf[t+7]=y+h;

  vert_buf[t+0]=dst.x;           vert_buf[t+1]=dst.y;
  vert_buf[t+2]=dst.x+dst.w;     vert_buf[t+3]=dst.y;
  vert_buf[t+4]=dst.x;           vert_buf[t+5]=dst.y+dst.h;
  vert_buf[t+6]=dst.x+dst.w;     vert_buf[t+7]=dst.y+dst.h;

  memcpy(color_buf+c+ 0, &color, 4);
  memcpy(color_buf+c+ 4, &color, 4);
  memcpy(color_buf+c+ 8, &color, 4);
  memcpy(color_buf+c+12, &color, 4);

  index_buf[ix+0]=e+0; index_buf[ix+1]=e+1; index_buf[ix+2]=e+2;
  index_buf[ix+3]=e+2; index_buf[ix+4]=e+3; index_buf[ix+5]=e+1;
}

static void r_draw_rect(mu_Rect rect, mu_Color color) {
  push_quad(rect, atlas[ATLAS_WHITE], color);
}
static void r_draw_text(const char *text, mu_Vec2 pos, mu_Color color) {
  mu_Rect dst = { pos.x, pos.y, 0, 0 };
  for (const char *p = text; *p; p++) {
    if ((*p & 0xc0) == 0x80) { continue; }
    int chr = (unsigned char) *p < 127 ? (unsigned char) *p : 127;
    mu_Rect src = atlas[ATLAS_FONT + chr];
    dst.w = src.w; dst.h = src.h;
    push_quad(dst, src, color);
    dst.x += dst.w;
  }
}
static void r_draw_icon(int id, mu_Rect rect, mu_Color color) {
  mu_Rect src = atlas[id];
  int x = rect.x + (rect.w - src.w) / 2;
  int y = rect.y + (rect.h - src.h) / 2;
  push_quad(mu_rect(x, y, src.w, src.h), src, color);
}
static int r_get_text_width(const char *text, int len) {
  int res = 0;
  for (const char *p = text; *p && len--; p++) {
    if ((*p & 0xc0) == 0x80) { continue; }
    int chr = (unsigned char) *p < 127 ? (unsigned char) *p : 127;
    res += atlas[ATLAS_FONT + chr].w;
  }
  return res;
}
static int r_get_text_height(void) { return 18; }
static void r_set_clip_rect(mu_Rect rect) {
  flush();
  glScissor(rect.x, height - (rect.y + rect.h), rect.w, rect.h);
}

/* ============================================================================
** 3D scene (fixed-function / immediate mode)
** ============================================================================ */

static v3 v3sub(v3 a, v3 b) { v3 r = { a.x-b.x, a.y-b.y, a.z-b.z }; return r; }
static v3 v3add(v3 a, v3 b) { v3 r = { a.x+b.x, a.y+b.y, a.z+b.z }; return r; }
static v3 v3scale(v3 a, float s) { v3 r = { a.x*s, a.y*s, a.z*s }; return r; }
static v3 v3cross(v3 a, v3 b) {
  v3 r = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x };
  return r;
}
static float v3dot(v3 a, v3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static v3 v3norm(v3 a) {
  float l = sqrtf(v3dot(a, a)); if (l == 0) return a;
  return (v3) { a.x/l, a.y/l, a.z/l };
}

static void lookat(float *m, v3 eye, v3 center, v3 up) {
  v3 f = v3norm(v3sub(center, eye));
  v3 s = v3norm(v3cross(f, up));
  v3 u = v3cross(s, f);
  m[0]=s.x; m[1]=u.x; m[2]=-f.x; m[3]=0;
  m[4]=s.y; m[5]=u.y; m[6]=-f.y; m[7]=0;
  m[8]=s.z; m[9]=u.z; m[10]=-f.z; m[11]=0;
  m[12]=-v3dot(s,eye); m[13]=-v3dot(u,eye); m[14]=v3dot(f,eye); m[15]=1;
}

/* world: +Y up, origin at scene centre */
typedef struct { const char *name; v3 eye, target, up; } Cam;

#define CAM_COUNT 4
#define FLY_CAM   CAM_COUNT   /* free-fly index, one past the fixed cameras */

static const char *const cam_names[CAM_COUNT + 1] =
  { "Persp", "Top", "Front", "Side", "Fly" };

static Cam cams[CAM_COUNT] = {
  { "Persp", { 4.0f, 3.0f, 6.0f }, { 0,0,0 }, { 0,1,0 } },
  { "Top",   { 0.0f, 6.0f, 0.01f }, { 0,0,0 }, { 0,0,-1 } },
  { "Front", { 0.0f, 0.0f, 6.0f }, { 0,0,0 }, { 0,1,0 } },
  { "Side",  { 6.0f, 0.0f, 0.0f }, { 0,0,0 }, { 0,1,0 } },
};

/* free-fly camera: yaw/pitch -> forward direction (world +Y up) */
static v3 fly_dir(void) {
  float cp = cosf(fly_pitch);
  return (v3) { cp * sinf(fly_yaw), sinf(fly_pitch), cp * cosf(fly_yaw) };
}
static v3 fly_right(void) {
  v3 d = fly_dir();
  return v3norm((v3) { d.z, 0.0f, -d.x });  /* cross(world_up, dir) */
}
static void fly_look_at(v3 target) {
  v3 d = v3norm(v3sub(target, fly_eye));
  fly_pitch = asinf(d.y);
  fly_yaw   = atan2f(d.x, d.z);
}
static void fly_init(void) {
  fly_eye = (v3) { 4.0f, 3.0f, 6.0f };
  fly_look_at((v3) { 0, 0, 0 });
}

static void quad3(v3 a, v3 b, v3 c, v3 d, float r, float g, float bl) {
  glColor3f(r, g, bl);
  glVertex3f(a.x,a.y,a.z); glVertex3f(b.x,b.y,b.z);
  glVertex3f(c.x,c.y,c.z); glVertex3f(d.x,d.y,d.z);
}

static void draw_cube(void) {
  float h = 0.7f;
  v3 v[8] = {
    {-h,-h,-h},{ h,-h,-h},{ h, h,-h},{-h, h,-h},   /* back  z=-h */
    {-h,-h, h},{ h,-h, h},{ h, h, h},{-h, h, h}    /* front z=+h */
  };
  glBegin(GL_QUADS);
  quad3(v[0],v[1],v[2],v[3], 0.9f,0.3f,0.3f);   /* back  (red)   */
  quad3(v[4],v[7],v[6],v[5], 0.3f,0.9f,0.3f);   /* front (green) */
  quad3(v[1],v[5],v[6],v[2], 0.3f,0.4f,0.9f);   /* right (blue)  */
  quad3(v[3],v[7],v[4],v[0], 0.9f,0.8f,0.2f);   /* left  (yellow)*/
  quad3(v[2],v[6],v[7],v[3], 0.9f,0.4f,0.8f);   /* top   (magenta) */
  quad3(v[0],v[4],v[5],v[1], 0.2f,0.8f,0.8f);   /* bottom(cyan)   */
  glEnd();
}

static void draw_cone(void) {
  const int N = 24;
  float r = 0.6f, baseY = -0.8f, apexY = 0.8f;
  int i;
  float bx[N], bz[N];
  for (i = 0; i < N; i++) {
    float a = (float) i / N * 2.0f * (float) M_PI;
    bx[i] = r * cosf(a); bz[i] = r * sinf(a);
  }
  /* lateral surface (fan from apex) */
  glBegin(GL_TRIANGLE_FAN);
  glColor3f(0.95f, 0.55f, 0.15f);
  glVertex3f(0, apexY, 0);
  for (i = 0; i <= N; i++) { int k = i % N; glVertex3f(bx[k], baseY, bz[k]); }
  glEnd();
  /* base disc */
  glBegin(GL_TRIANGLE_FAN);
  glColor3f(0.6f, 0.35f, 0.05f);
  glVertex3f(0, baseY, 0);
  for (i = 0; i <= N; i++) { int k = i % N; glVertex3f(bx[k], baseY, bz[k]); }
  glEnd();
}

static void draw_axes(void) {
  glBegin(GL_LINES);
  glColor3f(1,0,0); glVertex3f(0,0,0); glVertex3f(2.0f,0,0);       /* X */
  glColor3f(0,1,0); glVertex3f(0,0,0); glVertex3f(0,2.0f,0);       /* Y */
  glColor3f(0,0,1); glVertex3f(0,0,0); glVertex3f(0,0,2.0f);       /* Z */
  glEnd();
}

static void render_scene(void) {
  glDisable(GL_TEXTURE_2D);
  glViewport(0, 0, width, height);
  glScissor(0, 0, width, height);
  glEnable(GL_DEPTH_TEST);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  /* perspective projection */
  float znear = 0.1f, zfar = 100.0f, fov = 45.0f * (float) M_PI / 180.0f;
  float hh = znear * tanf(fov / 2);
  float hw = hh * (float) width / (float) height;
  glMatrixMode(GL_PROJECTION); glLoadIdentity();
  glFrustum(-hw, hw, -hh, hh, znear, zfar);

  /* camera (fixed, or free-fly) */
  float m[16];
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  if (cam == FLY_CAM) {
    lookat(m, fly_eye, v3add(fly_eye, fly_dir()), (v3) { 0, 1, 0 });
  } else {
    lookat(m, cams[cam].eye, cams[cam].target, cams[cam].up);
  }
  glMultMatrixf(m);

  if (show_axes) { draw_axes(); }

  /* rotating cube at origin */
  glPushMatrix();
  glRotatef(angle, 0, 1, 0);
  glRotatef(18.0f, 1, 0, 0);
  draw_cube();
  glPopMatrix();

  /* cone next to it */
  glPushMatrix();
  glTranslatef(2.2f, 0, 0);
  draw_cone();
  glPopMatrix();

  glDisable(GL_DEPTH_TEST);
}

/* ============================================================================
** status metrics (Windows)
** ============================================================================ */

static void metrics_cpu(void) {
  FILETIME idle, kern, user;
  if (!GetSystemTimes(&idle, &kern, &user)) { return; }
  ULONGLONG i = ((ULONGLONG) idle.dwHighDateTime << 32) | idle.dwLowDateTime;
  ULONGLONG k = ((ULONGLONG) kern.dwHighDateTime << 32) | kern.dwLowDateTime;
  ULONGLONG u = ((ULONGLONG) user.dwHighDateTime << 32) | user.dwLowDateTime;
  ULONGLONG total = k + u;
  if (cpu_total) {
    ULONGLONG di = i - cpu_idle, dt = total - cpu_total;
    if (dt) { cpu_usage = 100.0f * (1.0f - (float) di / (float) dt); }
  }
  cpu_idle = i; cpu_total = total;
}

static void metrics_mem(void) {
  mem_stat.dwLength = sizeof(mem_stat);
  GlobalMemoryStatusEx(&mem_stat);
  PROCESS_MEMORY_COUNTERS pmc;
  pmc.cb = sizeof(pmc);
  if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
    prog_ws = pmc.WorkingSetSize;
  }
}

static void gpu_init(void) {
  if (PdhOpenQueryW(NULL, 0, &gpu_query) != ERROR_SUCCESS) { return; }
  PDH_STATUS st = PdhAddEnglishCounterW(
      gpu_query, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage",
      0, &gpu_counter);
  if (st != ERROR_SUCCESS) {
    st = PdhAddEnglishCounterW(gpu_query,
        L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu_counter);
  }
  if (st != ERROR_SUCCESS || PdhCollectQueryData(gpu_query) != ERROR_SUCCESS) {
    PdhCloseQuery(gpu_query);
    return;
  }
  gpu_ok = 1;
}

static void metrics_gpu(void) {
  if (!gpu_ok) { return; }
  if (PdhCollectQueryData(gpu_query) != ERROR_SUCCESS) { return; }
  DWORD bsize = 0, n = 0;
  PdhGetFormattedCounterArrayW(gpu_counter, PDH_FMT_DOUBLE, &bsize, &n, NULL);
  if (!bsize) { gpu_usage = 0.0f; return; }
  PDH_FMT_COUNTERVALUE_ITEM_W *items = (PDH_FMT_COUNTERVALUE_ITEM_W *) malloc(bsize);
  if (!items) { return; }
  if (PdhGetFormattedCounterArrayW(gpu_counter, PDH_FMT_DOUBLE, &bsize, &n, items)
      == ERROR_SUCCESS) {
    double sum = 0.0;
    for (DWORD i = 0; i < n; i++) {
      if (items[i].FmtValue.CStatus == ERROR_SUCCESS) {
        sum += items[i].FmtValue.doubleValue;
      }
    }
    /* sum across 3D engines; clamp a multi-GPU sum to 0..100 for readability */
    gpu_usage = (float) sum;
    if (gpu_usage < 0.0f) { gpu_usage = 0.0f; }
    if (gpu_usage > 100.0f) { gpu_usage = 100.0f; }
  }
  free(items);
}

static void metrics_update(void) {
  metrics_cpu();
  metrics_mem();
  metrics_gpu();
}

/* ============================================================================
** event log
** ============================================================================ */

static int i_min(int a, int b) { return a < b ? a : b; }

static void log_event(const char *fmt, ...) {
  char msg[128];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  int i = ev_count % MAX_EVENTS;
  double t = (SDL_GetTicks64() - start_ticks) / 1000.0;
  snprintf(events[i], sizeof(events[i]), "[%5.1fs] %s", t, msg);
  ev_count++;
}

/* detect state transitions -> one log line each */
static void detect_events(void) {
  if (cam != last_cam_log) {
    last_cam_log = cam;
    if (cam == FLY_CAM) { log_event("camera -> Fly"); }
    else                { log_event("camera -> %s", cam_names[cam]); }
  }
  if (fly_active != last_fly_log) {
    last_fly_log = fly_active;
    log_event("mouse-look %s", fly_active ? "ON" : "OFF");
  }
  if (show_axes != last_axes_log) {
    last_axes_log = show_axes;
    log_event("axes %s", show_axes ? "ON" : "OFF");
  }
  if (fabsf(spin_speed - last_speed_log) >= 10.0f) {
    last_speed_log = spin_speed;
    log_event("spin -> %.0f deg/s", spin_speed);
  }
}

/* ============================================================================
** microui UI + status bar + main loop
** ============================================================================ */

static int text_width(mu_Font font, const char *s, int len) {
  (void) font; if (len == -1) { len = (int) strlen(s); }
  return r_get_text_width(s, len);
}
static int text_height(mu_Font font) { (void) font; return r_get_text_height(); }

static void ui_camera(mu_Context *ctx) {
  char buf[128];
  int i;
  if (mu_begin_window(ctx, "3D Camera", ui_rect)) {
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "Camera:");
    for (i = 0; i <= FLY_CAM; i++) {
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      if (mu_button(ctx, cam_names[i])) { cam = i; }
    }

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "Spin speed (deg/s):");
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_slider(ctx, &spin_speed, 0, 200);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_checkbox(ctx, "Show axes", &show_axes);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    sprintf(buf, "Cam: %s%s", cam_names[cam],
            (cam == FLY_CAM && fly_active) ? " (locked)" : "");
    mu_label(ctx, buf);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "Click 3D view: mouse-look");
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "WASD move, ESC release");
    mu_end_window(ctx);
  }
}

static void ui_events(mu_Context *ctx) {
  if (mu_begin_window(ctx, "Event log", events_rect)) {
    int lines = 12;
    for (int n = 0; n < lines; n++) {
      int idx = ev_count - lines + n;
      if (idx < 0) { continue; }
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      mu_label(ctx, events[idx % MAX_EVENTS]);
    }
    mu_end_window(ctx);
  }
}

static void draw_status_bar(void) {
  int y = height - STATUS_BAR_H;
  static const mu_Color bg  = { 23, 27, 34, 235 };
  static const mu_Color fg  = { 225, 230, 240, 255 };
  r_draw_rect(mu_rect(0, y, width, STATUS_BAR_H), bg);

  char gpu_str[16];
  if (gpu_ok) { snprintf(gpu_str, sizeof(gpu_str), "%.0f%%", gpu_usage); }
  else        { snprintf(gpu_str, sizeof(gpu_str), "N/A"); }

  char line[512];
  snprintf(line, sizeof(line),
      "FPS %3.0f   |   CPU %3.0f%%   |   RAM total %.1f GB   |   prog %.1f MB   |   GPU %s",
      fps_ema, cpu_usage,
      (double) mem_stat.ullTotalPhys / (1024.0 * 1024.0 * 1024.0),
      (double) prog_ws / (1024.0 * 1024.0),
      gpu_str);
  r_draw_text(line, (mu_Vec2) { 8, y + (STATUS_BAR_H - 18) / 2 }, fg);
}

static const char button_map[256] = {
  [ SDL_BUTTON_LEFT   & 0xff ] = MU_MOUSE_LEFT,
  [ SDL_BUTTON_RIGHT  & 0xff ] = MU_MOUSE_RIGHT,
  [ SDL_BUTTON_MIDDLE & 0xff ] = MU_MOUSE_MIDDLE,
};

static int in_rect(int x, int y, mu_Rect r) {
  return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}
static int mouse_over_ui(int x, int y) {
  if (in_rect(x, y, ui_rect))     { return 1; }
  if (in_rect(x, y, events_rect)) { return 1; }
  if (y >= height - STATUS_BAR_H) { return 1; }
  return 0;
}

int main(int argc, char **argv) {
  (void) argc; (void) argv;

  SDL_Init(SDL_INIT_VIDEO);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  r_init();
  fly_init();
  gpu_init();
  start_ticks = SDL_GetTicks64();
  metrics_update();
  log_event("started (fixed-function GL)");
  log_event("camera -> %s", cam_names[0]);

  mu_Context *ctx = malloc(sizeof(mu_Context));
  mu_init(ctx);
  ctx->text_width = text_width;
  ctx->text_height = text_height;

  Uint64 last = SDL_GetTicks64();

  for (;;) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      switch (e.type) {
        case SDL_QUIT: goto quit;
        case SDL_KEYDOWN:
          if (e.key.keysym.sym == SDLK_ESCAPE && fly_active) {
            fly_active = 0;
            SDL_SetRelativeMouseMode(SDL_FALSE);
          }
          break;
        case SDL_MOUSEMOTION:
          if (fly_active) {
            float dx = e.motion.xrel, dy = e.motion.yrel;
            /* skip the one big warp spike SDL emits on entering/leaving lock */
            if (dx > -200 && dx < 200 && dy > -200 && dy < 200) {
              fly_yaw   += dx * 0.0025f;
              fly_pitch -= dy * 0.0025f;
              float lim = 89.0f * (float) M_PI / 180.0f;
              if (fly_pitch >  lim) { fly_pitch =  lim; }
              if (fly_pitch < -lim) { fly_pitch = -lim; }
            }
          } else {
            mu_input_mousemove(ctx, e.motion.x, e.motion.y);
          }
          break;
        case SDL_MOUSEWHEEL:  mu_input_scroll(ctx, 0, e.wheel.y * -30); break;
        case SDL_MOUSEBUTTONDOWN:
          if (e.button.button == SDL_BUTTON_LEFT && !fly_active &&
              !mouse_over_ui(e.button.x, e.button.y)) {
            /* click in the 3D view -> enter free-fly mouse-look */
            cam = FLY_CAM;
            fly_active = 1;
            SDL_SetRelativeMouseMode(SDL_TRUE);
          } else {
            int b = button_map[e.button.button & 0xff];
            if (b) { mu_input_mousedown(ctx, e.button.x, e.button.y, b); }
          }
          break;
        case SDL_MOUSEBUTTONUP: {
          int b = button_map[e.button.button & 0xff];
          if (b && !fly_active) { mu_input_mouseup(ctx, e.button.x, e.button.y, b); }
          break;
        }
        case SDL_WINDOWEVENT:
          if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
            width = e.window.data1; height = e.window.data2;
          }
          break;
      }
    }

    Uint64 now = SDL_GetTicks64();
    float dt = (now - last) / 1000.0f; last = now;
    if (dt > 0.1f) { dt = 0.1f; }   /* clamp big window-drag stalls */
    angle = fmodf(angle + spin_speed * dt, 360.0f);

    /* FPS (smoothed) every frame, other metrics throttled to ~2 Hz */
    if (dt > 0.0f) {
      float inst = 1.0f / dt;
      fps_ema = (fps_ema <= 0.0f) ? inst : fps_ema * 0.9f + inst * 0.1f;
    }
    if (now - metrics_last >= 500) {
      metrics_last = now;
      metrics_update();
    }

    /* free-fly movement (WASD) */
    if (fly_active) {
      const Uint8 *ks = SDL_GetKeyboardState(NULL);
      float ms = 4.0f * dt;
      v3 d = fly_dir(), r = fly_right();
      if (ks[SDL_SCANCODE_W]) { fly_eye = v3add(fly_eye, v3scale(d,  ms)); }
      if (ks[SDL_SCANCODE_S]) { fly_eye = v3add(fly_eye, v3scale(d, -ms)); }
      if (ks[SDL_SCANCODE_A]) { fly_eye = v3add(fly_eye, v3scale(r, -ms)); }
      if (ks[SDL_SCANCODE_D]) { fly_eye = v3add(fly_eye, v3scale(r,  ms)); }
    }

    /* build microui overlay */
    mu_begin(ctx);
    ui_camera(ctx);
    ui_events(ctx);
    mu_end(ctx);

    detect_events();

    /* render */
    glClearColor(0.14f, 0.16f, 0.20f, 1.0f);
    render_scene();

    mu_Command *cmd = NULL;
    while (mu_next_command(ctx, &cmd)) {
      switch (cmd->type) {
        case MU_COMMAND_TEXT: r_draw_text(cmd->text.str, cmd->text.pos, cmd->text.color); break;
        case MU_COMMAND_RECT: r_draw_rect(cmd->rect.rect, cmd->rect.color); break;
        case MU_COMMAND_ICON: r_draw_icon(cmd->icon.id, cmd->icon.rect, cmd->icon.color); break;
        case MU_COMMAND_CLIP: r_set_clip_rect(cmd->clip.rect); break;
      }
    }

    /* status bar (drawn last, in its own full-screen clip) */
    r_set_clip_rect(mu_rect(0, 0, width, height));
    draw_status_bar();
    flush();

    SDL_GL_SwapWindow(window);
  }

quit:
  if (fly_active) { SDL_SetRelativeMouseMode(SDL_FALSE); }
  if (gpu_ok) { PdhCloseQuery(gpu_query); }
  free(ctx);
  SDL_Quit();
  return 0;
}