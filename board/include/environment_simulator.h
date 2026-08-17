#ifndef RK3506_ENVIRONMENT_SIMULATOR_H
#define RK3506_ENVIRONMENT_SIMULATOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double temperature_c;
    double humidity_percent;
    double pressure_hpa;
    double altitude_m;
    double oxygen_percent;
    double co2_ppm;
    double h2s_ppm;
    double ch4_lel;
    double heading_degree;
    uint16_t x;
    uint16_t y;
    int compass_valid;
    int illumination_enabled;
    int alarm_red_enabled;
    int alarm_yellow_enabled;
    int alarm_green_enabled;
    int alarm_buzzer_enabled;
    int touch_valid;
    int data_valid;
} EnvironmentStatus;

typedef struct {
    uint32_t random_state;
    uint64_t update_count;
    EnvironmentStatus current;
} EnvironmentSimulator;

void environment_simulator_init(EnvironmentSimulator *simulator, uint32_t seed);
void environment_simulator_update(EnvironmentSimulator *simulator);
const EnvironmentStatus *environment_simulator_status(
    const EnvironmentSimulator *simulator);

#ifdef __cplusplus
}
#endif

#endif
