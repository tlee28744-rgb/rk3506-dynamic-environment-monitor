#define _POSIX_C_SOURCE 200809L

#include "system_monitor.h"

#include <errno.h>
#include <stdio.h>
#include <time.h>

static int failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "FAIL %s:%d: %s (errno=%d)\n", __FILE__,         \
                    __LINE__, #condition, errno);                              \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

int main(void)
{
    SystemMonitor monitor;
    double value = 0.0;
    struct tm local_time;
    struct timespec delay = {.tv_sec = 0, .tv_nsec = 100000000L};

    system_monitor_init(&monitor);
    CHECK(system_monitor_sample_cpu(&monitor, &value) == -1 && errno == EAGAIN);
    nanosleep(&delay, NULL);
    CHECK(system_monitor_sample_cpu(&monitor, &value) == 0);
    CHECK(value >= 0.0 && value <= 100.0);

    CHECK(system_monitor_read_memory_free(&value) == 0);
    CHECK(value >= 0.0 && value <= 100.0);

    CHECK(system_monitor_read_disk_usage("/", &value) == 0);
    CHECK(value >= 0.0 && value <= 100.0);

    CHECK(system_monitor_read_local_time(&local_time) == 0);
    CHECK(local_time.tm_mon >= 0 && local_time.tm_mon <= 11);

    if (failures != 0) {
        fprintf(stderr, "%d test assertion(s) failed\n", failures);
        return 1;
    }
    puts("system_monitor_tests: PASS");
    return 0;
}
