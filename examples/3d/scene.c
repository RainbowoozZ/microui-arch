#include "scene.h"
#include "app.h"
#include "camera.h"
#include "math3d.h"

#include <math.h>
#include <SDL2/SDL_opengl.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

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
  quad3(v[0],v[1],v[2],v[3], 0.9f,0.3f,0.3f);   /* back  red   */
  quad3(v[4],v[7],v[6],v[5], 0.3f,0.9f,0.3f);   /* front green */
  quad3(v[1],v[5],v[6],v[2], 0.3f,0.4f,0.9f);   /* right blue  */
  quad3(v[3],v[7],v[4],v[0], 0.9f,0.8f,0.2f);   /* left  yellow*/
  quad3(v[2],v[6],v[7],v[3], 0.9f,0.4f,0.8f);   /* top   magenta */
  quad3(v[0],v[4],v[5],v[1], 0.2f,0.8f,0.8f);   /* bottom cyan */
  glEnd();
}

static void draw_cone(void) {
  const int N = 24;
  float r = 0.6f, baseY = -0.8f, apexY = 0.8f;
  float bx[N], bz[N];
  for (int i = 0; i < N; i++) {
    float a = (float) i / N * 2.0f * (float) M_PI;
    bx[i] = r * cosf(a); bz[i] = r * sinf(a);
  }
  glBegin(GL_TRIANGLE_FAN);              /* lateral, fan from apex */
  glColor3f(0.95f, 0.55f, 0.15f);
  glVertex3f(0, apexY, 0);
  for (int i = 0; i <= N; i++) { int k = i % N; glVertex3f(bx[k], baseY, bz[k]); }
  glEnd();
  glBegin(GL_TRIANGLE_FAN);              /* base disc */
  glColor3f(0.6f, 0.35f, 0.05f);
  glVertex3f(0, baseY, 0);
  for (int i = 0; i <= N; i++) { int k = i % N; glVertex3f(bx[k], baseY, bz[k]); }
  glEnd();
}

static void draw_axes(void) {
  glBegin(GL_LINES);
  glColor3f(1,0,0); glVertex3f(0,0,0); glVertex3f(2.0f,0,0);   /* X */
  glColor3f(0,1,0); glVertex3f(0,0,0); glVertex3f(0,2.0f,0);   /* Y */
  glColor3f(0,0,1); glVertex3f(0,0,0); glVertex3f(0,0,2.0f);   /* Z */
  glEnd();
}

void scene_render(App *app) {
  int w = app->width, h = app->height;

  glDisable(GL_TEXTURE_2D);
  glViewport(0, 0, w, h);
  glScissor(0, 0, w, h);
  glEnable(GL_DEPTH_TEST);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  float znear = 0.1f, zfar = 100.0f, fov = 45.0f * (float) M_PI / 180.0f;
  float hh = znear * tanf(fov / 2.0f);
  float hw = hh * (float) w / (float) h;
  glMatrixMode(GL_PROJECTION); glLoadIdentity();
  glFrustum(-hw, hw, -hh, hh, znear, zfar);

  float m[16];
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  cam_build_view(m, app->cam);
  glMultMatrixf(m);

  if (app->show_axes) { draw_axes(); }

  glPushMatrix();
  glRotatef(app->angle, 0, 1, 0);
  glRotatef(18.0f, 1, 0, 0);
  draw_cube();
  glPopMatrix();

  glPushMatrix();
  glTranslatef(2.2f, 0, 0);
  draw_cone();
  glPopMatrix();

  glDisable(GL_DEPTH_TEST);
}