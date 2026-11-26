/**
 * @file mock_servo.c
 * @brief Desktop mock adapter implementation for MG90S auxiliary servo
 */

#include "mock/mock_servo.h"
#include <string.h>

static servo_config_t s_config;
static float s_commanded_angle = 90.0f;
static float s_simulated_angle = 90.0f;
static uint16_t s_commanded_pulse_us = 1500;

static hal_status_t mock_servo_init_impl(const servo_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_config, config, sizeof(servo_config_t));
    s_commanded_angle = (config->min_angle_deg + config->max_angle_deg) / 2.0f;
    s_simulated_angle = s_commanded_angle;
    s_commanded_pulse_us = 1500;
    return HAL_OK;
}

static hal_status_t mock_servo_set_angle_impl(float angle_deg) {
    s_commanded_angle = angle_deg;
    s_simulated_angle = angle_deg;
    /* Map angle to pulse: 0-180 -> min_pulse to max_pulse */
    float span_pulse = (float)(s_config.max_pulse_us - s_config.min_pulse_us);
    s_commanded_pulse_us = (uint16_t)(s_config.min_pulse_us + (angle_deg / 180.0f) * span_pulse);
    return HAL_OK;
}

static hal_status_t mock_servo_get_angle_impl(float *out_angle_deg) {
    if (!out_angle_deg) return HAL_ERR_INVALID_ARG;
    *out_angle_deg = s_simulated_angle;
    return HAL_OK;
}

static hal_status_t mock_servo_set_pulse_us_impl(uint16_t pulse_us) {
    s_commanded_pulse_us = pulse_us;
    float span = (float)(s_config.max_pulse_us - s_config.min_pulse_us);
    if (span > 0.0f) {
        float frac = (float)(pulse_us - s_config.min_pulse_us) / span;
        s_simulated_angle = frac * 180.0f;
        s_commanded_angle = s_simulated_angle;
    }
    return HAL_OK;
}

static hal_status_t mock_servo_deinit_impl(void) {
    return HAL_OK;
}

static const hal_servo_interface_t s_mock_servo_driver = {
    .init         = mock_servo_init_impl,
    .set_angle    = mock_servo_set_angle_impl,
    .get_angle    = mock_servo_get_angle_impl,
    .set_pulse_us = mock_servo_set_pulse_us_impl,
    .deinit       = mock_servo_deinit_impl
};

const hal_servo_interface_t* mock_servo_get_interface(void) {
    return &s_mock_servo_driver;
}

hal_status_t mock_servo_get_commanded_angle(float *out_angle_deg) {
    if (!out_angle_deg) return HAL_ERR_INVALID_ARG;
    *out_angle_deg = s_commanded_angle;
    return HAL_OK;
}

hal_status_t mock_servo_get_commanded_pulse_us(uint16_t *out_pulse_us) {
    if (!out_pulse_us) return HAL_ERR_INVALID_ARG;
    *out_pulse_us = s_commanded_pulse_us;
    return HAL_OK;
}

hal_status_t mock_servo_set_simulated_angle(float angle_deg) {
    s_simulated_angle = angle_deg;
    return HAL_OK;
}

void mock_servo_reset(void) {
    s_commanded_angle = 90.0f;
    s_simulated_angle = 90.0f;
    s_commanded_pulse_us = 1500;
}
