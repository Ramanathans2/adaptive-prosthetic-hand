/**
 * @file mock_adc_direct.c
 * @brief Desktop mock adapter implementation for Direct On-Chip ADC (5th FSR)
 */

#include "mock/mock_adc_direct.h"
#include <string.h>

static uint16_t s_raw_counts = 0;
static float s_voltage_mv = 0.0f;
static bool s_disconnected = false;
static adc_direct_config_t s_config;

static hal_status_t mock_adc_direct_init_impl(const adc_direct_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_config, config, sizeof(adc_direct_config_t));
    s_disconnected = false;
    return HAL_OK;
}

static hal_status_t mock_adc_direct_read_raw_impl(uint16_t *out_raw) {
    if (!out_raw) return HAL_ERR_INVALID_ARG;
    if (s_disconnected) {
        *out_raw = 0;
        return HAL_OK;
    }
    *out_raw = s_raw_counts;
    return HAL_OK;
}

static hal_status_t mock_adc_direct_read_voltage_mv_impl(float *out_mv) {
    if (!out_mv) return HAL_ERR_INVALID_ARG;
    if (s_disconnected) {
        *out_mv = 0.0f;
        return HAL_OK;
    }
    *out_mv = s_voltage_mv;
    return HAL_OK;
}

static hal_status_t mock_adc_direct_deinit_impl(void) {
    return HAL_OK;
}

static const hal_adc_direct_interface_t s_mock_adc_direct_driver = {
    .init            = mock_adc_direct_init_impl,
    .read_raw        = mock_adc_direct_read_raw_impl,
    .read_voltage_mv = mock_adc_direct_read_voltage_mv_impl,
    .deinit          = mock_adc_direct_deinit_impl
};

const hal_adc_direct_interface_t* mock_adc_direct_get_interface(void) {
    return &s_mock_adc_direct_driver;
}

hal_status_t mock_adc_direct_set_raw(uint16_t raw_counts) {
    if (raw_counts > 4095) raw_counts = 4095;
    s_raw_counts = raw_counts;
    s_voltage_mv = ((float)raw_counts / 4095.0f) * 3300.0f;
    return HAL_OK;
}

hal_status_t mock_adc_direct_set_voltage_mv(float millivolts) {
    if (millivolts < 0.0f) millivolts = 0.0f;
    if (millivolts > 3300.0f) millivolts = 3300.0f;
    s_voltage_mv = millivolts;
    s_raw_counts = (uint16_t)((millivolts / 3300.0f) * 4095.0f);
    return HAL_OK;
}

hal_status_t mock_adc_direct_simulate_disconnect(bool disconnected) {
    s_disconnected = disconnected;
    return HAL_OK;
}

void mock_adc_direct_reset(void) {
    s_raw_counts = 0;
    s_voltage_mv = 0.0f;
    s_disconnected = false;
}
