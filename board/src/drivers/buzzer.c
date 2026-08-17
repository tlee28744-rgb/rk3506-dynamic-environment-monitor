#include "buzzer.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int buzzer_init(Buzzer *buzzer, int mock_enabled,
                const char *gpiochip_path, unsigned line_offset)
{
    if (buzzer == NULL || gpiochip_path == NULL) {
        errno = EINVAL;
        return -1;
    }
    *buzzer = (Buzzer){.mock_enabled = mock_enabled != 0,
                       .enabled = 0, .line_handle_fd = -1};
    if (buzzer->mock_enabled) return 0;

    const int chip = open(gpiochip_path, O_RDONLY | O_CLOEXEC);
    if (chip < 0) return -1;
    struct gpiohandle_request request;
    memset(&request, 0, sizeof(request));
    request.lineoffsets[0] = line_offset;
    request.flags = GPIOHANDLE_REQUEST_OUTPUT;
    request.default_values[0] = 0;
    request.lines = 1;
    memcpy(request.consumer_label, "rk3506-buzzer", 14);
    if (ioctl(chip, GPIO_GET_LINEHANDLE_IOCTL, &request) != 0) {
        const int saved_errno = errno;
        close(chip);
        errno = saved_errno;
        return -1;
    }
    close(chip);
    buzzer->line_handle_fd = request.fd;
    return 0;
}

int buzzer_set_enable(Buzzer *buzzer, int enabled)
{
    if (buzzer == NULL || (enabled != 0 && enabled != 1)) {
        errno = EINVAL;
        return -1;
    }
    if (!buzzer->mock_enabled) {
        if (buzzer->line_handle_fd < 0) {
            errno = EBADF;
            return -1;
        }
        struct gpiohandle_data values;
        memset(&values, 0, sizeof(values));
        values.values[0] = (uint8_t)enabled;
        if (ioctl(buzzer->line_handle_fd, GPIOHANDLE_SET_LINE_VALUES_IOCTL,
                  &values) != 0) return -1;
    }
    buzzer->enabled = enabled;
    return 0;
}

int buzzer_get_status(const Buzzer *buzzer, int *enabled)
{
    if (buzzer == NULL || enabled == NULL) {
        errno = EINVAL;
        return -1;
    }
    *enabled = buzzer->enabled;
    return 0;
}

void buzzer_close(Buzzer *buzzer)
{
    if (buzzer != NULL && buzzer->line_handle_fd >= 0) {
        (void)close(buzzer->line_handle_fd);
        buzzer->line_handle_fd = -1;
    }
}
