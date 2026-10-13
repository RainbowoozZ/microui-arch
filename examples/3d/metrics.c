#include "metrics.h"

#include <windows.h>
#include <psapi.h>
#include <pdh.h>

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

void metrics_init(void) {
  s_mem.dwLength = sizeof(s_mem);
  gpu_init_query();
}

void metrics_step(float dt) {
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

void metrics_shutdown(void) {
  if (s_gpu_ok) { PdhCloseQuery(s_gpu_query); }
}

float metrics_fps(void) { return s_fps; }
float metrics_cpu(void) { return s_cpu; }
float metrics_gpu(void) { return s_gpu; }
int   metrics_gpu_ok(void) { return s_gpu_ok; }
unsigned long long metrics_ram_total(void) { return s_mem.ullTotalPhys; }
unsigned long long metrics_prog_ws(void) { return s_prog_ws; }