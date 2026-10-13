#include "test.h"
#include "math3d.h"

void test_math3d(void) {
  /* v3norm -> unit vector */
  v3 n = v3norm((v3) { 3, 0, 0 });
  T_CHECK_NEAR(n.x, 1.0f, 1e-5f);

  /* cross -> right-handed */
  v3 c = v3cross((v3) { 1, 0, 0 }, (v3) { 0, 1, 0 });
  T_CHECK_NEAR(c.z, 1.0f, 1e-5f);

  /* dot orthogonality */
  T_CHECK_NEAR(v3dot((v3) { 1, 0, 0 }, (v3) { 0, 1, 0 }), 0.0f, 1e-6f);

  /* length */
  T_CHECK_NEAR(v3len((v3) { 1, 2, 2 }), 3.0f, 1e-5f);

  /* lookat: basis columns are unit + orthogonal, and it maps eye -> origin */
  v3 eye = { 4, 3, 6 }, cen = { 0, 0, 0 }, up = { 0, 1, 0 };
  float m[16];
  mat_lookat(m, eye, cen, up);

  v3 s = { m[0], m[1], m[2] };       /* camera +X */
  v3 u = { m[4], m[5], m[6] };       /* camera +Y */
  v3 f = { -m[8], -m[9], -m[10] };   /* camera forward (world->camera -Z -> +Z) */
  T_CHECK_NEAR(v3len(s), 1.0f, 1e-4f);
  T_CHECK_NEAR(v3len(u), 1.0f, 1e-4f);
  T_CHECK_NEAR(v3len(f), 1.0f, 1e-4f);
  T_CHECK_NEAR(v3dot(s, u), 0.0f, 1e-4f);
  T_CHECK_NEAR(v3dot(s, f), 0.0f, 1e-4f);
  T_CHECK_NEAR(v3dot(u, f), 0.0f, 1e-4f);

  /* M * eye (homogeneous, w=1) must be (0,0,0,1) */
  float ex = m[0]*eye.x + m[4]*eye.y + m[8]*eye.z  + m[12];
  float ey = m[1]*eye.x + m[5]*eye.y + m[9]*eye.z  + m[13];
  float ez = m[2]*eye.x + m[6]*eye.y + m[10]*eye.z + m[14];
  T_CHECK_NEAR(ex, 0.0f, 1e-3f);
  T_CHECK_NEAR(ey, 0.0f, 1e-3f);
  T_CHECK_NEAR(ez, 0.0f, 1e-3f);
  T_CHECK_NEAR(m[15], 1.0f, 1e-6f);
}