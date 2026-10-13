/*
** eventlog.h — fixed ring buffer of formatted event lines with time stamps.
** Pure C (no SDL / GL / Windows), so it is directly unit-testable. Time is
** injected by the caller (evlog_push_at) to keep this module clock-agnostic.
*/

#ifndef EVENTLOG_H
#define EVENTLOG_H

#define EVLOG_MAX 64

void evlog_init(void);
/* `seconds` = elapsed seconds provided by the caller. */
void evlog_push_at(double seconds, const char *fmt, ...);

int  evlog_size(void);                 /* number of retained lines (<= EVLOG_MAX) */
/* k in [0, evlog_size()), oldest retained -> newest. Never NULL on valid k. */
const char *evlog_get_recent(int k);

#endif /* EVENTLOG_H */