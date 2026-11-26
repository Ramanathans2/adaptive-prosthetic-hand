/**
 * @file mock_emg.c
 * @brief Desktop mock adapter implementation for EMG interface
 */

#include "mock/mock_emg.h"
#include <string.h>
#include <math.h>

static emg_config_t s_config;
static mock_emg_scenario_t s_scenario = MOCK_EMG_SCENARIO_RESTING;
static mock_emg_config_t s_custom_cfg;
static bool s_has_custom_cfg = false;
static uint32_t s_sample_index = 0;
static emg_mode_t s_mode = EMG_MODE_RAW_DIFFERENTIAL;
static bool s_has_injected_sample = false;
static emg_sample_t s_injected_sample;

static hal_status_t mock_emg_init_impl(const emg_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_config, config, sizeof(emg_config_t));
    s_mode = config->mode;
    s_sample_index = 0;
    return HAL_OK;
}

static hal_status_t mock_emg_read_sample_impl(emg_sample_t *out_sample) {
    if (!out_sample) return HAL_ERR_INVALID_ARG;

    if (s_has_injected_sample) {
        *out_sample = s_injected_sample;
        s_has_injected_sample = false;
        return HAL_OK;
    }

    out_sample->timestamp_us = (hal_timestamp_us_t)s_sample_index * 1000ULL;
    s_sample_index++;

    float v_mv = 1650.0f; /* Mid-rail baseline default */
    emg_status_t status = EMG_STATUS_OK;

    switch (s_scenario) {
        case MOCK_EMG_SCENARIO_RESTING:
            /* Small baseline noise: +/- 15 mV around midrail */
            v_mv += 15.0f * sinf(0.05f * (float)s_sample_index);
            status = EMG_STATUS_OK;
            break;

        case MOCK_EMG_SCENARIO_CONTRACTION:
            /* Strong muscle contraction: +/- 450 mV burst */
            v_mv += 450.0f * sinf(0.35f * (float)s_sample_index);
            status = EMG_STATUS_OK;
            break;

        case MOCK_EMG_SCENARIO_NOISE:
            /* 50 Hz powerline hum */
            v_mv += 800.0f * sinf(0.314f * (float)s_sample_index);
            status = EMG_STATUS_OK;
            break;

        case MOCK_EMG_SCENARIO_INTERRUPTED:
            /* Lead off: pulled to 0V ground */
            v_mv = 0.0f;
            status = EMG_STATUS_DISCONNECTED;
            break;

        case MOCK_EMG_SCENARIO_SATURATED:
            /* Rail saturation at 3300 mV */
            v_mv = 3300.0f;
            status = EMG_STATUS_NOISE_SATURATED;
            break;
    }

    if (s_has_custom_cfg) {
        v_mv = s_custom_cfg.baseline_offset_mv + 
               s_custom_cfg.amplitude_mv * sinf(0.01f * (float)s_custom_cfg.frequency_hz * (float)s_sample_index);
    }

    /* Convert to raw ADC counts */
    int32_t counts = (int32_t)((v_mv / 3300.0f) * 4095.0f);
    if (counts < 0) counts = 0;
    if (counts > 4095) counts = 4095;

    out_sample->voltage_mv = v_mv;
    out_sample->raw_counts = counts;
    out_sample->status = status;

    return HAL_OK;
}

static hal_status_t mock_emg_get_status_impl(emg_status_t *out_status) {
    if (!out_status) return HAL_ERR_INVALID_ARG;
    if (s_scenario == MOCK_EMG_SCENARIO_INTERRUPTED) {
        *out_status = EMG_STATUS_DISCONNECTED;
    } else if (s_scenario == MOCK_EMG_SCENARIO_SATURATED) {
        *out_status = EMG_STATUS_NOISE_SATURATED;
    } else {
        *out_status = EMG_STATUS_OK;
    }
    return HAL_OK;
}

static hal_status_t mock_emg_set_mode_impl(emg_mode_t mode) {
    s_mode = mode;
    return HAL_OK;
}

static hal_status_t mock_emg_deinit_impl(void) {
    s_sample_index = 0;
    return HAL_OK;
}

static const hal_emg_interface_t s_mock_emg_driver = {
    .init        = mock_emg_init_impl,
    .read_sample = mock_emg_read_sample_impl,
    .get_status  = mock_emg_get_status_impl,
    .set_mode    = mock_emg_set_mode_impl,
    .deinit      = mock_emg_deinit_impl
};

const hal_emg_interface_t* mock_emg_get_interface(void) {
    return &s_mock_emg_driver;
}

hal_status_t mock_emg_set_scenario(mock_emg_scenario_t scenario) {
    s_scenario = scenario;
    s_has_custom_cfg = false;
    return HAL_OK;
}

hal_status_t mock_emg_set_custom_config(const mock_emg_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_custom_cfg, config, sizeof(mock_emg_config_t));
    s_has_custom_cfg = true;
    return HAL_OK;
}

hal_status_t mock_emg_inject_sample(int32_t raw_counts, float voltage_mv, emg_status_t status) {
    s_injected_sample.raw_counts = raw_counts;
    s_injected_sample.voltage_mv = voltage_mv;
    s_injected_sample.status = status;
    s_injected_sample.timestamp_us = (hal_timestamp_us_t)s_sample_index * 1000ULL;
    s_has_injected_sample = true;
    return HAL_OK;
}

void mock_emg_reset(void) {
    s_scenario = MOCK_EMG_SCENARIO_RESTING;
    s_has_custom_cfg = false;
    s_has_injected_sample = false;
    s_sample_index = 0;
    s_mode = EMG_MODE_RAW_DIFFERENTIAL;
}
