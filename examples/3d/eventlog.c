#include "eventlog.h"
#include <stdio.h>
#include <stdarg.h>

static char s_buf[EVLOG_MAX][160];
static int  s_count = 0;

void evlog_init(void) { s_count = 0; }

void evlog_push_at(double seconds, const char *fmt, ...) {
  char msg[128];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  int i = s_count % EVLOG_MAX;
  snprintf(s_buf[i], sizeof(s_buf[i]), "[%5.1fs] %s", seconds, msg);
  s_count++;
}

int evlog_size(void) { return s_count < EVLOG_MAX ? s_count : EVLOG_MAX; }

const char *evlog_get_recent(int k) {
  if (k < 0 || k >= evlog_size()) { return ""; }
  int start = s_count - evlog_size();   /* oldest retained line index */
  return s_buf[(start + k) % EVLOG_MAX];
}