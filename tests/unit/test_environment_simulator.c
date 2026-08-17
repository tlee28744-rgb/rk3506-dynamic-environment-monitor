#include "environment_simulator.h"

#include <stdio.h>

static int failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,          \
                    #condition);                                               \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

static double absolute(double value)
{
    return value < 0.0 ? -value : value;
}

static int status_equal(const EnvironmentStatus *left,
                        const EnvironmentStatus *right)
{
    return left->temperature_c == right->temperature_c &&
           left->humidity_percent == right->humidity_percent &&
           left->pressure_hpa == right->pressure_hpa &&
           left->altitude_m == right->altitude_m &&
           left->oxygen_percent == right->oxygen_percent &&
           left->co2_ppm == right->co2_ppm &&
           left->h2s_ppm == right->h2s_ppm &&
           left->ch4_lel == right->ch4_lel &&
           left->heading_degree == right->heading_degree &&
           left->x == right->x && left->y == right->y &&
           left->compass_valid == right->compass_valid &&
           left->illumination_enabled == right->illumination_enabled &&
           left->alarm_red_enabled == right->alarm_red_enabled &&
           left->alarm_yellow_enabled == right->alarm_yellow_enabled &&
           left->alarm_green_enabled == right->alarm_green_enabled &&
           left->alarm_buzzer_enabled == right->alarm_buzzer_enabled &&
           left->touch_valid == right->touch_valid &&
           left->data_valid == right->data_valid;
}

static void test_fixed_seed_is_repeatable(void)
{
    EnvironmentSimulator first;
    EnvironmentSimulator second;
    environment_simulator_init(&first, 123456U);
    environment_simulator_init(&second, 123456U);

    for (int index = 0; index < 100; ++index) {
        environment_simulator_update(&first);
        environment_simulator_update(&second);
        CHECK(status_equal(&first.current, &second.current));
    }
}

static void test_ranges_and_smooth_changes(void)
{
    EnvironmentSimulator simulator;
    environment_simulator_init(&simulator, 42U);

    for (int index = 0; index < 10000; ++index) {
        const EnvironmentStatus previous = simulator.current;
        environment_simulator_update(&simulator);
        const EnvironmentStatus *status = environment_simulator_status(&simulator);

        CHECK(status != NULL);
        CHECK(status->temperature_c >= -40.0 && status->temperature_c <= 100.0);
        CHECK(status->humidity_percent >= 0.0 && status->humidity_percent <= 100.0);
        CHECK(status->pressure_hpa >= 800.0 && status->pressure_hpa <= 1100.0);
        CHECK(status->oxygen_percent >= 18.0 && status->oxygen_percent <= 23.0);
        CHECK(status->co2_ppm >= 300.0 && status->co2_ppm <= 5000.0);
        CHECK(status->h2s_ppm >= 0.0 && status->h2s_ppm <= 100.0);
        CHECK(status->ch4_lel >= 0.0 && status->ch4_lel <= 100.0);
        CHECK(status->heading_degree >= 0.0 && status->heading_degree <= 359.9);

        CHECK(absolute(status->temperature_c - previous.temperature_c) <= 0.200001);
        CHECK(absolute(status->humidity_percent - previous.humidity_percent) <= 0.500001);
        CHECK(absolute(status->pressure_hpa - previous.pressure_hpa) <= 0.400001);
        CHECK(absolute(status->oxygen_percent - previous.oxygen_percent) <= 0.030001);
        CHECK(absolute(status->co2_ppm - previous.co2_ppm) <= 8.000001);
        CHECK(absolute(status->heading_degree - previous.heading_degree) <= 1.000001);
    }
}

int main(void)
{
    test_fixed_seed_is_repeatable();
    test_ranges_and_smooth_changes();
    CHECK(environment_simulator_status(NULL) == NULL);

    if (failures != 0) {
        fprintf(stderr, "%d test assertion(s) failed\n", failures);
        return 1;
    }
    puts("simulator_unit_tests: PASS");
    return 0;
}
