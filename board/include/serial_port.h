#ifndef RK3506_SERIAL_PORT_H
#define RK3506_SERIAL_PORT_H

#include <stddef.h>
#include <stdint.h>

int serial_port_open(const char *device, int baud_rate);
int serial_port_write_all(int file_descriptor, const uint8_t *data, size_t size);
int serial_port_read_available(
    int file_descriptor,
    uint8_t *data,
    size_t capacity,
    size_t *bytes_read);

#endif
