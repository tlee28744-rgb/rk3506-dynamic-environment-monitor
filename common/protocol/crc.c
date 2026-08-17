#include "crc.h"

uint8_t protocol_crc8_smbus(const uint8_t *data, size_t length)
{
    uint8_t crc = 0x00;

    for (size_t index = 0; index < length; ++index) {
        crc ^= data[index];
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80U) != 0U
                      ? (uint8_t)((crc << 1U) ^ 0x07U)
                      : (uint8_t)(crc << 1U);
        }
    }

    return crc;
}

uint16_t protocol_crc16_ccitt_false(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFF;

    for (size_t index = 0; index < length; ++index) {
        crc ^= (uint16_t)data[index] << 8U;
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000U) != 0U
                      ? (uint16_t)((crc << 1U) ^ 0x1021U)
                      : (uint16_t)(crc << 1U);
        }
    }

    return crc;
}
