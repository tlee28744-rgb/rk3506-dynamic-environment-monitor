#define _POSIX_C_SOURCE 200809L

#include "system_monitor.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

static int read_cpu_ticks(uint64_t *total_ticks, uint64_t *idle_ticks)
{
    FILE *file = fopen("/proc/stat", "r");
    if (file == NULL) {
        return -1;
    }

    unsigned long long user = 0;
    unsigned long long nice = 0;
    unsigned long long system = 0;
    unsigned long long idle = 0;
    unsigned long long iowait = 0;
    unsigned long long irq = 0;
    unsigned long long softirq = 0;
    unsigned long long steal = 0;
    const int fields = fscanf(file,
                              "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
                              &user, &nice, &system, &idle, &iowait, &irq,
                              &softirq, &steal);
    const int close_result = fclose(file);
    if (fields < 4 || close_result != 0) {
        return -1;
    }

    *idle_ticks = (uint64_t)idle + (uint64_t)iowait;
    *total_ticks = (uint64_t)user + (uint64_t)nice + (uint64_t)system +
                   *idle_ticks + (uint64_t)irq + (uint64_t)softirq +
                   (uint64_t)steal;
    return 0;
}

void system_monitor_init(SystemMonitor *monitor)
{
    if (monitor != NULL) {
        memset(monitor, 0, sizeof(*monitor));
    }
}

int system_monitor_sample_cpu(SystemMonitor *monitor, double *usage_percent)
{
    if (monitor == NULL || usage_percent == NULL) {
        errno = EINVAL;
        return -1;
    }

    uint64_t total = 0;
    uint64_t idle = 0;
    if (read_cpu_ticks(&total, &idle) != 0) {
        return -1;
    }

    if (!monitor->has_previous_cpu_sample) {
        monitor->previous_total_ticks = total;
        monitor->previous_idle_ticks = idle;
        monitor->has_previous_cpu_sample = 1;
        errno = EAGAIN;
        return -1;
    }

    const uint64_t total_delta = total - monitor->previous_total_ticks;
    const uint64_t idle_delta = idle - monitor->previous_idle_ticks;
    monitor->previous_total_ticks = total;
    monitor->previous_idle_ticks = idle;
    if (total_delta == 0U || idle_delta > total_delta) {
        errno = EAGAIN;
        return -1;
    }

    *usage_percent = 100.0 * (double)(total_delta - idle_delta) /
                     (double)total_delta;
    return 0;
}

int system_monitor_read_memory_free(double *free_percent)
{
    if (free_percent == NULL) {
        errno = EINVAL;
        return -1;
    }

    FILE *file = fopen("/proc/meminfo", "r");
    if (file == NULL) {
        return -1;
    }

    unsigned long long total_kib = 0;
    unsigned long long available_kib = 0;
    char line[256];
    while (fgets(line, sizeof(line), file) != NULL) {
        if (sscanf(line, "MemTotal: %llu kB", &total_kib) == 1) {
            continue;
        }
        if (sscanf(line, "MemAvailable: %llu kB", &available_kib) == 1) {
            continue;
        }
    }
    const int close_result = fclose(file);
    if (close_result != 0 || total_kib == 0U || available_kib > total_kib) {
        errno = EIO;
        return -1;
    }

    *free_percent = 100.0 * (double)available_kib / (double)total_kib;
    return 0;
}

int system_monitor_read_disk_usage(const char *mount_path, double *usage_percent)
{
    if (mount_path == NULL || usage_percent == NULL) {
        errno = EINVAL;
        return -1;
    }

    struct statvfs statistics;
    if (statvfs(mount_path, &statistics) != 0) {
        return -1;
    }

    if (statistics.f_blocks == 0U) {
        errno = EIO;
        return -1;
    }

    *usage_percent = 100.0 *
                     (1.0 - ((double)statistics.f_bavail /
                             (double)statistics.f_blocks));
    if (*usage_percent < 0.0) {
        *usage_percent = 0.0;
    } else if (*usage_percent > 100.0) {
        *usage_percent = 100.0;
    }
    return 0;
}

int system_monitor_read_local_time(struct tm *local_time)
{
    if (local_time == NULL) {
        errno = EINVAL;
        return -1;
    }

    const time_t now = time(NULL);
    if (now == (time_t)-1 || localtime_r(&now, local_time) == NULL) {
        return -1;
    }
    return 0;
}
