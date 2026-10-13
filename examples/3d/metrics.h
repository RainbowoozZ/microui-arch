/*
** metrics.h — live performance meters (Windows only).
**
** FPS (smoothed), total CPU %, total RAM, this process' working set, and GPU
** utilisation via PDH "GPU Engine" counters. Not unit-tested (it is thin
** Windows-API glue); the pure/formatting-free parts live elsewhere.
*/

#ifndef METRICS_H
#define METRICS_H

void metrics_init(void);
void metrics_step(float dt);   /* FPS every frame; CPU/RAM/GPU throttled ~2 Hz */
void metrics_shutdown(void);

float metrics_fps(void);                       /* frames / second            */
float metrics_cpu(void);                       /* percent 0..100             */
float metrics_gpu(void);                       /* percent 0..100 (if ok)     */
int   metrics_gpu_ok(void);                    /* PDH GPU counter available  */
unsigned long long metrics_ram_total(void);    /* bytes, physical total      */
unsigned long long metrics_prog_ws(void);      /* bytes, this process WS     */

#endif /* METRICS_H */