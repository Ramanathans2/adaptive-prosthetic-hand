/**
 * @file    mock_motor.h
 * @module  Motor Control (MOD-07): desktop mock driver API (part of MOD-01)
 * @brief   Test-only controls for the simulated 5-channel motor driver.
 *
 *   mock_motor_get_interface()    driver vtable to pass to hal_motor_register_driver()
 *   mock_motor_get_channel_state  read what the "hardware" was told + synthetic speed/current
 *   mock_motor_inject_stall       force a stall (status STALL, 0 RPM, 950 mA synthetic)
 *   mock_motor_step_physics       integrate shaft position by dt seconds (kinematic only)
 *   mock_motor_reset              clear all channels (does not touch HAL init state)
 *
 * All speeds, currents and positions are SYNTHETIC; see src/mock/mock_motor.c.
 * Docs: modules/motor_control/README.md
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
