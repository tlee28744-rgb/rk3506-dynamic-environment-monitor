#ifndef RK3506_BACKLIGHT_H
#define RK3506_BACKLIGHT_H

#include <stdint.h>

typedef struct {
    int mock_enabled;
    int enabled;
    uint8_t level;
    char pwmchip_path[128];
    unsigned period_ns;
} Backlight;

int backlight_init(Backlight *backlight, int mock_enabled,
                   const char *pwmchip_path, unsigned period_ns);
int backlight_set_enable(Backlight *backlight, int enabled);
int backlight_set_level(Backlight *backlight, uint8_t level);
int backlight_get_status(
    const Backlight *backlight,
    int *enabled,
    uint8_t *level);

#endif
