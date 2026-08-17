#define _POSIX_C_SOURCE 200809L

#include "app_config.h"
#include "backlight.h"
#include "buzzer.h"
#include "command_codec.h"
#include "control_parser.h"
#include "environment_simulator.h"
#include "frame_codec.h"
#include "serial_port.h"
#include "system_monitor.h"
#include "time_service.h"

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stop_requested = 0;

enum { DEVICE_MAX_RETRIES = 3 };

typedef struct {
    int active;
    uint8_t frame[PROTOCOL_LONG_FRAME_SIZE];
    uint32_t sequence;
    unsigned attempts;
    int64_t deadline_ms;
} PendingDeviceFrame;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static int64_t monotonic_milliseconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1;
    }
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static uint8_t rounded_percent(double value)
{
    if (value <= 0.0) {
        return 0;
    }
    if (value >= 100.0) {
        return 100;
    }
    return (uint8_t)(value + 0.5);
}

static uint16_t rounded_u16(double value, double scale)
{
    const double scaled = value * scale;
    if (scaled <= 0.0) {
        return 0;
    }
    if (scaled >= 65535.0) {
        return UINT16_MAX;
    }
    return (uint16_t)(scaled + 0.5);
}

static int16_t rounded_i16(double value, double scale)
{
    const double scaled = value * scale;
    if (scaled <= -32768.0) {
        return INT16_MIN;
    }
    if (scaled >= 32767.0) {
        return INT16_MAX;
    }
    return (int16_t)(scaled < 0.0 ? scaled - 0.5 : scaled + 0.5);
}

static void populate_time(ProtocolDevicePayload *payload)
{
    struct tm local_time;
    if (system_monitor_read_local_time(&local_time) != 0) {
        fprintf(stderr, "[WARN] unable to read system time: %s\n", strerror(errno));
        return;
    }
    payload->year = (uint16_t)(local_time.tm_year + 1900);
    payload->month = (uint8_t)(local_time.tm_mon + 1);
    payload->day = (uint8_t)local_time.tm_mday;
    payload->hour = (uint8_t)local_time.tm_hour;
    payload->minute = (uint8_t)local_time.tm_min;
    payload->second = (uint8_t)local_time.tm_sec;
}

static ProtocolEnvironmentPayload environment_to_protocol(
    const EnvironmentStatus *status)
{
    return (ProtocolEnvironmentPayload){
        .temperature_deci_c = rounded_i16(status->temperature_c, 10.0),
        .humidity_deci_percent = rounded_u16(status->humidity_percent, 10.0),
        .pressure_deci_hpa = rounded_u16(status->pressure_hpa, 10.0),
        .altitude_deci_m = rounded_i16(status->altitude_m, 10.0),
        .oxygen_deci_percent = rounded_u16(status->oxygen_percent, 10.0),
        .co2_ppm = rounded_u16(status->co2_ppm, 1.0),
        .h2s_deci_ppm = rounded_u16(status->h2s_ppm, 10.0),
        .ch4_deci_lel = rounded_u16(status->ch4_lel, 10.0),
        .heading_deci_degree = rounded_u16(status->heading_degree, 10.0),
        .x = status->x,
        .y = status->y,
        .compass_valid = (uint16_t)status->compass_valid,
        .illumination_enabled = (uint8_t)status->illumination_enabled,
        .alarm_red_enabled = (uint8_t)status->alarm_red_enabled,
        .alarm_yellow_enabled = (uint8_t)status->alarm_yellow_enabled,
        .alarm_green_enabled = (uint8_t)status->alarm_green_enabled,
        .alarm_buzzer_enabled = (uint8_t)status->alarm_buzzer_enabled,
        .touch_valid = (uint8_t)status->touch_valid,
        .data_valid = (uint8_t)status->data_valid,
    };
}

static int send_frame(int *descriptor, const uint8_t *frame, size_t size)
{
    if (*descriptor < 0) {
        return -1;
    }
    if (serial_port_write_all(*descriptor, frame, size) != 0) {
        fprintf(stderr, "[ERROR] serial write failed: %s\n", strerror(errno));
        close(*descriptor);
        *descriptor = -1;
        return -1;
    }
    return 0;
}

static int execute_control_command(
    const ProtocolControlCommand *command,
    Backlight *backlight,
    Buzzer *buzzer,
    int mock_enabled,
    ProtocolDevicePayload *device)
{
    int result = -1;
    switch (command->function_code) {
    case PROTOCOL_FUNCTION_BACKLIGHT_ENABLE:
        if (command->value <= 1U) {
            result = backlight_set_enable(backlight, command->value);
        } else {
            errno = EINVAL;
        }
        break;
    case PROTOCOL_FUNCTION_BACKLIGHT_LEVEL:
        if (command->value >= 1U && command->value <= 5U) {
            result = backlight_set_level(backlight, command->value);
        } else {
            errno = EINVAL;
        }
        break;
    case PROTOCOL_FUNCTION_BUZZER_ENABLE:
        if (command->value <= 1U) {
            result = buzzer_set_enable(buzzer, command->value);
        } else {
            errno = EINVAL;
        }
        break;
    case PROTOCOL_FUNCTION_SET_TIME:
        result = time_service_set(&command->date_time, mock_enabled);
        break;
    default:
        errno = EINVAL;
        break;
    }

    if (result == 0) {
        int enabled = 0;
        uint8_t level = 0;
        if (backlight_get_status(backlight, &enabled, &level) == 0) {
            device->backlight_enabled = (uint8_t)enabled;
            device->backlight_level = level;
        }
        if (buzzer_get_status(buzzer, &enabled) == 0) {
            device->buzzer_enabled = (uint8_t)enabled;
        }
        fprintf(stderr, "[INFO] control executed func=0x%02X value=%u mock=%d\n",
                command->function_code, command->value, mock_enabled);
    } else {
        fprintf(stderr, "[ERROR] control failed func=0x%02X: %s\n",
                command->function_code, strerror(errno));
    }
    return result;
}

static void send_control_ack(
    int *descriptor,
    uint8_t function_code,
    int success)
{
    uint8_t frame[PROTOCOL_ACK_FRAME_SIZE];
    const ProtocolControlAck ack = {
        .function_code = function_code,
        .success = success != 0 ? 1U : 0U,
    };
    if (protocol_encode_control_ack(&ack, frame, sizeof(frame)) > 0 &&
        send_frame(descriptor, frame, sizeof(frame)) == 0) {
        fprintf(stderr, "[INFO] sent control ACK func=0x%02X success=%d\n",
                function_code, success != 0);
    }
}

static void process_serial_input(
    int *descriptor,
    ControlParser *parser,
    Backlight *backlight,
    Buzzer *buzzer,
    int mock_enabled,
    ProtocolDevicePayload *device,
    PendingDeviceFrame *pending)
{
    if (*descriptor < 0) {
        return;
    }

    for (;;) {
        uint8_t input[256];
        size_t bytes_read = 0;
        if (serial_port_read_available(*descriptor, input, sizeof(input),
                                       &bytes_read) != 0) {
            fprintf(stderr, "[ERROR] serial read failed: %s\n", strerror(errno));
            close(*descriptor);
            *descriptor = -1;
            control_parser_init(parser);
            return;
        }
        if (bytes_read == 0U) {
            break;
        }
        control_parser_feed(parser, input, bytes_read);
    }

    for (;;) {
        ControlEvent event;
        int codec_error = PROTOCOL_CODEC_OK;
        const int parse_result = control_parser_next_event(parser, &event,
                                                           &codec_error);
        if (parse_result == 0) {
            break;
        }
        if (parse_result < 0) {
            if (codec_error == PROTOCOL_CODEC_INVALID_CRC) {
                fprintf(stderr, "[WARN] control CRC8 failed; frame discarded\n");
            } else {
                fprintf(stderr, "[WARN] invalid control frame error=%d\n",
                        codec_error);
            }
            continue;
        }

        if (event.type == CONTROL_EVENT_ACK) {
            if (pending->active &&
                event.ack.function_code == PROTOCOL_DEVICE_FRAME_ID &&
                event.ack.success != 0U) {
                fprintf(stderr, "[INFO] device ACK seq=%u attempts=%u\n",
                        pending->sequence, pending->attempts);
                pending->active = 0;
            } else {
                fprintf(stderr, "[DEBUG] ignored delayed/unexpected ACK func=0x%02X success=%u\n",
                        event.ack.function_code, event.ack.success);
            }
            continue;
        }

        ProtocolControlCommand *command = &event.command;
        fprintf(stderr, "[INFO] received control func=0x%02X\n",
                command->function_code);
        const int success = execute_control_command(
                                command, backlight, buzzer, mock_enabled,
                                device) == 0;
        send_control_ack(descriptor, command->function_code, success);
        if (*descriptor < 0) {
            control_parser_init(parser);
            return;
        }
    }
}

int main(int argc, char **argv)
{
    AppConfig config;
    const char *config_path = "config/config.ini";
    app_config_defaults(&config);

    const int argument_result = app_config_parse_arguments(
        &config, argc, argv, &config_path);
    if (argument_result > 0) {
        app_config_print_usage(argv[0]);
        return 0;
    }
    if (argument_result < 0) {
        app_config_print_usage(argv[0]);
        return 2;
    }

    if (app_config_load(&config, config_path) != 0) {
        fprintf(stderr, "[WARN] config load incomplete (%s): %s; defaults/valid values retained\n",
                config_path, strerror(errno));
    }
    /* Command line must override file values. */
    if (app_config_parse_arguments(&config, argc, argv, &config_path) < 0) {
        return 2;
    }

    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);

    fprintf(stderr,
            "[INFO] starting serial=%s baud=%d mock=%d seed=%u\n",
            config.serial_device, config.baud_rate, config.mock_enabled,
            config.random_seed);

    SystemMonitor monitor;
    system_monitor_init(&monitor);
    double cpu_usage = 0.0;
    double memory_free = 0.0;
    double disk_usage = 0.0;
    (void)system_monitor_sample_cpu(&monitor, &cpu_usage);

    EnvironmentSimulator simulator;
    environment_simulator_init(&simulator, config.random_seed);

    Backlight backlight;
    Buzzer buzzer;
    if (backlight_init(&backlight, config.mock_enabled,
                       config.backlight_pwmchip,
                       (unsigned)config.backlight_period_ns) != 0) {
        fprintf(stderr, "[ERROR] backlight init failed: %s\n", strerror(errno));
    }
    if (buzzer_init(&buzzer, config.mock_enabled, config.buzzer_gpiochip,
                    (unsigned)config.buzzer_line_offset) != 0) {
        fprintf(stderr, "[ERROR] buzzer init failed: %s\n", strerror(errno));
    }
    ControlParser control_parser;
    control_parser_init(&control_parser);

    ProtocolDevicePayload device = {
        .heartbeat_interval_seconds = 2,
        .key_5_state = PROTOCOL_UNAVAILABLE_U8,
        .key_f_state = PROTOCOL_UNAVAILABLE_U8,
        .battery_percent = PROTOCOL_UNAVAILABLE_U8,
        .light_state = PROTOCOL_UNAVAILABLE_U8,
        .backlight_enabled = 0,
        .backlight_level = 5,
        .buzzer_enabled = 0,
    };

    int serial_descriptor = -1;
    uint32_t device_sequence = 0;
    uint32_t environment_sequence = 0;
    PendingDeviceFrame pending_device = {0};
    int64_t now = monotonic_milliseconds();
    int64_t next_connect = now;
    int64_t next_monitor = now;
    int64_t next_device = now;
    int64_t next_environment = now;

    while (!stop_requested) {
        now = monotonic_milliseconds();
        if (now < 0) {
            fprintf(stderr, "[ERROR] clock_gettime failed: %s\n", strerror(errno));
            break;
        }

        if (serial_descriptor < 0 && now >= next_connect) {
            serial_descriptor = serial_port_open(config.serial_device,
                                                 config.baud_rate);
            if (serial_descriptor < 0) {
                fprintf(stderr, "[WARN] serial open failed: %s; retrying\n",
                        strerror(errno));
                next_connect = now + config.reconnect_ms;
            } else {
                control_parser_init(&control_parser);
                fprintf(stderr, "[INFO] serial connected: %s\n",
                        config.serial_device);
            }
        }

        process_serial_input(&serial_descriptor, &control_parser, &backlight,
                             &buzzer, config.mock_enabled, &device,
                             &pending_device);

        if (pending_device.active && now >= pending_device.deadline_ms) {
            if (pending_device.attempts <= DEVICE_MAX_RETRIES) {
                if (send_frame(&serial_descriptor, pending_device.frame,
                               sizeof(pending_device.frame)) == 0) {
                    ++pending_device.attempts;
                    pending_device.deadline_ms = now + config.ack_timeout_ms;
                    fprintf(stderr, "[WARN] device ACK timeout; retransmit seq=%u attempt=%u/%u\n",
                            pending_device.sequence, pending_device.attempts,
                            DEVICE_MAX_RETRIES + 1U);
                } else {
                    pending_device.deadline_ms = now + config.reconnect_ms;
                }
            } else {
                fprintf(stderr, "[ERROR] device ACK failed seq=%u after %u sends\n",
                        pending_device.sequence, pending_device.attempts);
                pending_device.active = 0;
            }
        }

        if (now >= next_monitor) {
            if (system_monitor_sample_cpu(&monitor, &cpu_usage) == 0) {
                device.cpu_usage_percent = rounded_percent(cpu_usage);
            }
            if (system_monitor_read_memory_free(&memory_free) == 0) {
                device.memory_free_percent = rounded_percent(memory_free);
            }
            if (system_monitor_read_disk_usage(config.disk_mount, &disk_usage) == 0) {
                device.disk_usage_percent = rounded_percent(disk_usage);
            }
            next_monitor = now + config.monitor_period_ms;
        }

        if (now >= next_device && !pending_device.active) {
            populate_time(&device);
            const uint32_t candidate_sequence = device_sequence + 1U;
            if (protocol_encode_device_frame(candidate_sequence, &device,
                                             pending_device.frame,
                                             sizeof(pending_device.frame)) > 0 &&
                send_frame(&serial_descriptor, pending_device.frame,
                           sizeof(pending_device.frame)) == 0) {
                device_sequence = candidate_sequence;
                pending_device.active = 1;
                pending_device.sequence = candidate_sequence;
                pending_device.attempts = 1;
                pending_device.deadline_ms = now + config.ack_timeout_ms;
                fprintf(stderr, "[INFO] sent device frame seq=%u\n", device_sequence);
            }
            next_device = now + config.device_period_ms;
        }

        if (now >= next_environment) {
            uint8_t frame[PROTOCOL_LONG_FRAME_SIZE];
            environment_simulator_update(&simulator);
            const ProtocolEnvironmentPayload environment = environment_to_protocol(
                environment_simulator_status(&simulator));
            const uint32_t candidate_sequence = environment_sequence + 1U;
            if (protocol_encode_environment_frame(candidate_sequence,
                                                  &environment, frame,
                                                  sizeof(frame)) > 0 &&
                send_frame(&serial_descriptor, frame, sizeof(frame)) == 0) {
                environment_sequence = candidate_sequence;
                fprintf(stderr, "[INFO] sent environment frame seq=%u\n",
                        environment_sequence);
            }
            next_environment = now + config.environment_period_ms;
        }

        struct timespec delay = {.tv_sec = 0, .tv_nsec = 20000000L};
        nanosleep(&delay, NULL);
    }

    if (serial_descriptor >= 0) {
        close(serial_descriptor);
    }
    buzzer_close(&buzzer);
    fprintf(stderr, "[INFO] stopped\n");
    return 0;
}
