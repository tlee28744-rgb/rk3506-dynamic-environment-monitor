#define _POSIX_C_SOURCE 200809L
#include "backlight.h"
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int write_number(const char *path, unsigned value)
{
    char text[32];
    const int length = snprintf(text, sizeof(text), "%u", value);
    const int descriptor = open(path, O_WRONLY | O_CLOEXEC);
    if (descriptor < 0) return -1;
    const ssize_t written = write(descriptor, text, (size_t)length);
    const int saved_errno = errno;
    const int close_result = close(descriptor);
    if (written != length) {
        errno = written < 0 ? saved_errno : EIO;
        return -1;
    }
    return close_result;
}

static int read_number(const char *path, unsigned *value)
{
    char text[32];
    const int descriptor = open(path, O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) return -1;
    const ssize_t length = read(descriptor, text, sizeof(text) - 1U);
    const int saved_errno = errno;
    close(descriptor);
    if (length <= 0) {
        errno = length < 0 ? saved_errno : EIO;
        return -1;
    }
    text[length] = '\0';
    unsigned parsed = 0;
    if (sscanf(text, "%u", &parsed) != 1) {
        errno = EINVAL;
        return -1;
    }
    *value = parsed;
    return 0;
}

static int pwm_path(const Backlight *backlight, const char *name,
                    char *output, size_t size)
{
    const int result = snprintf(output, size, "%s/pwm0/%s",
                                backlight->pwmchip_path, name);
    if (result < 0 || (size_t)result >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static unsigned duty_for_level(const Backlight *backlight, uint8_t level)
{
    return (backlight->period_ns * (unsigned)level) / 5U;
}

int backlight_init(Backlight *backlight, int mock_enabled,
                   const char *pwmchip_path, unsigned period_ns)
{
    if (backlight == NULL || pwmchip_path == NULL || period_ns == 0U ||
        strlen(pwmchip_path) >= sizeof(backlight->pwmchip_path)) {
        errno = EINVAL;
        return -1;
    }
    memset(backlight, 0, sizeof(*backlight));
    backlight->mock_enabled = mock_enabled != 0;
    backlight->level = 5;
    backlight->period_ns = period_ns;
    memcpy(backlight->pwmchip_path, pwmchip_path, strlen(pwmchip_path) + 1U);
    if (backlight->mock_enabled) return 0;

    char path[256];
    (void)snprintf(path, sizeof(path), "%s/pwm0", pwmchip_path);
    if (access(path, F_OK) != 0) {
        (void)snprintf(path, sizeof(path), "%s/export", pwmchip_path);
        if (write_number(path, 0) != 0) return -1;
        for (int attempt = 0; attempt < 20; ++attempt) {
            (void)snprintf(path, sizeof(path), "%s/pwm0", pwmchip_path);
            if (access(path, F_OK) == 0) break;
            const struct timespec delay = {.tv_sec = 0, .tv_nsec = 5000000L};
            nanosleep(&delay, NULL);
        }
        if (access(path, F_OK) != 0) {
            errno = ETIMEDOUT;
            return -1;
        }
    }

    unsigned current_enable = 0;
    if (pwm_path(backlight, "enable", path, sizeof(path)) != 0 ||
        read_number(path, &current_enable) != 0 ||
        (current_enable != 0U && write_number(path, 0) != 0) ||
        pwm_path(backlight, "period", path, sizeof(path)) != 0 ||
        write_number(path, period_ns) != 0 ||
        pwm_path(backlight, "duty_cycle", path, sizeof(path)) != 0 ||
        write_number(path, period_ns) != 0 ||
        pwm_path(backlight, "enable", path, sizeof(path)) != 0 ||
        write_number(path, 1) != 0) return -1;
    backlight->enabled = 1;
    return 0;
}

int backlight_set_enable(Backlight *backlight, int enabled)
{
    if (backlight == NULL || (enabled != 0 && enabled != 1)) {
        errno = EINVAL;
        return -1;
    }
    if (!backlight->mock_enabled) {
        char path[256];
        if (pwm_path(backlight, "enable", path, sizeof(path)) != 0 ||
            write_number(path, (unsigned)enabled) != 0) return -1;
    }
    backlight->enabled = enabled;
    return 0;
}

int backlight_set_level(Backlight *backlight, uint8_t level)
{
    if (backlight == NULL || level < 1U || level > 5U) {
        errno = EINVAL;
        return -1;
    }
    if (!backlight->mock_enabled) {
        char path[256];
        if (pwm_path(backlight, "duty_cycle", path, sizeof(path)) != 0 ||
            write_number(path, duty_for_level(backlight, level)) != 0) return -1;
    }
    backlight->level = level;
    return 0;
}

int backlight_get_status(const Backlight *backlight, int *enabled, uint8_t *level)
{
    if (backlight == NULL || enabled == NULL || level == NULL) {
        errno = EINVAL;
        return -1;
    }
    *enabled = backlight->enabled;
    *level = backlight->level;
    return 0;
}
