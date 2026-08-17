#include "environment_simulator.h"

#include <stddef.h>

static uint32_t next_random(EnvironmentSimulator *simulator)
{
    uint32_t value = simulator->random_state;
    value ^= value << 13U;
    value ^= value >> 17U;
    value ^= value << 5U;
    simulator->random_state = value;
    return value;
}

static double random_signed(EnvironmentSimulator *simulator)
{
    const uint32_t value = next_random(simulator) & 0xFFFFU;
    return ((double)value / 32767.5) - 1.0;
}

static double clamp(double value, double minimum, double maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

static double step(
    EnvironmentSimulator *simulator,
    double value,
    double maximum_delta,
    double minimum,
    double maximum)
{
    return clamp(value + random_signed(simulator) * maximum_delta,
                 minimum, maximum);
}

void environment_simulator_init(EnvironmentSimulator *simulator, uint32_t seed)
{
    if (simulator == NULL) {
        return;
    }

    simulator->random_state = seed != 0U ? seed : 0x6D2B79F5U;
    simulator->update_count = 0;
    simulator->current = (EnvironmentStatus){
        .temperature_c = 25.0,
        .humidity_percent = 55.0,
        .pressure_hpa = 1013.2,
        .altitude_m = 120.0,
        .oxygen_percent = 20.9,
        .co2_ppm = 650.0,
        .h2s_ppm = 1.0,
        .ch4_lel = 2.0,
        .heading_degree = 90.0,
        .x = 1024,
        .y = 1024,
        .compass_valid = 1,
        .illumination_enabled = 1,
        .alarm_red_enabled = 0,
        .alarm_yellow_enabled = 0,
        .alarm_green_enabled = 1,
        .alarm_buzzer_enabled = 0,
        .touch_valid = 0,
        .data_valid = 1,
    };
}

void environment_simulator_update(EnvironmentSimulator *simulator)
{
    if (simulator == NULL) {
        return;
    }

    EnvironmentStatus *status = &simulator->current;
    status->temperature_c = step(simulator, status->temperature_c, 0.2, -40.0, 100.0);
    status->humidity_percent = step(simulator, status->humidity_percent, 0.5, 0.0, 100.0);
    status->pressure_hpa = step(simulator, status->pressure_hpa, 0.4, 800.0, 1100.0);
    status->altitude_m = step(simulator, status->altitude_m, 0.3, -500.0, 3000.0);
    status->oxygen_percent = step(simulator, status->oxygen_percent, 0.03, 18.0, 23.0);
    status->co2_ppm = step(simulator, status->co2_ppm, 8.0, 300.0, 5000.0);
    status->h2s_ppm = step(simulator, status->h2s_ppm, 0.1, 0.0, 100.0);
    status->ch4_lel = step(simulator, status->ch4_lel, 0.2, 0.0, 100.0);
    status->heading_degree = step(simulator, status->heading_degree, 1.0, 0.0, 359.9);

    ++simulator->update_count;
}

const EnvironmentStatus *environment_simulator_status(
    const EnvironmentSimulator *simulator)
{
    return simulator != NULL ? &simulator->current : NULL;
}
