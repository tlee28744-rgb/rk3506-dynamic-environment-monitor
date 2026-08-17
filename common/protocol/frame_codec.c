#include "frame_codec.h"

#include "byte_order.h"
#include "crc.h"

#include <string.h>

static int prepare_long_frame(
    uint8_t first_header,
    uint8_t second_header,
    uint8_t identifier,
    uint32_t sequence,
    uint8_t *output,
    size_t output_size)
{
    if (output == NULL || output_size < PROTOCOL_LONG_FRAME_SIZE) {
        return -1;
    }

    memset(output, 0, PROTOCOL_LONG_FRAME_SIZE);
    output[0] = first_header;
    output[1] = second_header;
    output[2] = identifier;
    output[3] = PROTOCOL_LONG_FRAME_SIZE;
    protocol_write_be32(&output[4], sequence);
    return 0;
}

static void finish_long_frame(uint8_t *output)
{
    const uint16_t crc = protocol_crc16_ccitt_false(output, PROTOCOL_LONG_DATA_END);
    protocol_write_be16(&output[PROTOCOL_LONG_DATA_END], crc);
}

int protocol_encode_device_frame(
    uint32_t sequence,
    const ProtocolDevicePayload *payload,
    uint8_t *output,
    size_t output_size)
{
    if (payload == NULL ||
        prepare_long_frame(0xAA, 0xBB, PROTOCOL_DEVICE_FRAME_ID,
                           sequence, output, output_size) != 0) {
        return -1;
    }

    protocol_write_be16(&output[8], payload->year);
    output[10] = payload->month;
    output[11] = payload->day;
    output[12] = payload->hour;
    output[13] = payload->minute;
    output[14] = payload->second;
    output[15] = payload->memory_free_percent;
    output[16] = payload->cpu_usage_percent;
    output[17] = payload->disk_usage_percent;
    output[18] = payload->heartbeat_interval_seconds;
    output[19] = payload->key_5_state;
    output[20] = payload->key_f_state;
    output[21] = payload->battery_percent;
    output[22] = payload->light_state;
    output[23] = payload->backlight_enabled;
    output[24] = payload->backlight_level;
    output[25] = payload->buzzer_enabled;

    finish_long_frame(output);
    return PROTOCOL_LONG_FRAME_SIZE;
}

int protocol_encode_environment_frame(
    uint32_t sequence,
    const ProtocolEnvironmentPayload *payload,
    uint8_t *output,
    size_t output_size)
{
    if (payload == NULL ||
        prepare_long_frame(0xEE, 0xFF, PROTOCOL_ENVIRONMENT_FRAME_ID,
                           sequence, output, output_size) != 0) {
        return -1;
    }

    protocol_write_be16(&output[8], (uint16_t)payload->temperature_deci_c);
    protocol_write_be16(&output[10], payload->humidity_deci_percent);
    protocol_write_be16(&output[12], payload->pressure_deci_hpa);
    protocol_write_be16(&output[14], (uint16_t)payload->altitude_deci_m);
    protocol_write_be16(&output[16], payload->oxygen_deci_percent);
    protocol_write_be16(&output[18], payload->co2_ppm);
    protocol_write_be16(&output[20], payload->h2s_deci_ppm);
    protocol_write_be16(&output[22], payload->ch4_deci_lel);
    protocol_write_be16(&output[24], payload->heading_deci_degree);
    protocol_write_be16(&output[26], payload->x);
    protocol_write_be16(&output[28], payload->y);
    protocol_write_be16(&output[30], payload->compass_valid);
    output[32] = payload->illumination_enabled;
    output[33] = payload->alarm_red_enabled;
    output[34] = payload->alarm_yellow_enabled;
    output[35] = payload->alarm_green_enabled;
    output[36] = payload->alarm_buzzer_enabled;
    output[37] = payload->touch_valid;
    output[38] = payload->data_valid;

    finish_long_frame(output);
    return PROTOCOL_LONG_FRAME_SIZE;
}

int protocol_validate_long_frame(const uint8_t *frame, size_t frame_size)
{
    if (frame == NULL || frame_size != PROTOCOL_LONG_FRAME_SIZE ||
        frame[3] != PROTOCOL_LONG_FRAME_SIZE) {
        return 0;
    }

    const int is_device = frame[0] == 0xAA && frame[1] == 0xBB &&
                          frame[2] == PROTOCOL_DEVICE_FRAME_ID;
    const int is_environment = frame[0] == 0xEE && frame[1] == 0xFF &&
                               frame[2] == PROTOCOL_ENVIRONMENT_FRAME_ID;
    if (!is_device && !is_environment) {
        return 0;
    }

    const uint16_t expected = protocol_crc16_ccitt_false(frame, PROTOCOL_LONG_DATA_END);
    const uint16_t received = protocol_read_be16(&frame[PROTOCOL_LONG_DATA_END]);
    return expected == received;
}
