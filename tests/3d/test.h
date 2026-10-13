/*
** test.h — dependency-free unit-test harness for the pure 3D modules.
** No SDL / GL / Windows headers are included; the pure modules (math3d,
** camera, eventlog) are compiled straight into the test binary.
*/

#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <string.h>
#include <math.h>

extern int t_pass, t_fail;

#define T_CHECK(cond) \
  do { if (cond) { t_pass++; } \
       else { t_fail++; \
              fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
  } while (0)

static inline int t_near(float a, float b, float eps) { return fabsf(a - b) <= eps; }
#define T_CHECK_NEAR(a, b, eps) T_CHECK(t_near((float)(a), (float)(b), (float)(eps)))

void test_math3d(void);
void test_camera(void);
void test_eventlog(void);
void bench(void);

#endif /* TEST_H */