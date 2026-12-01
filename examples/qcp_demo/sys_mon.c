/*
** sys_mon.c — live system resource samplers.
**
** Ported from microui-3d/examples/3d/metrics.c (same sampling math and
** 500 ms throttle; only the names changed). The Windows API work is plain
** glue, so there are no unit tests here.
*/

#include "sys_mon.h"

/* Port origin: microui-3d/examples/3d/metrics.c */

#ifdef _WIN32

#include <windows.h>
#include <psapi.h>
#include <pdh.h>
#include <stdlib.h>

static float       s_fps = 0.0f;
static float       s_cpu = 0.0f;
static float       s_gpu = 0.0f;
static int         s_gpu_ok = 0;
static ULONGLONG   s_cpu_idle = 0, s_cpu_total = 0;
static MEMORYSTATUSEX s_mem;
static SIZE_T      s_prog_ws = 0;
static PDH_HQUERY  s_gpu_query;
static PDH_HCOUNTER s_gpu_counter;
static ULONGLONG   s_last_sample = 0;

static void sample_cpu(void) {
  FILETIME idle, kern, user;
  if (!GetSystemTimes(&idle, &kern, &user)) { return; }
  ULONGLONG i = ((ULONGLONG) idle.dwHighDateTime << 32) | idle.dwLowDateTime;
  ULONGLONG k = ((ULONGLONG) kern.dwHighDateTime << 32) | kern.dwLowDateTime;
  ULONGLONG u = ((ULONGLONG) user.dwHighDateTime << 32) | user.dwLowDateTime;
  ULONGLONG total = k + u;
  if (s_cpu_total) {
    ULONGLONG di = i - s_cpu_idle, dt = total - s_cpu_total;
    if (dt) { s_cpu = 100.0f * (1.0f - (float) di / (float) dt); }
  }
  s_cpu_idle = i; s_cpu_total = total;
}

static void sample_mem(void) {
  s_mem.dwLength = sizeof(s_mem);
  GlobalMemoryStatusEx(&s_mem);
  PROCESS_MEMORY_COUNTERS pmc;
  pmc.cb = sizeof(pmc);
  if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
    s_prog_ws = pmc.WorkingSetSize;
  }
}

static void gpu_init_query(void) {
  if (PdhOpenQueryW(NULL, 0, &s_gpu_query) != ERROR_SUCCESS) { return; }
  PDH_STATUS st = PdhAddEnglishCounterW(
      s_gpu_query, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage",
      0, &s_gpu_counter);
  if (st != ERROR_SUCCESS) {
    st = PdhAddEnglishCounterW(s_gpu_query,
        L"\\GPU Engine(*)\\Utilization Percentage", 0, &s_gpu_counter);
  }
  if (st != ERROR_SUCCESS || PdhCollectQueryData(s_gpu_query) != ERROR_SUCCESS) {
    PdhCloseQuery(s_gpu_query);
    return;
  }
  s_gpu_ok = 1;
}

static void sample_gpu(void) {
  if (!s_gpu_ok) { return; }
  if (PdhCollectQueryData(s_gpu_query) != ERROR_SUCCESS) { return; }
  DWORD bsize = 0, n = 0;
  PdhGetFormattedCounterArrayW(s_gpu_counter, PDH_FMT_DOUBLE, &bsize, &n, NULL);
  if (!bsize) { s_gpu = 0.0f; return; }
  PDH_FMT_COUNTERVALUE_ITEM_W *items =
      (PDH_FMT_COUNTERVALUE_ITEM_W *) malloc(bsize);
  if (!items) { return; }
  if (PdhGetFormattedCounterArrayW(s_gpu_counter, PDH_FMT_DOUBLE,
                                   &bsize, &n, items) == ERROR_SUCCESS) {
    double sum = 0.0;
    for (DWORD i = 0; i < n; i++) {
      if (items[i].FmtValue.CStatus == ERROR_SUCCESS) {
        sum += items[i].FmtValue.doubleValue;
      }
    }
    s_gpu = (float) sum;                 /* clamp multi-engine sum to 0..100 */
    if (s_gpu < 0.0f)   { s_gpu = 0.0f; }
    if (s_gpu > 100.0f) { s_gpu = 100.0f; }
  }
  free(items);
}

void sys_mon_init(void) {
  s_mem.dwLength = sizeof(s_mem);
  gpu_init_query();
}

void sys_mon_step(float dt) {
  if (dt > 0.0f) {
    float inst = 1.0f / dt;
    s_fps = (s_fps <= 0.0f) ? inst : s_fps * 0.9f + inst * 0.1f;
  }
  ULONGLONG now = (ULONGLONG) GetTickCount64();
  if (now - s_last_sample >= 500) {
    s_last_sample = now;
    sample_cpu();
    sample_mem();
    sample_gpu();
  }
}

void sys_mon_shutdown(void) {
  if (s_gpu_ok) { PdhCloseQuery(s_gpu_query); }
}

float sys_mon_fps(void) { return s_fps; }
float sys_mon_cpu(void) { return s_cpu; }
float sys_mon_gpu(void) { return s_gpu; }
int   sys_mon_gpu_ok(void) { return s_gpu_ok; }
unsigned long long sys_mon_ram_total(void) { return s_mem.ullTotalPhys; }
unsigned long long sys_mon_ram_avail(void) { return s_mem.ullAvailPhys; }
unsigned long long sys_mon_prog_ws(void) { return s_prog_ws; }

#else  /* !_WIN32: no-op stubs so the demo still builds elsewhere */

void sys_mon_init(void) {}
void sys_mon_step(float dt) { (void) dt; }
void sys_mon_shutdown(void) {}

float sys_mon_fps(void) { return 0.0f; }
float sys_mon_cpu(void) { return 0.0f; }
float sys_mon_gpu(void) { return 0.0f; }
int   sys_mon_gpu_ok(void) { return 0; }
unsigned long long sys_mon_ram_total(void) { return 0; }
unsigned long long sys_mon_ram_avail(void) { return 0; }
unsigned long long sys_mon_prog_ws(void) { return 0; }

#endif /* _WIN32 */