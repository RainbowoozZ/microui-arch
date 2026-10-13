/*
** 3D demo: rotating cube + a cone + RGB axes, with a switchable camera.
**
** Renders the 3D scene with OpenGL **fixed-function** (immediate mode), then
** overlays a microui panel for: camera switching, rotation speed, axis toggle.
** microui only produces the 2D overlay; the 3D geometry is drawn directly.
**
** Build (from project root):
**   python scripts/build.py 3d     (or: build.py all)
** Run:
**   ./bin/microui_3d_demo.exe
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "microui.h"
#include "atlas.inl"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static int width  = 900;
static int height = 600;
static SDL_Window *window;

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
  window = SDL_CreateWindow(NULL, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                            width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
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

typedef struct { float x, y, z; } v3;

static v3 v3sub(v3 a, v3 b) { v3 r = { a.x-b.x, a.y-b.y, a.z-b.z }; return r; }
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

static Cam cams[] = {
  { "透视", { 4.0f, 3.0f, 6.0f }, { 0,0,0 }, { 0,1,0 } },
  { "顶视", { 0.0f, 6.0f, 0.01f }, { 0,0,0 }, { 0,0,-1 } },
  { "前视", { 0.0f, 0.0f, 6.0f }, { 0,0,0 }, { 0,1,0 } },
  { "侧视", { 6.0f, 0.0f, 0.0f }, { 0,0,0 }, { 0,1,0 } },
};
#define CAM_COUNT ((int)(sizeof(cams)/sizeof(cams[0])))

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

static void render_scene(int cam, float angle, int show_axes) {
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

  /* camera */
  float m[16];
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  lookat(m, cams[cam].eye, cams[cam].target, cams[cam].up);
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
** microui UI + main loop
** ============================================================================ */

static int text_width(mu_Font font, const char *s, int len) {
  (void) font; if (len == -1) { len = (int) strlen(s); }
  return r_get_text_width(s, len);
}
static int text_height(mu_Font font) { (void) font; return r_get_text_height(); }

static void ui(mu_Context *ctx, int *cam, float *speed, int *axes) {
  char buf[128];
  if (mu_begin_window(ctx, "3D Camera", mu_rect(10, 10, 240, 240))) {
    int i;
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "切换摄像头 (switch camera):");
    for (i = 0; i < CAM_COUNT; i++) {
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      if (mu_button(ctx, cams[i].name)) { *cam = i; }
    }

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_label(ctx, "旋转速度 deg/s:");
    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_slider(ctx, speed, 0, 200);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    mu_checkbox(ctx, "显示坐标轴", axes);

    mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
    sprintf(buf, "相机: %s", cams[*cam].name);
    mu_label(ctx, buf);
    mu_end_window(ctx);
  }
}

static const char button_map[256] = {
  [ SDL_BUTTON_LEFT   & 0xff ] = MU_MOUSE_LEFT,
  [ SDL_BUTTON_RIGHT  & 0xff ] = MU_MOUSE_RIGHT,
  [ SDL_BUTTON_MIDDLE & 0xff ] = MU_MOUSE_MIDDLE,
};

int main(int argc, char **argv) {
  (void) argc; (void) argv;

  SDL_Init(SDL_INIT_VIDEO);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  r_init();

  mu_Context *ctx = malloc(sizeof(mu_Context));
  mu_init(ctx);
  ctx->text_width = text_width;
  ctx->text_height = text_height;

  int   cam = 0;
  float speed = 45.0f;   /* degrees / second */
  float angle = 0.0f;
  int   axes = 1;
  Uint64 last = SDL_GetTicks64();

  for (;;) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      switch (e.type) {
        case SDL_QUIT: goto quit;
        case SDL_KEYDOWN:
          if (e.key.keysym.sym == SDLK_ESCAPE) { goto quit; }
          break;
        case SDL_MOUSEMOTION: mu_input_mousemove(ctx, e.motion.x, e.motion.y); break;
        case SDL_MOUSEWHEEL:  mu_input_scroll(ctx, 0, e.wheel.y * -30); break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
          int b = button_map[e.button.button & 0xff];
          if (b && e.type == SDL_MOUSEBUTTONDOWN) mu_input_mousedown(ctx, e.button.x, e.button.y, b);
          if (b && e.type == SDL_MOUSEBUTTONUP)   mu_input_mouseup(ctx, e.button.x, e.button.y, b);
          break;
        }
        case SDL_WINDOWEVENT:
          if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
            width = e.window.data1; height = e.window.data2;
          }
          break;
      }
    }

    /* frame time + rotate */
    Uint64 now = SDL_GetTicks64();
    float dt = (now - last) / 1000.0f; last = now;
    angle = fmodf(angle + speed * dt, 360.0f);

    /* build microui overlay */
    mu_begin(ctx);
    ui(ctx, &cam, &speed, &axes);
    mu_end(ctx);

    /* render */
    glClearColor(0.14f, 0.16f, 0.20f, 1.0f);
    render_scene(cam, angle, axes);

    mu_Command *cmd = NULL;
    while (mu_next_command(ctx, &cmd)) {
      switch (cmd->type) {
        case MU_COMMAND_TEXT: r_draw_text(cmd->text.str, cmd->text.pos, cmd->text.color); break;
        case MU_COMMAND_RECT: r_draw_rect(cmd->rect.rect, cmd->rect.color); break;
        case MU_COMMAND_ICON: r_draw_icon(cmd->icon.id, cmd->icon.rect, cmd->icon.color); break;
        case MU_COMMAND_CLIP: r_set_clip_rect(cmd->clip.rect); break;
      }
    }
    flush();
    SDL_GL_SwapWindow(window);
  }

quit:
  free(ctx);
  SDL_Quit();
  return 0;
}