/**
 * @file mock_motor.h
 * @brief Desktop mock adapter for 5-Channel Motor Driver (3x L293D)
 */

#ifndef MOCK_MOTOR_H
#define MOCK_MOTOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_motor.h"

typedef struct {
    motor_direction_t direction;
    uint8_t duty_cycle;
    motor_status_t status;
    float virtual_speed_rpm;
    float virtual_position_degrees;
    float current_draw_ma;
    bool stall_injected;
} mock_motor_channel_state_t;

const hal_motor_interface_t* mock_motor_get_interface(void);
hal_status_t mock_motor_get_channel_state(uint8_t channel, mock_motor_channel_state_t *out_state);
hal_status_t mock_motor_inject_stall(uint8_t channel, bool stall);
hal_status_t mock_motor_step_physics(float delta_time_sec);
void mock_motor_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_MOTOR_H */
