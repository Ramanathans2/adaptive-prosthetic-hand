/**
 * @file  estop_demo.c
 * @brief Latches a SYNTHETIC emergency stop and brakes the simulated motors.
 * The link "E-stop active -> hal_motor_stop_all" is made in this demo; the
 * safety supervisor that will do it automatically is not written yet.
 * Exit code 0 = every step behaved as expected.
 */
#include <stdio.h>
#include "config/system_config.h"
#include "mock/mock_motor.h"
#include "mock/mock_safety.h"

#define EXPECT(expr, want) do { int got_ = (int)(expr); \
    printf("%-52s -> %d %s\n", #expr, got_, got_ == (int)(want) ? "(expected)" : "(UNEXPECTED)"); \
    if (got_ != (int)(want)) return 1; } while (0)

static int running_motors(void) {
    int n = 0;
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        motor_status_t st;
        if (hal_motor_get_status(ch, &st) == HAL_OK && st == MOTOR_STATUS_RUNNING) n++;
    }
    return n;
}

int main(void) {
    system_config_t cfg;

    EXPECT(hal_safety_is_estop_active(), true);   /* fail-safe before init */
    EXPECT(system_config_get_default(&cfg), HAL_OK);
    EXPECT(hal_safety_register_driver(mock_safety_get_interface()), HAL_OK);
    EXPECT(hal_safety_init(), HAL_OK);
    EXPECT(hal_safety_is_estop_active(), false);
    EXPECT(hal_motor_register_driver(mock_motor_get_interface()), HAL_OK);
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        if (hal_motor_init(ch, &cfg.motors[ch]) != HAL_OK ||
            hal_motor_set_speed(ch, MOTOR_DIR_FORWARD, 128) != HAL_OK) return 1;
    }
    EXPECT(running_motors(), 5);

    printf("\nE-stop button pressed (SYNTHETIC)\n");
    EXPECT(hal_safety_trigger_estop(FAULT_HARDWARE_ESTOP), HAL_OK);
    EXPECT(hal_safety_is_estop_active(), true);
    if (hal_safety_is_estop_active()) EXPECT(hal_motor_stop_all(true), HAL_OK);
    EXPECT(running_motors(), 0);

    printf("\nThe stop stays latched until it is reset on purpose\n");
    EXPECT(hal_safety_clear_fault(FAULT_HARDWARE_ESTOP), HAL_ERR_SAFETY_INTERLOCK);
    EXPECT(hal_safety_is_estop_active(), true);
    EXPECT(hal_safety_reset_estop(), HAL_OK);
    EXPECT(hal_safety_is_estop_active(), false);
    EXPECT(running_motors(), 0);
    EXPECT(hal_safety_deinit(), HAL_OK);
    printf("DEMO RESULT: OK\n");
    return 0;
}
