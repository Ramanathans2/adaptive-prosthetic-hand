/**
 * @file mock_encoder.c
 * @brief Desktop mock adapter implementation for 5-channel quadrature encoders
 */

#include "mock/mock_encoder.h"
#include "mock/mock_motor.h"
#include <string.h>

static int32_t s_ticks[HAL_ENCODER_CHANNEL_COUNT] = {0};
static float s_velocity[HAL_ENCODER_CHANNEL_COUNT] = {0.0f};
static encoder_config_t s_configs[HAL_ENCODER_CHANNEL_COUNT];
static bool s_linked_to_motor = false;

static hal_status_t mock_encoder_init_impl(uint8_t channel, const encoder_config_t *config) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_configs[channel], config, sizeof(encoder_config_t));
    s_ticks[channel] = 0;
    s_velocity[channel] = 0.0f;
    return HAL_OK;
}

static hal_status_t mock_encoder_get_state_impl(uint8_t channel, encoder_state_t *out_state) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !out_state) return HAL_ERR_INVALID_ARG;

    if (s_linked_to_motor) {
        mock_motor_channel_state_t mstate;
        mock_motor_get_channel_state(channel, &mstate);
        s_velocity[channel] = mstate.virtual_speed_rpm * (float)s_configs[channel].counts_per_revolution / 60.0f;
    }

    out_state->total_ticks = s_ticks[channel];
    out_state->velocity_ticks_per_sec = s_velocity[channel];
    out_state->direction = (s_velocity[channel] > 0.01f) ? ENCODER_DIR_FORWARD : 
                           (s_velocity[channel] < -0.01f) ? ENCODER_DIR_REVERSE : ENCODER_DIR_STOPPED;
    out_state->channel_a_state = (s_ticks[channel] & 1) != 0;
    out_state->channel_b_state = (s_ticks[channel] & 2) != 0;
    out_state->timestamp_us = 0;
    return HAL_OK;
}

static hal_status_t mock_encoder_get_ticks_impl(uint8_t channel, int32_t *out_ticks) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !out_ticks) return HAL_ERR_INVALID_ARG;
    *out_ticks = s_ticks[channel];
    return HAL_OK;
}

static hal_status_t mock_encoder_get_velocity_impl(uint8_t channel, float *out_velocity) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT || !out_velocity) return HAL_ERR_INVALID_ARG;
    *out_velocity = s_velocity[channel];
    return HAL_OK;
}

static hal_status_t mock_encoder_reset_count_impl(uint8_t channel) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_ticks[channel] = 0;
    s_velocity[channel] = 0.0f;
    return HAL_OK;
}

static hal_status_t mock_encoder_reset_all_impl(void) {
    for (uint8_t ch = 0; ch < HAL_ENCODER_CHANNEL_COUNT; ch++) {
        mock_encoder_reset_count_impl(ch);
    }
    return HAL_OK;
}

static hal_status_t mock_encoder_deinit_impl(uint8_t channel) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_ticks[channel] = 0;
    s_velocity[channel] = 0.0f;
    return HAL_OK;
}

static const hal_encoder_interface_t s_mock_encoder_driver = {
    .init         = mock_encoder_init_impl,
    .get_state    = mock_encoder_get_state_impl,
    .get_ticks    = mock_encoder_get_ticks_impl,
    .get_velocity = mock_encoder_get_velocity_impl,
    .reset_count  = mock_encoder_reset_count_impl,
    .reset_all    = mock_encoder_reset_all_impl,
    .deinit       = mock_encoder_deinit_impl
};

const hal_encoder_interface_t* mock_encoder_get_interface(void) {
    return &s_mock_encoder_driver;
}

hal_status_t mock_encoder_set_ticks(uint8_t channel, int32_t ticks) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_ticks[channel] = ticks;
    return HAL_OK;
}

hal_status_t mock_encoder_add_ticks(uint8_t channel, int32_t delta_ticks) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_ticks[channel] += delta_ticks;
    return HAL_OK;
}

hal_status_t mock_encoder_set_velocity(uint8_t channel, float velocity_ticks_per_sec) {
    if (channel >= HAL_ENCODER_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_velocity[channel] = velocity_ticks_per_sec;
    return HAL_OK;
}

hal_status_t mock_encoder_link_to_mock_motor(bool link) {
    s_linked_to_motor = link;
    return HAL_OK;
}

void mock_encoder_reset(void) {
    for (int ch = 0; ch < HAL_ENCODER_CHANNEL_COUNT; ch++) {
        s_ticks[ch] = 0;
        s_velocity[ch] = 0.0f;
    }
    s_linked_to_motor = false;
}
