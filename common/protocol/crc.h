#ifndef RK3506_CRC_H
#define RK3506_CRC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint8_t protocol_crc8_smbus(const uint8_t *data, size_t length);
uint16_t protocol_crc16_ccitt_false(const uint8_t *data, size_t length);

#ifdef __cplusplus
}
#endif

#endif
