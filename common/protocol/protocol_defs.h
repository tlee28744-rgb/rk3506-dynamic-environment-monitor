#ifndef RK3506_PROTOCOL_DEFS_H
#define RK3506_PROTOCOL_DEFS_H

#include <stddef.h>
#include <stdint.h>

enum {
    PROTOCOL_LONG_FRAME_SIZE = 48,
    PROTOCOL_LONG_DATA_END = 46,
    PROTOCOL_CRC16_SIZE = 2,
    PROTOCOL_UNAVAILABLE_U8 = 0xFF
};

enum {
    PROTOCOL_CONTROL_FRAME_SIZE = 8,
    PROTOCOL_TIME_FRAME_SIZE = 11,
    PROTOCOL_ACK_FRAME_SIZE = 8
};

enum {
    PROTOCOL_FUNCTION_BACKLIGHT_ENABLE = 0x01,
    PROTOCOL_FUNCTION_BACKLIGHT_LEVEL = 0x02,
    PROTOCOL_FUNCTION_BUZZER_ENABLE = 0x03,
    PROTOCOL_FUNCTION_SET_TIME = 0x04
};

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} ProtocolDateTime;

typedef struct {
    uint8_t function_code;
    uint8_t value;
    ProtocolDateTime date_time;
} ProtocolControlCommand;

typedef struct {
    uint8_t function_code;
    uint8_t success;
} ProtocolControlAck;

enum {
    PROTOCOL_DEVICE_FRAME_ID = 0x01,
    PROTOCOL_ENVIRONMENT_FRAME_ID = 0x21
};

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t memory_free_percent;
    uint8_t cpu_usage_percent;
    uint8_t disk_usage_percent;
    uint8_t heartbeat_interval_seconds;
    uint8_t key_5_state;
    uint8_t key_f_state;
    uint8_t battery_percent;
    uint8_t light_state;
    uint8_t backlight_enabled;
    uint8_t backlight_level;
    uint8_t buzzer_enabled;
} ProtocolDevicePayload;

typedef struct {
    int16_t temperature_deci_c;
    uint16_t humidity_deci_percent;
    uint16_t pressure_deci_hpa;
    int16_t altitude_deci_m;
    uint16_t oxygen_deci_percent;
    uint16_t co2_ppm;
    uint16_t h2s_deci_ppm;
    uint16_t ch4_deci_lel;
    uint16_t heading_deci_degree;
    uint16_t x;
    uint16_t y;
    uint16_t compass_valid;
    uint8_t illumination_enabled;
    uint8_t alarm_red_enabled;
    uint8_t alarm_yellow_enabled;
    uint8_t alarm_green_enabled;
    uint8_t alarm_buzzer_enabled;
    uint8_t touch_valid;
    uint8_t data_valid;
} ProtocolEnvironmentPayload;

#endif
