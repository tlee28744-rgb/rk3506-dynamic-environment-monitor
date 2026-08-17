#include "byte_order.h"
#include "command_codec.h"
#include "crc.h"
#include "frame_codec.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,          \
                    #condition);                                               \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

static void test_crc_standard_vectors(void)
{
    static const uint8_t data[] = "123456789";
    CHECK(protocol_crc8_smbus(data, sizeof(data) - 1U) == 0xF4);
    CHECK(protocol_crc16_ccitt_false(data, sizeof(data) - 1U) == 0x29B1);
}

static void test_byte_order(void)
{
    uint8_t data[4] = {0};
    protocol_write_be32(data, 0x12345678U);
    CHECK(memcmp(data, (uint8_t[]){0x12, 0x34, 0x56, 0x78}, 4) == 0);
    CHECK(protocol_read_be32(data) == 0x12345678U);

    protocol_write_be16(data, 0xABCDU);
    CHECK(data[0] == 0xAB && data[1] == 0xCD);
    CHECK(protocol_read_be16(data) == 0xABCDU);
}

static void test_device_frame_vector(void)
{
    static const uint8_t expected[PROTOCOL_LONG_FRAME_SIZE] = {
        0xAA, 0xBB, 0x01, 0x30, 0x00, 0x00, 0x00, 0x01,
        0x07, 0xEA, 0x08, 0x11, 0x09, 0x31, 0x09, 0x4A,
        0x04, 0x26, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0x01,
        0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE3, 0xBE
    };
    const ProtocolDevicePayload payload = {
        .year = 2026,
        .month = 8,
        .day = 17,
        .hour = 9,
        .minute = 49,
        .second = 9,
        .memory_free_percent = 74,
        .cpu_usage_percent = 4,
        .disk_usage_percent = 38,
        .heartbeat_interval_seconds = 2,
        .key_5_state = PROTOCOL_UNAVAILABLE_U8,
        .key_f_state = PROTOCOL_UNAVAILABLE_U8,
        .battery_percent = PROTOCOL_UNAVAILABLE_U8,
        .light_state = PROTOCOL_UNAVAILABLE_U8,
        .backlight_enabled = 1,
        .backlight_level = 5,
        .buzzer_enabled = 0,
    };
    uint8_t actual[PROTOCOL_LONG_FRAME_SIZE];

    CHECK(protocol_encode_device_frame(1, &payload, actual, sizeof(actual)) ==
          PROTOCOL_LONG_FRAME_SIZE);
    CHECK(memcmp(actual, expected, sizeof(expected)) == 0);
    CHECK(protocol_validate_long_frame(actual, sizeof(actual)) == 1);

    actual[16] ^= 1U;
    CHECK(protocol_validate_long_frame(actual, sizeof(actual)) == 0);
}

static void test_environment_frame_vector(void)
{
    static const uint8_t expected[PROTOCOL_LONG_FRAME_SIZE] = {
        0xEE, 0xFF, 0x21, 0x30, 0x00, 0x00, 0x00, 0x01,
        0x00, 0xFD, 0x02, 0x26, 0x27, 0x94, 0x04, 0xD2,
        0x00, 0xD1, 0x03, 0x20, 0x00, 0x0C, 0x00, 0x23,
        0x04, 0xD2, 0x03, 0xE8, 0x01, 0xF4, 0x00, 0x01,
        0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x01, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x3D
    };
    const ProtocolEnvironmentPayload payload = {
        .temperature_deci_c = 253,
        .humidity_deci_percent = 550,
        .pressure_deci_hpa = 10132,
        .altitude_deci_m = 1234,
        .oxygen_deci_percent = 209,
        .co2_ppm = 800,
        .h2s_deci_ppm = 12,
        .ch4_deci_lel = 35,
        .heading_deci_degree = 1234,
        .x = 1000,
        .y = 500,
        .compass_valid = 1,
        .illumination_enabled = 1,
        .alarm_red_enabled = 0,
        .alarm_yellow_enabled = 0,
        .alarm_green_enabled = 1,
        .alarm_buzzer_enabled = 0,
        .touch_valid = 1,
        .data_valid = 1,
    };
    uint8_t actual[PROTOCOL_LONG_FRAME_SIZE];

    CHECK(protocol_encode_environment_frame(1, &payload, actual,
                                             sizeof(actual)) ==
          PROTOCOL_LONG_FRAME_SIZE);
    CHECK(memcmp(actual, expected, sizeof(expected)) == 0);
    CHECK(protocol_validate_long_frame(actual, sizeof(actual)) == 1);
}

static void test_invalid_arguments(void)
{
    uint8_t output[PROTOCOL_LONG_FRAME_SIZE];
    ProtocolDevicePayload payload = {0};

    CHECK(protocol_encode_device_frame(0, NULL, output, sizeof(output)) == -1);
    CHECK(protocol_encode_device_frame(0, &payload, NULL, sizeof(output)) == -1);
    CHECK(protocol_encode_device_frame(0, &payload, output,
                                       sizeof(output) - 1U) == -1);
    CHECK(protocol_validate_long_frame(NULL, sizeof(output)) == 0);
    CHECK(protocol_validate_long_frame(output, sizeof(output) - 1U) == 0);
}

static void test_control_vectors(void)
{
    static const uint8_t backlight_on[] = {
        0x55, 0xAA, 0x01, 0x01, 0x00, 0x00, 0x00, 0x82};
    static const uint8_t level_five[] = {
        0x55, 0xAA, 0x02, 0x05, 0x00, 0x00, 0x00, 0x7C};
    static const uint8_t buzzer_off[] = {
        0x55, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x00, 0x50};
    static const uint8_t set_time[] = {
        0x55, 0xAA, 0x04, 0x07, 0xEA, 0x08, 0x11, 0x09, 0x31, 0x09, 0x73};
    static const uint8_t success_ack[] = {
        0xAA, 0x55, 0x01, 0x01, 0x00, 0x00, 0x00, 0x69};

    uint8_t output[PROTOCOL_TIME_FRAME_SIZE];
    ProtocolControlCommand command = {
        .function_code = PROTOCOL_FUNCTION_BACKLIGHT_ENABLE,
        .value = 1,
    };
    CHECK(protocol_encode_control_command(&command, output, sizeof(output)) == 8);
    CHECK(memcmp(output, backlight_on, sizeof(backlight_on)) == 0);

    command.function_code = PROTOCOL_FUNCTION_BACKLIGHT_LEVEL;
    command.value = 5;
    CHECK(protocol_encode_control_command(&command, output, sizeof(output)) == 8);
    CHECK(memcmp(output, level_five, sizeof(level_five)) == 0);

    command.function_code = PROTOCOL_FUNCTION_BUZZER_ENABLE;
    command.value = 0;
    CHECK(protocol_encode_control_command(&command, output, sizeof(output)) == 8);
    CHECK(memcmp(output, buzzer_off, sizeof(buzzer_off)) == 0);

    command = (ProtocolControlCommand){
        .function_code = PROTOCOL_FUNCTION_SET_TIME,
        .date_time = {.year = 2026, .month = 8, .day = 17,
                      .hour = 9, .minute = 49, .second = 9},
    };
    CHECK(protocol_encode_control_command(&command, output, sizeof(output)) == 11);
    CHECK(memcmp(output, set_time, sizeof(set_time)) == 0);

    ProtocolControlCommand decoded;
    CHECK(protocol_decode_control_command(set_time, sizeof(set_time), &decoded) ==
          PROTOCOL_CODEC_OK);
    CHECK(decoded.function_code == PROTOCOL_FUNCTION_SET_TIME);
    CHECK(decoded.date_time.year == 2026 && decoded.date_time.second == 9);

    ProtocolControlAck ack = {
        .function_code = PROTOCOL_FUNCTION_BACKLIGHT_ENABLE,
        .success = 1,
    };
    CHECK(protocol_encode_control_ack(&ack, output, sizeof(output)) == 8);
    CHECK(memcmp(output, success_ack, sizeof(success_ack)) == 0);

    ProtocolControlAck decoded_ack;
    CHECK(protocol_decode_control_ack(success_ack, sizeof(success_ack), &decoded_ack) ==
          PROTOCOL_CODEC_OK);
    CHECK(decoded_ack.function_code == PROTOCOL_FUNCTION_BACKLIGHT_ENABLE);
    CHECK(decoded_ack.success == 1);

    output[7] ^= 1U;
    CHECK(protocol_decode_control_ack(output, 8, &decoded_ack) ==
          PROTOCOL_CODEC_INVALID_CRC);
}

int main(void)
{
    test_crc_standard_vectors();
    test_byte_order();
    test_device_frame_vector();
    test_environment_frame_vector();
    test_control_vectors();
    test_invalid_arguments();

    if (failures != 0) {
        fprintf(stderr, "%d test assertion(s) failed\n", failures);
        return 1;
    }

    puts("protocol_unit_tests: PASS");
    return 0;
}
