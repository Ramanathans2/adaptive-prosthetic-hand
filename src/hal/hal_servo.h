/**
 * @file hal_servo.h
 * @brief Hardware Abstraction Layer interface for MG90S auxiliary servo
 * 
 * Provides an integration interface wrapping completed servo angle functionality
 * with configurable travel limits and position validation.
 */

#ifndef HAL_SERVO_H
#define HAL_SERVO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

/**
 * @brief Configuration for MG90S auxiliary servo
 */
typedef struct {
    float min_angle_deg;          /**< Safe lower mechanical travel limit (e.g. 15.0 deg) */
    float max_angle_deg;          /**< Safe upper mechanical travel limit (e.g. 165.0 deg) */
    uint16_t min_pulse_us;        /**< Minimum pulse width in microseconds (e.g. 500 us) */
    uint16_t max_pulse_us;        /**< Maximum pulse width in microseconds (e.g. 2500 us) */
    uint32_t pwm_frequency_hz;    /**< PWM carrier frequency (50 Hz standard) */
} servo_config_t;

/**
 * @brief Function pointer table defining Servo HAL interface
 */
typedef struct {
    hal_status_t (*init)(const servo_config_t *config);
    hal_status_t (*set_angle)(float angle_deg);
    hal_status_t (*get_angle)(float *out_angle_deg);
    hal_status_t (*set_pulse_us)(uint16_t pulse_us);
    hal_status_t (*deinit)(void);
} hal_servo_interface_t;

/* Global driver management */
hal_status_t hal_servo_register_driver(const hal_servo_interface_t *driver);
hal_status_t hal_servo_init(const servo_config_t *config);
hal_status_t hal_servo_set_angle(float angle_deg);
hal_status_t hal_servo_get_angle(float *out_angle_deg);
hal_status_t hal_servo_set_pulse_us(uint16_t pulse_us);
hal_status_t hal_servo_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_SERVO_H */
