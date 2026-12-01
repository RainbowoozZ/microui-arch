/*
** sys_mon.h — live system resource meters (FPS / CPU / RAM / GPU).
**
** Windows-only sampler. FPS is smoothed every frame; the heavier OS queries
** (CPU via GetSystemTimes, RAM via GlobalMemoryStatusEx, GPU via PDH) are
** throttled to ~2 Hz. Non-Windows builds get no-op stubs.
*/

#ifndef SYS_MON_H
#define SYS_MON_H

void sys_mon_init(void);
void sys_mon_step(float dt);   /* FPS every frame; CPU/RAM/GPU throttled ~2 Hz */
void sys_mon_shutdown(void);

float sys_mon_fps(void);                       /* frames / second            */
float sys_mon_cpu(void);                       /* percent 0..100             */
float sys_mon_gpu(void);                       /* percent 0..100 (if ok)     */
int   sys_mon_gpu_ok(void);                    /* PDH GPU counter available  */
unsigned long long sys_mon_ram_total(void);    /* bytes, physical total      */
unsigned long long sys_mon_ram_avail(void);    /* bytes, physical available  */
unsigned long long sys_mon_prog_ws(void);      /* bytes, this process WS     */

#endif /* SYS_MON_H */