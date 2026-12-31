/**
 * @file    hal_motor.h
 * @module  Motor Control (MOD-07): public HAL interface (part of MOD-01)
 * @brief   Hardware-independent API for 5 finger DC motors.
 *
 * Intended hardware: 3x L293D dual H-bridges driving 5x N20 geared motors;
 * the 6th H-bridge is unused and held disabled in hardware.
 * Channel map: 0 Thumb, 1 Index, 2 Middle, 3 Ring, 4 Pinky.
 *
 * The direction comments below give the intended L293D input levels
 * (xA = IN1, yA = IN2 of one H-bridge) while its enable pin carries the PWM.
 * They are a design intent, NOT a verified circuit. See
 * modules/motor_control/HARDWARE_CONNECTIONS.md.
 *
 * All functions return hal_status_t (HAL_OK = 0, negative = error).
 * Docs: modules/motor_control/README.md
 */

#ifndef HAL_MOTOR_H
#define HAL_MOTOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

#define HAL_MOTOR_CHANNEL_COUNT 5

/**
 * @brief Motor operating direction
 */
typedef enum {
    MOTOR_DIR_COAST   = 0, /**< High impedance / freewheeling */
    MOTOR_DIR_FORWARD = 1, /**< IN1=1, IN2=0 */
    MOTOR_DIR_REVERSE = 2, /**< IN1=0, IN2=1 */
    MOTOR_DIR_BRAKE   = 3  /**< IN1=1, IN2=1 (Active dynamic braking) */
} motor_direction_t;

/**
 * @brief Motor driver channel status
 */
typedef enum {
    MOTOR_STATUS_IDLE    = 0, /**< Motor stopped */
    MOTOR_STATUS_RUNNING = 1, /**< Motor active under commanded PWM */
    MOTOR_STATUS_STALL   = 2, /**< High current stall detected */
    MOTOR_STATUS_FAULT   = 3  /**< Driver fault or thermal shutdown */
} motor_status_t;

/**
 * @brief Configuration for a single motor channel
 */
typedef struct {
    uint32_t pwm_frequency_hz;    /**< PWM carrier frequency (e.g. 20000 Hz) */
    uint8_t pwm_resolution_bits;  /**< PWM duty resolution (e.g. 8 bits -> 0-255) */
    uint8_t max_duty_percent;     /**< Maximum allowed duty cycle (0-100%) */
} motor_channel_config_t;

/**
 * @brief Function pointer table defining Motor HAL interface
 */
typedef struct {
    hal_status_t (*init)(uint8_t channel, const motor_channel_config_t *config);
    hal_status_t (*set_direction)(uint8_t channel, motor_direction_t direction);
    hal_status_t (*set_pwm)(uint8_t channel, uint8_t duty_cycle);
    hal_status_t (*set_speed)(uint8_t channel, motor_direction_t direction, uint8_t duty_cycle);
    hal_status_t (*stop)(uint8_t channel, bool active_brake);
    hal_status_t (*stop_all)(bool active_brake);
    hal_status_t (*get_status)(uint8_t channel, motor_status_t *out_status);
    hal_status_t (*deinit)(uint8_t channel);
} hal_motor_interface_t;

/* Global driver management */
hal_status_t hal_motor_register_driver(const hal_motor_interface_t *driver);
hal_status_t hal_motor_init(uint8_t channel, const motor_channel_config_t *config);
hal_status_t hal_motor_set_direction(uint8_t channel, motor_direction_t direction);
hal_status_t hal_motor_set_pwm(uint8_t channel, uint8_t duty_cycle);
hal_status_t hal_motor_set_speed(uint8_t channel, motor_direction_t direction, uint8_t duty_cycle);
hal_status_t hal_motor_stop(uint8_t channel, bool active_brake);
hal_status_t hal_motor_stop_all(bool active_brake);
hal_status_t hal_motor_get_status(uint8_t channel, motor_status_t *out_status);
hal_status_t hal_motor_deinit(uint8_t channel);

#ifdef __cplusplus
}
#endif

#endif /* HAL_MOTOR_H */
