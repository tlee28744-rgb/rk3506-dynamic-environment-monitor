#include "backlight.h"
#include "buzzer.h"
#include "control_parser.h"
#include "time_service.h"

#include <errno.h>
#include <stdio.h>

static int failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "FAIL %s:%d: %s errno=%d\n", __FILE__,           \
                    __LINE__, #condition, errno);                              \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

static void test_mock_drivers(void)
{
    Backlight backlight;
    Buzzer buzzer;
    int enabled = -1;
    uint8_t level = 0;
    CHECK(backlight_init(&backlight, 1, "/mock/pwmchip0", 250000) == 0);
    CHECK(backlight_set_enable(&backlight, 1) == 0);
    CHECK(backlight_set_level(&backlight, 3) == 0);
    CHECK(backlight_get_status(&backlight, &enabled, &level) == 0);
    CHECK(enabled == 1 && level == 3);
    CHECK(backlight_set_level(&backlight, 0) == -1 && errno == EINVAL);

    CHECK(buzzer_init(&buzzer, 1, "/mock/gpiochip0", 24) == 0);
    CHECK(buzzer_set_enable(&buzzer, 1) == 0);
    CHECK(buzzer_get_status(&buzzer, &enabled) == 0 && enabled == 1);

    buzzer_close(&buzzer);
}

static void test_time_validation(void)
{
    const ProtocolDateTime leap_day = {
        .year = 2024, .month = 2, .day = 29, .hour = 12, .minute = 0, .second = 0};
    const ProtocolDateTime invalid_day = {
        .year = 2025, .month = 2, .day = 29, .hour = 12, .minute = 0, .second = 0};
    CHECK(time_service_set(&leap_day, 1) == 0);
    CHECK(time_service_set(&invalid_day, 1) == -1 && errno == EINVAL);
}

static void test_stream_parser(void)
{
    static const uint8_t first[] = {
        0x55, 0xAA, 0x01, 0x01, 0x00, 0x00, 0x00, 0x82};
    static const uint8_t second[] = {
        0x55, 0xAA, 0x02, 0x05, 0x00, 0x00, 0x00, 0x7C};
    uint8_t damaged[sizeof(first)];
    for (size_t index = 0; index < sizeof(first); ++index) {
        damaged[index] = first[index];
    }
    damaged[7] ^= 1U;

    ControlParser parser;
    ProtocolControlCommand command;
    int error = 0;
    control_parser_init(&parser);

    control_parser_feed(&parser, (const uint8_t *)"noise", 5);
    control_parser_feed(&parser, first, 3);
    CHECK(control_parser_next(&parser, &command, &error) == 0);
    control_parser_feed(&parser, first + 3, sizeof(first) - 3);
    control_parser_feed(&parser, second, sizeof(second));
    CHECK(control_parser_next(&parser, &command, &error) == 1);
    CHECK(command.function_code == 1 && command.value == 1);
    CHECK(control_parser_next(&parser, &command, &error) == 1);
    CHECK(command.function_code == 2 && command.value == 5);

    control_parser_feed(&parser, damaged, sizeof(damaged));
    CHECK(control_parser_next(&parser, &command, &error) == -1);
    CHECK(error == PROTOCOL_CODEC_INVALID_CRC && parser.crc_errors == 1);
}

static void test_ack_parser(void)
{
    static const uint8_t ack[] = {
        0xAA, 0x55, 0x01, 0x01, 0x00, 0x00, 0x00, 0x69};
    ControlParser parser;
    ControlEvent event;
    int error = 0;
    control_parser_init(&parser);
    control_parser_feed(&parser, ack, sizeof(ack));
    CHECK(control_parser_next_event(&parser, &event, &error) == 1);
    CHECK(event.type == CONTROL_EVENT_ACK);
    CHECK(event.ack.function_code == 1 && event.ack.success == 1);
}

int main(void)
{
    test_mock_drivers();
    test_time_validation();
    test_stream_parser();
    test_ack_parser();
    if (failures != 0) {
        fprintf(stderr, "%d assertion(s) failed\n", failures);
        return 1;
    }
    puts("board_control_tests: PASS");
    return 0;
}
