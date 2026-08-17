#ifndef RK3506_BUZZER_H
#define RK3506_BUZZER_H

typedef struct {
    int mock_enabled;
    int enabled;
    int line_handle_fd;
} Buzzer;

int buzzer_init(Buzzer *buzzer, int mock_enabled,
                const char *gpiochip_path, unsigned line_offset);
int buzzer_set_enable(Buzzer *buzzer, int enabled);
int buzzer_get_status(const Buzzer *buzzer, int *enabled);
void buzzer_close(Buzzer *buzzer);

#endif
