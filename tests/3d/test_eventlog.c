#include "test.h"
#include "eventlog.h"

void test_eventlog(void) {
  evlog_init();
  T_CHECK(evlog_size() == 0);

  evlog_push_at(0.0, "%s", "hello");
  evlog_push_at(1.5, "num %d", 42);
  T_CHECK(evlog_size() == 2);
  T_CHECK(strstr(evlog_get_recent(0), "hello") != NULL);
  T_CHECK(strstr(evlog_get_recent(1), "num 42") != NULL);
  T_CHECK(strstr(evlog_get_recent(1), "[  1.5s]") != NULL);

  /* ring wrap: push far more than the capacity */
  for (int i = 0; i < 200; i++) { evlog_push_at(2.0 + i / 10.0, "e%d", i); }
  T_CHECK(evlog_size() == EVLOG_MAX);
  T_CHECK(strstr(evlog_get_recent(0),               "e136") != NULL); /* oldest */
  T_CHECK(strstr(evlog_get_recent(EVLOG_MAX - 1),   "e199") != NULL); /* newest */

  /* out-of-range access is safe (empty string), never a crash */
  T_CHECK(evlog_get_recent(-1)[0] == '\0');
  T_CHECK(evlog_get_recent(EVLOG_MAX)[0] == '\0');
}