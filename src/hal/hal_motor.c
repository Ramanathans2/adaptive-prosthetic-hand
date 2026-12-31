/**
 * @file    hal_motor.c
 * @module  Motor Control (MOD-07): HAL dispatcher (part of MOD-01)
 * @brief   Validates every motor command, then forwards it to the registered driver.
 *
 * Responsibilities:
 *   - Hold the one registered driver (mock on PC; real ESP32-C6 adapter: NOT YET WRITTEN).
 *   - Track which of the 5 channels are initialised.
 *   - Reject, before any hardware is touched:
 *       bad channel (>= 5) / NULL pointer / unknown direction -> HAL_ERR_INVALID_ARG
 *       duty above the channel's max_duty_percent ceiling     -> HAL_ERR_OUT_OF_RANGE
 *       no driver / channel not initialised                   -> HAL_ERR_NOT_INITIALIZED
 *   - Provide fallbacks (set_speed, stop, stop_all, get_status) when a driver
 *     omits optional functions.
 *
 * Duty ceiling: max_raw = floor((2^bits - 1) * max_duty_percent / 100)
 *               e.g. 8-bit, 95 % -> 242 counts.
 * Hardware assumptions: 5 channels on 3x L293D (6th bridge unused). Pins come
 *   from examples/main_controller/hardware_config.h; all are TODO (EQ-1, EQ-4).
 * Usage: register_driver -> init(ch) for ch 0..4 -> set_speed / set_direction /
 *        set_pwm / stop / stop_all / get_status -> deinit(ch).
 * Docs:  modules/motor_control/README.md
 */

#include "hal/hal_motor.h"

static const hal_motor_interface_t *s_driver = NULL;
static bool s_initialized_channels[HAL_MOTOR_CHANNEL_COUNT] = {false};
/* Highest duty count permitted per channel, derived from max_duty_percent. */
static uint8_t s_max_duty_raw[HAL_MOTOR_CHANNEL_COUNT] = {0};

static bool hal_motor_direction_valid(motor_direction_t d) {
    return d == MOTOR_DIR_COAST || d == MOTOR_DIR_FORWARD ||
           d == MOTOR_DIR_REVERSE || d == MOTOR_DIR_BRAKE;
}

hal_status_t hal_motor_register_driver(const hal_motor_interface_t *driver) {
    if (!driver || !driver->init || !driver->set_direction || !driver->set_pwm) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_motor_init(uint8_t channel, const motor_channel_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT || !config) return HAL_ERR_INVALID_ARG;
    /* duty_cycle is uint8_t, so resolutions above 8 bits are not expressible. */
    if (config->pwm_resolution_bits == 0 || config->pwm_resolution_bits > 8 ||
        config->max_duty_percent > 100 || config->pwm_frequency_hz == 0) {
        return HAL_ERR_INVALID_ARG;
    }
    hal_status_t res = s_driver->init(channel, config);
    if (res == HAL_OK) {
        uint32_t full_scale = (1u << config->pwm_resolution_bits) - 1u;
        s_max_duty_raw[channel] = (uint8_t)((full_scale * config->max_duty_percent) / 100u);
        s_initialized_channels[channel] = true;
    }
    return res;
}

hal_status_t hal_motor_set_direction(uint8_t channel, motor_direction_t direction) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (!hal_motor_direction_valid(direction)) return HAL_ERR_INVALID_ARG;
    return s_driver->set_direction(channel, direction);
}

hal_status_t hal_motor_set_pwm(uint8_t channel, uint8_t duty_cycle) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (duty_cycle > s_max_duty_raw[channel]) return HAL_ERR_OUT_OF_RANGE;
    return s_driver->set_pwm(channel, duty_cycle);
}

hal_status_t hal_motor_set_speed(uint8_t channel, motor_direction_t direction, uint8_t duty_cycle) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (!hal_motor_direction_valid(direction)) return HAL_ERR_INVALID_ARG;
    if (duty_cycle > s_max_duty_raw[channel]) return HAL_ERR_OUT_OF_RANGE;
    if (s_driver->set_speed) {
        return s_driver->set_speed(channel, direction, duty_cycle);
    }
    hal_status_t res = s_driver->set_direction(channel, direction);
    if (res != HAL_OK) return res;
    return s_driver->set_pwm(channel, duty_cycle);
}

hal_status_t hal_motor_stop(uint8_t channel, bool active_brake) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->stop) {
        return s_driver->stop(channel, active_brake);
    }
    motor_direction_t dir = active_brake ? MOTOR_DIR_BRAKE : MOTOR_DIR_COAST;
    hal_status_t res = s_driver->set_direction(channel, dir);
    s_driver->set_pwm(channel, 0);
    return res;
}

hal_status_t hal_motor_stop_all(bool active_brake) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->stop_all) {
        return s_driver->stop_all(active_brake);
    }
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        if (s_initialized_channels[ch]) {
            hal_motor_stop(ch, active_brake);
        }
    }
    return HAL_OK;
}

hal_status_t hal_motor_get_status(uint8_t channel, motor_status_t *out_status) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT || !out_status) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->get_status) {
        return s_driver->get_status(channel, out_status);
    }
    *out_status = MOTOR_STATUS_IDLE;
    return HAL_OK;
}

hal_status_t hal_motor_deinit(uint8_t channel) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit(channel);
    }
    s_initialized_channels[channel] = false;
    return res;
}
