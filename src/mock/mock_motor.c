/**
 * @file mock_motor.c
 * @brief Desktop mock adapter implementation for 5-channel motor control
 */

#include "mock/mock_motor.h"
#include <string.h>

static mock_motor_channel_state_t s_channels[HAL_MOTOR_CHANNEL_COUNT];
static motor_channel_config_t s_configs[HAL_MOTOR_CHANNEL_COUNT];

static hal_status_t mock_motor_init_impl(uint8_t channel, const motor_channel_config_t *config) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT || !config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_configs[channel], config, sizeof(motor_channel_config_t));
    s_channels[channel].direction = MOTOR_DIR_COAST;
    s_channels[channel].duty_cycle = 0;
    s_channels[channel].status = MOTOR_STATUS_IDLE;
    s_channels[channel].virtual_speed_rpm = 0.0f;
    s_channels[channel].virtual_position_degrees = 0.0f;
    s_channels[channel].current_draw_ma = 0.0f;
    s_channels[channel].stall_injected = false;
    return HAL_OK;
}

static hal_status_t mock_motor_set_direction_impl(uint8_t channel, motor_direction_t direction) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_channels[channel].direction = direction;
    if (direction == MOTOR_DIR_COAST || direction == MOTOR_DIR_BRAKE) {
        s_channels[channel].status = MOTOR_STATUS_IDLE;
        s_channels[channel].virtual_speed_rpm = 0.0f;
        s_channels[channel].current_draw_ma = 0.0f;
    } else {
        if (s_channels[channel].duty_cycle > 0) {
            s_channels[channel].status = s_channels[channel].stall_injected ? MOTOR_STATUS_STALL : MOTOR_STATUS_RUNNING;
        }
    }
    return HAL_OK;
}

static hal_status_t mock_motor_set_pwm_impl(uint8_t channel, uint8_t duty_cycle) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_channels[channel].duty_cycle = duty_cycle;
    if (duty_cycle == 0) {
        s_channels[channel].status = MOTOR_STATUS_IDLE;
        s_channels[channel].virtual_speed_rpm = 0.0f;
        s_channels[channel].current_draw_ma = 0.0f;
    } else if (s_channels[channel].direction == MOTOR_DIR_FORWARD || s_channels[channel].direction == MOTOR_DIR_REVERSE) {
        s_channels[channel].status = s_channels[channel].stall_injected ? MOTOR_STATUS_STALL : MOTOR_STATUS_RUNNING;
        float base_rpm = ((float)duty_cycle / 255.0f) * 120.0f; /* 120 RPM nominal at full speed */
        s_channels[channel].virtual_speed_rpm = (s_channels[channel].direction == MOTOR_DIR_FORWARD) ? base_rpm : -base_rpm;
        s_channels[channel].current_draw_ma = s_channels[channel].stall_injected ? 950.0f : (30.0f + 0.5f * (float)duty_cycle);
    }
    return HAL_OK;
}

static hal_status_t mock_motor_set_speed_impl(uint8_t channel, motor_direction_t direction, uint8_t duty_cycle) {
    hal_status_t res = mock_motor_set_direction_impl(channel, direction);
    if (res != HAL_OK) return res;
    return mock_motor_set_pwm_impl(channel, duty_cycle);
}

static hal_status_t mock_motor_stop_impl(uint8_t channel, bool active_brake) {
    motor_direction_t dir = active_brake ? MOTOR_DIR_BRAKE : MOTOR_DIR_COAST;
    mock_motor_set_direction_impl(channel, dir);
    return mock_motor_set_pwm_impl(channel, 0);
}

static hal_status_t mock_motor_stop_all_impl(bool active_brake) {
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        mock_motor_stop_impl(ch, active_brake);
    }
    return HAL_OK;
}

static hal_status_t mock_motor_get_status_impl(uint8_t channel, motor_status_t *out_status) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT || !out_status) return HAL_ERR_INVALID_ARG;
    *out_status = s_channels[channel].status;
    return HAL_OK;
}

static hal_status_t mock_motor_deinit_impl(uint8_t channel) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    mock_motor_stop_impl(channel, false);
    return HAL_OK;
}

static const hal_motor_interface_t s_mock_motor_driver = {
    .init          = mock_motor_init_impl,
    .set_direction = mock_motor_set_direction_impl,
    .set_pwm       = mock_motor_set_pwm_impl,
    .set_speed     = mock_motor_set_speed_impl,
    .stop          = mock_motor_stop_impl,
    .stop_all      = mock_motor_stop_all_impl,
    .get_status    = mock_motor_get_status_impl,
    .deinit        = mock_motor_deinit_impl
};

const hal_motor_interface_t* mock_motor_get_interface(void) {
    return &s_mock_motor_driver;
}

hal_status_t mock_motor_get_channel_state(uint8_t channel, mock_motor_channel_state_t *out_state) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT || !out_state) return HAL_ERR_INVALID_ARG;
    memcpy(out_state, &s_channels[channel], sizeof(mock_motor_channel_state_t));
    return HAL_OK;
}

hal_status_t mock_motor_inject_stall(uint8_t channel, bool stall) {
    if (channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_channels[channel].stall_injected = stall;
    if (stall && s_channels[channel].duty_cycle > 0) {
        s_channels[channel].status = MOTOR_STATUS_STALL;
        s_channels[channel].virtual_speed_rpm = 0.0f;
        s_channels[channel].current_draw_ma = 950.0f;
    } else if (!stall && s_channels[channel].duty_cycle > 0) {
        s_channels[channel].status = MOTOR_STATUS_RUNNING;
    }
    return HAL_OK;
}

hal_status_t mock_motor_step_physics(float delta_time_sec) {
    for (int ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        if (!s_channels[ch].stall_injected && s_channels[ch].duty_cycle > 0) {
            float deg_per_sec = (s_channels[ch].virtual_speed_rpm / 60.0f) * 360.0f;
            s_channels[ch].virtual_position_degrees += deg_per_sec * delta_time_sec;
        }
    }
    return HAL_OK;
}

void mock_motor_reset(void) {
    for (int ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        s_channels[ch].direction = MOTOR_DIR_COAST;
        s_channels[ch].duty_cycle = 0;
        s_channels[ch].status = MOTOR_STATUS_IDLE;
        s_channels[ch].virtual_speed_rpm = 0.0f;
        s_channels[ch].virtual_position_degrees = 0.0f;
        s_channels[ch].current_draw_ma = 0.0f;
        s_channels[ch].stall_injected = false;
    }
}
