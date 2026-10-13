#include "renderer.h"

#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "atlas.inl"

#define BUFFER_SIZE 16384

static GLfloat   s_tex[BUFFER_SIZE * 8];
static GLfloat   s_vert[BUFFER_SIZE * 8];
static GLubyte   s_color[BUFFER_SIZE * 16];
static GLuint    s_index[BUFFER_SIZE * 6];
static int       s_buf = 0;
static SDL_Window *s_win = NULL;
static int       s_width = 0, s_height = 0;

int renderer_init(const char *title, int w, int h) {
  s_width = w; s_height = h;
  s_win = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                           w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
  if (!s_win) { return -1; }
  SDL_GL_CreateContext(s_win);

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
  return 0;
}

void renderer_resize(int w, int h) { s_width = w; s_height = h; }
void renderer_shutdown(void) { if (s_win) { SDL_DestroyWindow(s_win); s_win = NULL; } }
int  renderer_width(void) { return s_width; }
int  renderer_height(void) { return s_height; }

void r_flush(void) {
  if (s_buf == 0) { return; }
  glViewport(0, 0, s_width, s_height);
  glEnable(GL_TEXTURE_2D);
  glMatrixMode(GL_PROJECTION);
  glPushMatrix(); glLoadIdentity();
  glOrtho(0.0f, s_width, s_height, 0.0f, -1.0f, +1.0f);
  glMatrixMode(GL_MODELVIEW);
  glPushMatrix(); glLoadIdentity();

  glTexCoordPointer(2, GL_FLOAT, 0, s_tex);
  glVertexPointer(2, GL_FLOAT, 0, s_vert);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, s_color);
  glDrawElements(GL_TRIANGLES, s_buf * 6, GL_UNSIGNED_INT, s_index);

  glMatrixMode(GL_MODELVIEW); glPopMatrix();
  glMatrixMode(GL_PROJECTION); glPopMatrix();
  s_buf = 0;
}

void renderer_present(void) { SDL_GL_SwapWindow(s_win); }

static void push_quad(mu_Rect dst, mu_Rect src, mu_Color color) {
  if (s_buf == BUFFER_SIZE) { r_flush(); }
  int t = s_buf * 8, c = s_buf * 16, e = s_buf * 4, ix = s_buf * 6;
  s_buf++;

  float x = src.x / (float) ATLAS_WIDTH;
  float y = src.y / (float) ATLAS_HEIGHT;
  float w = src.w / (float) ATLAS_WIDTH;
  float h = src.h / (float) ATLAS_HEIGHT;
  s_tex[t+0]=x;     s_tex[t+1]=y;
  s_tex[t+2]=x+w;   s_tex[t+3]=y;
  s_tex[t+4]=x;     s_tex[t+5]=y+h;
  s_tex[t+6]=x+w;   s_tex[t+7]=y+h;

  s_vert[t+0]=dst.x;           s_vert[t+1]=dst.y;
  s_vert[t+2]=dst.x+dst.w;     s_vert[t+3]=dst.y;
  s_vert[t+4]=dst.x;           s_vert[t+5]=dst.y+dst.h;
  s_vert[t+6]=dst.x+dst.w;     s_vert[t+7]=dst.y+dst.h;

  memcpy(s_color+c+ 0, &color, 4);
  memcpy(s_color+c+ 4, &color, 4);
  memcpy(s_color+c+ 8, &color, 4);
  memcpy(s_color+c+12, &color, 4);

  s_index[ix+0]=e+0; s_index[ix+1]=e+1; s_index[ix+2]=e+2;
  s_index[ix+3]=e+2; s_index[ix+4]=e+3; s_index[ix+5]=e+1;
}

void r_draw_rect(mu_Rect rect, mu_Color color) {
  push_quad(rect, atlas[ATLAS_WHITE], color);
}
void r_draw_text(const char *text, mu_Vec2 pos, mu_Color color) {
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
void r_draw_icon(int id, mu_Rect rect, mu_Color color) {
  mu_Rect src = atlas[id];
  int x = rect.x + (rect.w - src.w) / 2;
  int y = rect.y + (rect.h - src.h) / 2;
  push_quad(mu_rect(x, y, src.w, src.h), src, color);
}
int r_text_width(const char *text, int len) {
  int res = 0;
  for (const char *p = text; *p && len--; p++) {
    if ((*p & 0xc0) == 0x80) { continue; }
    int chr = (unsigned char) *p < 127 ? (unsigned char) *p : 127;
    res += atlas[ATLAS_FONT + chr].w;
  }
  return res;
}
int r_text_height(void) { return 18; }
void r_set_clip_rect(mu_Rect rect) {
  r_flush();
  glScissor(rect.x, s_height - (rect.y + rect.h), rect.w, rect.h);
}