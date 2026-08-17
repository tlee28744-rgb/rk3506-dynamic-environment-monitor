#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "serial_port.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

static speed_t baud_to_speed(int baud_rate)
{
    switch (baud_rate) {
    case 9600:
        return B9600;
    case 115200:
        return B115200;
    default:
        return (speed_t)0;
    }
}

int serial_port_open(const char *device, int baud_rate)
{
    const speed_t speed = baud_to_speed(baud_rate);
    if (device == NULL || speed == (speed_t)0) {
        errno = EINVAL;
        return -1;
    }

    const int descriptor = open(device, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (descriptor < 0) {
        return -1;
    }

    struct termios options;
    if (tcgetattr(descriptor, &options) != 0) {
        close(descriptor);
        return -1;
    }

    cfmakeraw(&options);
    options.c_cflag |= CLOCAL | CREAD;
    options.c_cflag &= ~(PARENB | CSTOPB | CRTSCTS | CSIZE);
    options.c_cflag |= CS8;
    options.c_cc[VMIN] = 0;
    options.c_cc[VTIME] = 0;
    if (cfsetispeed(&options, speed) != 0 ||
        cfsetospeed(&options, speed) != 0 ||
        tcsetattr(descriptor, TCSANOW, &options) != 0 ||
        tcflush(descriptor, TCIOFLUSH) != 0) {
        close(descriptor);
        return -1;
    }

    return descriptor;
}

int serial_port_write_all(int descriptor, const uint8_t *data, size_t size)
{
    if (descriptor < 0 || data == NULL) {
        errno = EINVAL;
        return -1;
    }

    size_t written = 0;
    while (written < size) {
        const ssize_t result = write(descriptor, data + written, size - written);
        if (result > 0) {
            written += (size_t)result;
            continue;
        }
        if (result < 0 && errno == EINTR) {
            continue;
        }
        if (result < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            struct pollfd event = {.fd = descriptor, .events = POLLOUT};
            const int poll_result = poll(&event, 1, 1000);
            if (poll_result > 0) {
                continue;
            }
            if (poll_result < 0 && errno == EINTR) {
                continue;
            }
        }
        return -1;
    }
    return 0;
}

int serial_port_read_available(
    int descriptor,
    uint8_t *data,
    size_t capacity,
    size_t *bytes_read)
{
    if (descriptor < 0 || data == NULL || capacity == 0U || bytes_read == NULL) {
        errno = EINVAL;
        return -1;
    }
    *bytes_read = 0;
    const ssize_t result = read(descriptor, data, capacity);
    if (result > 0) {
        *bytes_read = (size_t)result;
        return 0;
    }
    if (result == 0 || errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
        return 0;
    }
    return -1;
}
