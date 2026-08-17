#define _POSIX_C_SOURCE 200809L

#include "time_service.h"

#include <errno.h>
#include <time.h>

int time_service_set(const ProtocolDateTime *date_time, int mock_enabled)
{
    if (date_time == NULL || date_time->year < 1970U ||
        date_time->year > 2099U || date_time->month < 1U ||
        date_time->month > 12U || date_time->day < 1U ||
        date_time->day > 31U || date_time->hour > 23U ||
        date_time->minute > 59U || date_time->second > 59U) {
        errno = EINVAL;
        return -1;
    }

    struct tm requested = {
        .tm_year = (int)date_time->year - 1900,
        .tm_mon = (int)date_time->month - 1,
        .tm_mday = date_time->day,
        .tm_hour = date_time->hour,
        .tm_min = date_time->minute,
        .tm_sec = date_time->second,
        .tm_isdst = -1,
    };
    const struct tm original = requested;
    const time_t timestamp = mktime(&requested);
    if (timestamp == (time_t)-1 || requested.tm_year != original.tm_year ||
        requested.tm_mon != original.tm_mon ||
        requested.tm_mday != original.tm_mday ||
        requested.tm_hour != original.tm_hour ||
        requested.tm_min != original.tm_min ||
        requested.tm_sec != original.tm_sec) {
        errno = EINVAL;
        return -1;
    }

    if (mock_enabled) {
        return 0;
    }

    const struct timespec value = {.tv_sec = timestamp, .tv_nsec = 0};
    return clock_settime(CLOCK_REALTIME, &value);
}
