#include "test.h"
#include "math3d.h"
#include "camera.h"
#include "eventlog.h"
#include <time.h>

int t_pass = 0, t_fail = 0;

/* ---- micro-benchmarks (performance metrics, reported in successful run) --- */

static void bench_lookat(void) {
  v3 eye = { 4, 3, 6 }, cen = { 0, 0, 0 }, up = { 0, 1, 0 };
  float m[16];
  const int N = 2000000;
  clock_t t0 = clock();
  for (int i = 0; i < N; i++) { mat_lookat(m, eye, cen, up); }
  clock_t t1 = clock();
  double s = (double)(t1 - t0) / CLOCKS_PER_SEC;
  if (s > 0) {
    printf("bench mat_lookat : %d iter, %.3f s, %.2f M ops/s, %.1f ns/op\n",
           N, s, (N / s) / 1e6, s / N * 1e9);
  }
}

static void bench_cam_dir(void) {
  cam_init();
  volatile float sink = 0;
  const int N = 2000000;
  clock_t t0 = clock();
  for (int i = 0; i < N; i++) {
    cam_fly_look(0.001f, 0.0f);
    sink += cam_fly_dir().x;
  }
  clock_t t1 = clock();
  double sec = (double)(t1 - t0) / CLOCKS_PER_SEC;
  if (sec > 0) {
    printf("bench cam_fly    : %d iter, %.3f s, %.2f M ops/s, %.1f ns/op\n",
           N, sec, (N / sec) / 1e6, sec / N * 1e9);
  }
  (void) sink;
}

static void bench_eventlog(void) {
  evlog_init();
  const int N = 200000;
  clock_t t0 = clock();
  for (int i = 0; i < N; i++) { evlog_push_at(i / 1000.0, "event number %d", i); }
  clock_t t1 = clock();
  double sec = (double)(t1 - t0) / CLOCKS_PER_SEC;
  if (sec > 0) {
    printf("bench evlog_push : %d iter, %.3f s, %.2f M ops/s, %.1f ns/op\n",
           N, sec, (N / sec) / 1e6, sec / N * 1e9);
  }
}

void bench(void) {
  bench_lookat();
  bench_cam_dir();
  bench_eventlog();
}

int main(void) {
  test_math3d();
  test_camera();
  test_eventlog();

  printf("== unit tests: %d passed, %d failed ==\n", t_pass, t_fail);
  bench();
  return t_fail ? 1 : 0;
}