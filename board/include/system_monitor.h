#ifndef RK3506_SYSTEM_MONITOR_H
#define RK3506_SYSTEM_MONITOR_H

#include <stdint.h>
#include <time.h>

typedef struct {
    uint64_t previous_total_ticks;
    uint64_t previous_idle_ticks;
    int has_previous_cpu_sample;
} SystemMonitor;

void system_monitor_init(SystemMonitor *monitor);
int system_monitor_sample_cpu(SystemMonitor *monitor, double *usage_percent);
int system_monitor_read_memory_free(double *free_percent);
int system_monitor_read_disk_usage(const char *mount_path, double *usage_percent);
int system_monitor_read_local_time(struct tm *local_time);

#endif
