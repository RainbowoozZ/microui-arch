#include "math3d.h"
#include <math.h>

v3 v3sub(v3 a, v3 b) { v3 r = { a.x-b.x, a.y-b.y, a.z-b.z }; return r; }
v3 v3add(v3 a, v3 b) { v3 r = { a.x+b.x, a.y+b.y, a.z+b.z }; return r; }
v3 v3scale(v3 a, float s) { v3 r = { a.x*s, a.y*s, a.z*s }; return r; }
v3 v3cross(v3 a, v3 b) {
  v3 r = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x };
  return r;
}
float v3dot(v3 a, v3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
float v3len(v3 a) { return sqrtf(v3dot(a, a)); }
v3 v3norm(v3 a) {
  float l = v3len(a);
  return (l == 0.0f) ? a : (v3) { a.x/l, a.y/l, a.z/l };
}

void mat_lookat(float m[16], v3 eye, v3 center, v3 up) {
  v3 f = v3norm(v3sub(center, eye));   /* forward  (world -> camera -Z) */
  v3 s = v3norm(v3cross(f, up));       /* side     (camera +X) */
  v3 u = v3cross(s, f);                /* camera up (+Y) */
  /* column-major: m[col*4 + row] */
  m[0]=s.x;  m[1]=u.x;  m[2]=-f.x; m[3]=0.0f;
  m[4]=s.y;  m[5]=u.y;  m[6]=-f.y; m[7]=0.0f;
  m[8]=s.z;  m[9]=u.z;  m[10]=-f.z; m[11]=0.0f;
  m[12]=-v3dot(s, eye);
  m[13]=-v3dot(u, eye);
  m[14]= v3dot(f, eye);
  m[15]=1.0f;
}