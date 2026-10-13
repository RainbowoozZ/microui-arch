#include "camera.h"
#include <math.h>

#define PITCH_LIMIT (89.0f * 3.14159265358979323846f / 180.0f)

typedef struct { const char *name; v3 eye, target, up; } FixedCam;

static FixedCam s_cams[CAM_FIXED_COUNT] = {
  { "Persp", { 4.0f, 3.0f, 6.0f }, { 0,0,0 }, { 0,1, 0 } },
  { "Top",   { 0.0f, 6.0f, 0.01f }, { 0,0,0 }, { 0,0,-1 } },
  { "Front", { 0.0f, 0.0f, 6.0f }, { 0,0,0 }, { 0,1, 0 } },
  { "Side",  { 6.0f, 0.0f, 0.0f }, { 0,0,0 }, { 0,1, 0 } },
};
static const char *const s_names[CAM_TOTAL] =
  { "Persp", "Top", "Front", "Side", "Fly" };

static v3    s_fly_eye = { 4.0f, 3.0f, 6.0f };
static float s_fly_yaw = 0.0f, s_fly_pitch = 0.0f;

static void fly_look_at(v3 t) {
  v3 d = v3norm(v3sub(t, s_fly_eye));
  s_fly_pitch = asinf(d.y);
  s_fly_yaw   = atan2f(d.x, d.z);
}

void cam_init(void) {
  s_fly_eye = (v3) { 4.0f, 3.0f, 6.0f };
  fly_look_at((v3) { 0.0f, 0.0f, 0.0f });
}

int  cam_count(void) { return CAM_TOTAL; }
const char *cam_name(int i) {
  return (i >= 0 && i < CAM_TOTAL) ? s_names[i] : "";
}

v3 cam_fly_dir(void) {
  float cp = cosf(s_fly_pitch);
  return (v3) { cp * sinf(s_fly_yaw), sinf(s_fly_pitch), cp * cosf(s_fly_yaw) };
}
v3 cam_fly_right(void) {
  v3 d = cam_fly_dir();
  return v3norm((v3) { d.z, 0.0f, -d.x });   /* cross(world_up, dir) */
}
v3 cam_fly_eye(void) { return s_fly_eye; }
void cam_fly_set_eye(v3 e) { s_fly_eye = e; }

void cam_fly_look(float dx, float dy) {
  s_fly_yaw   += dx;
  s_fly_pitch -= dy;
  if (s_fly_pitch >  PITCH_LIMIT) { s_fly_pitch =  PITCH_LIMIT; }
  if (s_fly_pitch < -PITCH_LIMIT) { s_fly_pitch = -PITCH_LIMIT; }
}

void cam_build_view(float m[16], int cam) {
  if (cam == CAM_FLY_INDEX) {
    mat_lookat(m, s_fly_eye, v3add(s_fly_eye, cam_fly_dir()), (v3) { 0,1,0 });
  } else if (cam >= 0 && cam < CAM_FIXED_COUNT) {
    mat_lookat(m, s_cams[cam].eye, s_cams[cam].target, s_cams[cam].up);
  } else {
    /* identity as a safe fallback */
    for (int i = 0; i < 16; i++) { m[i] = (i % 5 == 0) ? 1.0f : 0.0f; }
  }
}