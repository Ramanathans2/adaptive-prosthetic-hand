/**
 * @file    basic_usage.c
 * @module  Motor Control (MOD-07): minimal usage example
 * @brief   The smallest correct program using the motor HAL: register a driver,
 *          initialise one channel, drive it, stop it, shut it down, and check
 *          every return code.
 *
 * On a PC the driver is the mock (src/mock/mock_motor.c). On the ESP32-C6 the
 * only line that changes is the driver registration (a real adapter is NOT YET
 * WRITTEN; see README §9).
 *
 * Expected output: modules/motor_control/expected_output/basic_usage.txt
 */

#include <stdio.h>
#include "hal/hal_motor.h"
#include "mock/mock_motor.h"

#define FINGER_INDEX 1u

/* Stop the program with a message if a HAL call fails. */
#define TRY(call) do { \
    hal_status_t _r = (call); \
    if (_r != HAL_OK) { printf("FAILED: %s returned %d\n", #call, (int)_r); return 1; } \
    printf("ok: %s\n", #call); \
} while (0)

int main(void) {
    const motor_channel_config_t cfg = {
        .pwm_frequency_hz    = 20000, /* PWM carrier frequency                  */
        .pwm_resolution_bits = 8,     /* duty counts 0..255                     */
        .max_duty_percent    = 95     /* HAL rejects duty > 242                 */
    };
    motor_status_t status;

    TRY(hal_motor_register_driver(mock_motor_get_interface())); /* 1. choose driver */
    TRY(hal_motor_init(FINGER_INDEX, &cfg));                     /* 2. init channel  */
    TRY(hal_motor_set_speed(FINGER_INDEX, MOTOR_DIR_FORWARD, 128)); /* 3. close ~50 % */
    TRY(hal_motor_get_status(FINGER_INDEX, &status));
    printf("status = %d (1 = RUNNING)\n", (int)status);
    TRY(hal_motor_stop(FINGER_INDEX, true));                     /* 4. brake         */
    TRY(hal_motor_get_status(FINGER_INDEX, &status));
    printf("status = %d (0 = IDLE)\n", (int)status);
    TRY(hal_motor_deinit(FINGER_INDEX));                         /* 5. shut down     */
    return 0;
}
