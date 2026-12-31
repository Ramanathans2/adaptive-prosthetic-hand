/**
 * @file  servo_demo.c
 * @brief Sweeps the simulated MG90S servo and shows the travel-limit protection.
 * Exit code 0 = every step behaved as expected.
 */
#include <stdio.h>
#include "config/system_config.h"
#include "mock/mock_servo.h"

#define EXPECT(expr, want) do { int got_ = (int)(expr); \
    printf("%-52s -> %d %s\n", #expr, got_, got_ == (int)(want) ? "(expected)" : "(UNEXPECTED)"); \
    if (got_ != (int)(want)) return 1; } while (0)

int main(void) {
    static const float ANGLE[] = { 15.0f, 45.0f, 90.0f, 135.0f, 165.0f, 90.0f };
    system_config_t cfg;

    EXPECT(system_config_get_default(&cfg), HAL_OK);
    EXPECT(hal_servo_register_driver(mock_servo_get_interface()), HAL_OK);
    EXPECT(hal_servo_init(&cfg.servo), HAL_OK);

    printf("\nSYNTHETIC sweep, allowed travel %.0f-%.0f deg\n", (double)cfg.servo.min_angle_deg, (double)cfg.servo.max_angle_deg);
    printf("%8s %10s\n", "angle", "pulse[us]");
    for (size_t i = 0; i < sizeof ANGLE / sizeof ANGLE[0]; i++) {
        uint16_t pulse = 0;
        if (hal_servo_set_angle(ANGLE[i]) != HAL_OK) { printf("UNEXPECTED rejection\n"); return 1; }
        mock_servo_get_commanded_pulse_us(&pulse);
        printf("%8.1f %10u\n", (double)ANGLE[i], (unsigned)pulse);
    }

    printf("\nUnsafe commands are refused\n");
    EXPECT(hal_servo_set_angle(5.0f), HAL_ERR_OUT_OF_RANGE);
    EXPECT(hal_servo_set_angle(175.0f), HAL_ERR_OUT_OF_RANGE);
    EXPECT(hal_servo_set_pulse_us(3000), HAL_ERR_OUT_OF_RANGE);
    EXPECT(hal_servo_deinit(), HAL_OK);
    printf("DEMO RESULT: OK\n");
    return 0;
}
