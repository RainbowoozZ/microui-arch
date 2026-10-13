/*
** math3d.h — minimal 3-vector + view-matrix helpers.
** Pure C (no SDL / GL / Windows). Unit-testable.
*/

#ifndef MATH3D_H
#define MATH3D_H

typedef struct { float x, y, z; } v3;

v3    v3sub(v3 a, v3 b);
v3    v3add(v3 a, v3 b);
v3    v3scale(v3 a, float s);
v3    v3cross(v3 a, v3 b);
float v3dot(v3 a, v3 b);
float v3len(v3 a);
v3    v3norm(v3 a);

/* Build a right-handed view matrix (column-major, 16 floats) for OpenGL:
** transforms world-space to camera-space, i.e. the classic gluLookAt. */
void mat_lookat(float m[16], v3 eye, v3 center, v3 up);

#endif /* MATH3D_H */