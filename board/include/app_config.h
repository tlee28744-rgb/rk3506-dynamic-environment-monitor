#ifndef RK3506_APP_CONFIG_H
#define RK3506_APP_CONFIG_H

#include <stddef.h>
#include <stdint.h>

enum { APP_PATH_SIZE = 256 };

typedef struct {
    char serial_device[APP_PATH_SIZE];
    int baud_rate;
    int reconnect_ms;
    int device_period_ms;
    int environment_period_ms;
    int monitor_period_ms;
    int ack_timeout_ms;
    char disk_mount[APP_PATH_SIZE];
    uint32_t random_seed;
    int mock_enabled;
    char backlight_pwmchip[APP_PATH_SIZE];
    int backlight_period_ns;
    char buzzer_gpiochip[APP_PATH_SIZE];
    int buzzer_line_offset;
} AppConfig;

void app_config_defaults(AppConfig *config);
int app_config_load(AppConfig *config, const char *path);
int app_config_parse_arguments(
    AppConfig *config,
    int argc,
    char **argv,
    const char **config_path);
void app_config_print_usage(const char *program_name);

#endif
