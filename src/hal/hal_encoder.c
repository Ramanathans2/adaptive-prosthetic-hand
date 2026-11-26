/**
 * @file hal_encoder.c
 * @brief 5-Channel Quadrature Encoder Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_encoder.h"

static const hal_encoder_interface_t *s_driver = NULL;
static bool s_initialized_channels[HAL_ENCODER_CHANNEL_COUNT] = {false};

hal_status_t hal_encoder_register_driver(const hal_encoder_interface_t *driver) {
    if (!driver || !driver->init || !driver->get_ticks || !driver->reset_count) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_encoder_init(uint8_t channel, const encoder_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !config) return HAL_ERR_INVALID_ARG;
    hal_status_t res = s_driver->init(channel, config);
    if (res == HAL_OK) s_initialized_channels[channel] = true;
    return res;
}

hal_status_t hal_encoder_get_state(uint8_t channel, encoder_state_t *out_state) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !out_state) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->get_state) {
        return s_driver->get_state(channel, out_state);
    }
    int32_t ticks = 0;
    hal_status_t res = s_driver->get_ticks(channel, &ticks);
    if (res == HAL_OK) {
        out_state->total_ticks = ticks;
        out_state->direction = (ticks >= 0) ? ENCODER_DIR_FORWARD : ENCODER_DIR_REVERSE;
        out_state->velocity_ticks_per_sec = 0.0f;
        out_state->channel_a_state = false;
        out_state->channel_b_state = false;
        out_state->timestamp_us = 0;
    }
    return res;
}

hal_status_t hal_encoder_get_ticks(uint8_t channel, int32_t *out_ticks) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !out_ticks) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    return s_driver->get_ticks(channel, out_ticks);
}

hal_status_t hal_encoder_get_velocity(uint8_t channel, float *out_velocity) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !out_velocity) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->get_velocity) {
        return s_driver->get_velocity(channel, out_velocity);
    }
    *out_velocity = 0.0f;
    return HAL_OK;
}

hal_status_t hal_encoder_reset_count(uint8_t channel) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    return s_driver->reset_count(channel);
}

hal_status_t hal_encoder_reset_all(void) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->reset_all) {
        return s_driver->reset_all();
    }
    for (uint8_t ch = 0; ch < HAL_ENCODER_CHANNEL_COUNT; ch++) {
        if (s_initialized_channels[ch]) {
            hal_encoder_reset_count(ch);
        }
    }
    return HAL_OK;
}

hal_status_t hal_encoder_deinit(uint8_t channel) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (!s_initialized_channels[channel]) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit(channel);
    }
    s_initialized_channels[channel] = false;
    return res;
}
