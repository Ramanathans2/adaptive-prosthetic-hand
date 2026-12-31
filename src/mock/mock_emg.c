/**
 * @file    mock_emg.c
 * @module  EMG (MOD-03): desktop mock driver (part of MOD-01)
 * @brief   Software stand-in for the NPG Lite EMG interface.
 *
 * Every value produced here is SYNTHETIC. The scenario waveforms are
 * deterministic sinusoids in an assumed amplified-ADC domain (1650 mV
 * mid-rail, 12-bit / 3300 mV quantisation). That conversion exists ONLY
 * inside this mock; it is NOT a verified model of the real EMG hardware
 * (EQ-2).
 *
 * Timing (Phase 1 maintenance fix, 2026-11-26): sample i carries
 *   timestamp_us = floor(i * 1 000 000 / sampling_rate_hz)   (integer, no drift,
 *   64-bit index, overflow-safe; rates 1 .. HAL_EMG_MAX_SAMPLING_RATE_HZ)
 * for generated AND injected samples. Every read advances the index by
 * one. mock_emg_skip_samples(n) advances it by n to simulate lost samples.
 * Previously the step was hard-coded to 1000 us and injected samples did
 * not advance the index.
 *
 * Docs: modules/emg_processing/README.md
 */

#include "mock/mock_emg.h"
#include <string.h>
#include <math.h>

static emg_config_t s_config;
static mock_emg_scenario_t s_scenario = MOCK_EMG_SCENARIO_RESTING;
static mock_emg_config_t s_custom_cfg;
static bool s_has_custom_cfg = false;
static uint64_t s_sample_index = 0; /* 64-bit (audit D-C): no wrap at 2^32 samples */
static emg_mode_t s_mode = EMG_MODE_RAW_DIFFERENTIAL;
static bool s_has_injected_sample = false;
static emg_sample_t s_injected_sample;

/* Timestamp of sample `index` = floor(index * 1e6 / rate), computed without
 * overflow (audit D-C): index = q*rate + r  =>  q*1e6 + floor(r*1e6/rate),
 * where r < rate <= 1e6 keeps r*1e6 < 1e12. Only q*1e6 can exceed 64 bits,
 * i.e. timestamps beyond ~5.8e5 years; they saturate at UINT64_MAX. */
static hal_timestamp_us_t mock_emg_timestamp(uint64_t index) {
    uint64_t rate = s_config.sampling_rate_hz;
    if (rate == 0) return 0; /* not initialised */
    uint64_t q = index / rate, r = index % rate;
    if (q > (UINT64_MAX - 1000000ULL) / 1000000ULL) return UINT64_MAX;
    return q * 1000000ULL + (r * 1000000ULL) / rate;
}

static hal_status_t mock_emg_init_impl(const emg_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    if (config->sampling_rate_hz == 0) return HAL_ERR_INVALID_ARG; /* would divide by zero */
    if (config->sampling_rate_hz > HAL_EMG_MAX_SAMPLING_RATE_HZ) return HAL_ERR_OUT_OF_RANGE; /* D-D */
    memcpy(&s_config, config, sizeof(emg_config_t));
    s_mode = config->mode;
    s_sample_index = 0;
    return HAL_OK;
}

static hal_status_t mock_emg_read_sample_impl(emg_sample_t *out_sample) {
    if (!out_sample) return HAL_ERR_INVALID_ARG;

    if (s_has_injected_sample) {
        *out_sample = s_injected_sample;
        out_sample->timestamp_us = mock_emg_timestamp(s_sample_index);
        s_sample_index++;
        s_has_injected_sample = false;
        return HAL_OK;
    }

    out_sample->timestamp_us = mock_emg_timestamp(s_sample_index);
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
    s_injected_sample.timestamp_us = 0; /* assigned when the sample is read */
    s_has_injected_sample = true;
    return HAL_OK;
}

hal_status_t mock_emg_skip_samples(uint32_t count) {
    s_sample_index += count;
    return HAL_OK;
}

void mock_emg_reset(void) {
    s_scenario = MOCK_EMG_SCENARIO_RESTING;
    s_has_custom_cfg = false;
    s_has_injected_sample = false;
    s_sample_index = 0;
    s_mode = EMG_MODE_RAW_DIFFERENTIAL;
}
