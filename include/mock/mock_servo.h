/**
 * @file mock_servo.h
 * @brief Desktop mock adapter for MG90S Auxiliary Servo
 */

#ifndef MOCK_SERVO_H
#define MOCK_SERVO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_servo.h"

const hal_servo_interface_t* mock_servo_get_interface(void);
hal_status_t mock_servo_get_commanded_angle(float *out_angle_deg);
hal_status_t mock_servo_get_commanded_pulse_us(uint16_t *out_pulse_us);
hal_status_t mock_servo_set_simulated_angle(float angle_deg);
void mock_servo_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_SERVO_H */
