#include "app_config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *text)
{
    while (isspace((unsigned char)*text)) {
        ++text;
    }

    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) {
        --end;
    }
    *end = '\0';
    return text;
}

static int copy_text(char *destination, size_t size, const char *source)
{
    const size_t length = strlen(source);
    if (length >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(destination, source, length + 1U);
    return 0;
}

static int parse_int(const char *text, int minimum, int maximum, int *result)
{
    char *end = NULL;
    errno = 0;
    const long value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *trim(end) != '\0' ||
        value < minimum || value > maximum) {
        errno = EINVAL;
        return -1;
    }
    *result = (int)value;
    return 0;
}

static int apply_value(AppConfig *config, const char *key, const char *value)
{
    int parsed = 0;
    if (strcmp(key, "device") == 0) {
        return copy_text(config->serial_device, sizeof(config->serial_device), value);
    }
    if (strcmp(key, "baud_rate") == 0) {
        if (parse_int(value, 1, 10000000, &parsed) != 0 ||
            (parsed != 9600 && parsed != 115200)) {
            errno = EINVAL;
            return -1;
        }
        config->baud_rate = parsed;
        return 0;
    }
    if (strcmp(key, "reconnect_ms") == 0) {
        return parse_int(value, 100, 60000, &config->reconnect_ms);
    }
    if (strcmp(key, "device_period_ms") == 0) {
        return parse_int(value, 100, 60000, &config->device_period_ms);
    }
    if (strcmp(key, "environment_period_ms") == 0) {
        return parse_int(value, 100, 60000, &config->environment_period_ms);
    }
    if (strcmp(key, "monitor_period_ms") == 0) {
        return parse_int(value, 100, 60000, &config->monitor_period_ms);
    }
    if (strcmp(key, "ack_timeout_ms") == 0) {
        return parse_int(value, 50, 10000, &config->ack_timeout_ms);
    }
    if (strcmp(key, "disk_mount") == 0) {
        return copy_text(config->disk_mount, sizeof(config->disk_mount), value);
    }
    if (strcmp(key, "backlight_pwmchip") == 0) {
        return copy_text(config->backlight_pwmchip,
                         sizeof(config->backlight_pwmchip), value);
    }
    if (strcmp(key, "backlight_period_ns") == 0) {
        return parse_int(value, 1000, 1000000000, &config->backlight_period_ns);
    }
    if (strcmp(key, "buzzer_gpiochip") == 0) {
        return copy_text(config->buzzer_gpiochip,
                         sizeof(config->buzzer_gpiochip), value);
    }
    if (strcmp(key, "buzzer_line_offset") == 0) {
        return parse_int(value, 0, 1023, &config->buzzer_line_offset);
    }
    if (strcmp(key, "random_seed") == 0) {
        char *end = NULL;
        errno = 0;
        const unsigned long seed = strtoul(value, &end, 0);
        if (errno != 0 || end == value || *trim(end) != '\0' ||
            seed > UINT32_MAX) {
            errno = EINVAL;
            return -1;
        }
        config->random_seed = (uint32_t)seed;
        return 0;
    }
    if (strcmp(key, "enabled") == 0) {
        if (parse_int(value, 0, 1, &parsed) != 0) {
            return -1;
        }
        config->mock_enabled = parsed;
        return 0;
    }
    return 1;
}

void app_config_defaults(AppConfig *config)
{
    if (config == NULL) {
        return;
    }
    *config = (AppConfig){
        .serial_device = "/dev/ttyS5",
        .baud_rate = 115200,
        .reconnect_ms = 1000,
        .device_period_ms = 500,
        .environment_period_ms = 1000,
        .monitor_period_ms = 1000,
        .ack_timeout_ms = 300,
        .disk_mount = "/",
        .random_seed = 123456U,
        .mock_enabled = 0,
        .backlight_pwmchip = "/sys/class/pwm/pwmchip0",
        .backlight_period_ns = 250000,
        .buzzer_gpiochip = "/dev/gpiochip0",
        .buzzer_line_offset = 24,
    };
}

int app_config_load(AppConfig *config, const char *path)
{
    if (config == NULL || path == NULL) {
        errno = EINVAL;
        return -1;
    }

    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return -1;
    }

    char line[512];
    unsigned line_number = 0;
    int result = 0;
    while (fgets(line, sizeof(line), file) != NULL) {
        ++line_number;
        char *content = trim(line);
        if (*content == '\0' || *content == '#' || *content == ';' ||
            *content == '[') {
            continue;
        }

        char *separator = strchr(content, '=');
        if (separator == NULL) {
            fprintf(stderr, "[WARN] config:%u missing '='\n", line_number);
            result = -1;
            continue;
        }
        *separator = '\0';
        const char *key = trim(content);
        const char *value = trim(separator + 1);
        const int apply_result = apply_value(config, key, value);
        if (apply_result < 0) {
            fprintf(stderr, "[WARN] config:%u invalid %s=%s\n",
                    line_number, key, value);
            result = -1;
        } else if (apply_result > 0) {
            fprintf(stderr, "[DEBUG] config:%u ignored key %s\n",
                    line_number, key);
        }
    }

    if (ferror(file) || fclose(file) != 0) {
        return -1;
    }
    return result;
}

int app_config_parse_arguments(
    AppConfig *config,
    int argc,
    char **argv,
    const char **config_path)
{
    for (int index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--mock") == 0) {
            config->mock_enabled = 1;
        } else if (strcmp(argv[index], "--config") == 0 && index + 1 < argc) {
            *config_path = argv[++index];
        } else if (strcmp(argv[index], "--serial") == 0 && index + 1 < argc) {
            if (copy_text(config->serial_device, sizeof(config->serial_device),
                          argv[++index]) != 0) {
                return -1;
            }
        } else if (strcmp(argv[index], "--baud") == 0 && index + 1 < argc) {
            if (apply_value(config, "baud_rate", argv[++index]) != 0) {
                return -1;
            }
        } else if (strcmp(argv[index], "--help") == 0) {
            return 1;
        } else {
            fprintf(stderr, "Unknown or incomplete argument: %s\n", argv[index]);
            errno = EINVAL;
            return -1;
        }
    }
    return 0;
}

void app_config_print_usage(const char *program_name)
{
    printf("Usage: %s [--config path] [--serial device] [--baud 9600|115200] [--mock]\n",
           program_name);
}
