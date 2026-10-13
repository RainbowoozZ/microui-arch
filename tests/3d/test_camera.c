#include "test.h"
#include "camera.h"

void test_camera(void) {
  cam_init();

  T_CHECK(cam_count() == CAM_TOTAL);
  T_CHECK(strcmp(cam_name(0), "Persp") == 0);
  T_CHECK(strcmp(cam_name(CAM_FLY_INDEX), "Fly") == 0);

  /* free-fly forward is a unit vector */
  v3 d = cam_fly_dir();
  T_CHECK_NEAR(v3len(d), 1.0f, 1e-4f);

  /* right is unit and perpendicular to forward */
  v3 r = cam_fly_right();
  T_CHECK_NEAR(v3len(r), 1.0f, 1e-4f);
  T_CHECK_NEAR(v3dot(d, r), 0.0f, 1e-4f);

  /* pitch clamps at +-89 deg; push the view "up" far past the limit */
  for (int i = 0; i < 10000; i++) { cam_fly_look(0.0f, -0.01f); }
  v3 up_dir = cam_fly_dir();
  T_CHECK(up_dir.y <= 1.0001f);            /* never flips past vertical */
  T_CHECK(up_dir.y >= 0.99f);              /* clamped near +1 (sin 89deg) */

  /* every fixed camera yields a valid view matrix (bottom-right = 1) */
  float m[16];
  for (int i = 0; i < CAM_FIXED_COUNT; i++) {
    cam_build_view(m, i);
    T_CHECK_NEAR(m[15], 1.0f, 1e-6f);
    /* eye position maps to origin */
    /* (eye stored per camera; verify at least no NaN) */
    T_CHECK(m[0] == m[0] && m[14] == m[14]);
  }

  /* fly view matrix also valid */
  cam_build_view(m, CAM_FLY_INDEX);
  T_CHECK_NEAR(m[15], 1.0f, 1e-6f);

  /* moving the eye changes the fly matrix translation column */
  float before[16];
  cam_build_view(before, CAM_FLY_INDEX);
  v3 e = cam_fly_eye();
  cam_fly_set_eye(v3add(e, (v3) { 1, 2, 3 }));
  float after[16];
  cam_build_view(after, CAM_FLY_INDEX);
  T_CHECK(fabsf(before[12] - after[12]) > 0.1f ||
          fabsf(before[13] - after[13]) > 0.1f ||
          fabsf(before[14] - after[14]) > 0.1f);
}