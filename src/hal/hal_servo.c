/**
 * @file hal_servo.c
 * @brief Auxiliary Servo Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_servo.h"
#include <math.h>

static const hal_servo_interface_t *s_driver = NULL;
static bool s_initialized = false;
static float s_min_limit = 0.0f;
static float s_max_limit = 180.0f;
static uint16_t s_min_pulse = 0;
static uint16_t s_max_pulse = 0;

hal_status_t hal_servo_register_driver(const hal_servo_interface_t *driver) {
    if (!driver || !driver->init || !driver->set_angle || !driver->get_angle) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_servo_init(const servo_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (!config) return HAL_ERR_INVALID_ARG;
    /* NaN/Inf limits would make every range comparison meaningless. */
    if (!isfinite(config->min_angle_deg) || !isfinite(config->max_angle_deg)) return HAL_ERR_INVALID_ARG;
    if (config->min_angle_deg >= config->max_angle_deg) return HAL_ERR_INVALID_ARG;
    if (config->min_pulse_us >= config->max_pulse_us) return HAL_ERR_INVALID_ARG;
    s_min_limit = config->min_angle_deg;
    s_max_limit = config->max_angle_deg;
    s_min_pulse = config->min_pulse_us;
    s_max_pulse = config->max_pulse_us;
    hal_status_t res = s_driver->init(config);
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_servo_set_angle(float angle_deg) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (isnan(angle_deg) || angle_deg < s_min_limit || angle_deg > s_max_limit) {
        return HAL_ERR_OUT_OF_RANGE;
    }
    return s_driver->set_angle(angle_deg);
}

hal_status_t hal_servo_get_angle(float *out_angle_deg) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_angle_deg) return HAL_ERR_INVALID_ARG;
    return s_driver->get_angle(out_angle_deg);
}

hal_status_t hal_servo_set_pulse_us(uint16_t pulse_us) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    /* Raw pulses must not bypass the configured pulse envelope. */
    if (pulse_us < s_min_pulse || pulse_us > s_max_pulse) return HAL_ERR_OUT_OF_RANGE;
    if (s_driver->set_pulse_us) {
        return s_driver->set_pulse_us(pulse_us);
    }
    return HAL_ERR_NOT_SUPPORTED;
}

hal_status_t hal_servo_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
