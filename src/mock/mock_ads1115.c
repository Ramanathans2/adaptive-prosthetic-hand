/**
 * @file mock_ads1115.c
 * @brief Desktop mock adapter implementation for ADS1115 4-Channel I2C ADC
 */

#include "mock/mock_ads1115.h"
#include <string.h>

static int16_t s_channel_raw[ADS1115_CHANNEL_COUNT] = {0, 0, 0, 0};
static float s_channel_mv[ADS1115_CHANNEL_COUNT] = {0.0f, 0.0f, 0.0f, 0.0f};
static ads1115_status_t s_status = ADS1115_STATUS_READY;
static bool s_simulate_nack = false;
static ads1115_config_t s_config;
static bool s_configured = false;

/* Full scale of the configured range; 2.048 V before init. */
static float full_scale_mv(void) {
    static const float MV[] = { 6144.0f, 4096.0f, 2048.0f, 1024.0f, 512.0f, 256.0f };
    return s_configured && (unsigned)s_config.gain < 6u ? MV[s_config.gain] : 2048.0f;
}

static hal_status_t mock_ads1115_init_impl(const ads1115_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_config, config, sizeof(ads1115_config_t));
    s_configured = true;
    s_status = ADS1115_STATUS_READY;
    return HAL_OK;
}

static hal_status_t mock_ads1115_read_channel_raw_impl(uint8_t channel, int16_t *out_raw) {
    if (channel >= ADS1115_CHANNEL_COUNT || !out_raw) return HAL_ERR_INVALID_ARG;
    if (s_simulate_nack) return HAL_ERR_IO;
    if (s_status == ADS1115_STATUS_BUSY) return HAL_ERR_BUSY;
    if (s_status == ADS1115_STATUS_ERROR) return HAL_ERR_IO;

    *out_raw = s_channel_raw[channel];
    return HAL_OK;
}

static hal_status_t mock_ads1115_read_channel_mv_impl(uint8_t channel, float *out_mv) {
    if (channel >= ADS1115_CHANNEL_COUNT || !out_mv) return HAL_ERR_INVALID_ARG;
    if (s_simulate_nack) return HAL_ERR_IO;
    if (s_status == ADS1115_STATUS_BUSY) return HAL_ERR_BUSY;
    if (s_status == ADS1115_STATUS_ERROR) return HAL_ERR_IO;

    *out_mv = s_channel_mv[channel];
    return HAL_OK;
}

static hal_status_t mock_ads1115_get_status_impl(ads1115_status_t *out_status) {
    if (!out_status) return HAL_ERR_INVALID_ARG;
    if (s_simulate_nack) {
        *out_status = ADS1115_STATUS_ERROR;
    } else {
        *out_status = s_status;
    }
    return HAL_OK;
}

static hal_status_t mock_ads1115_deinit_impl(void) {
    return HAL_OK;
}

static const hal_ads1115_interface_t s_mock_ads1115_driver = {
    .init             = mock_ads1115_init_impl,
    .read_channel_raw = mock_ads1115_read_channel_raw_impl,
    .read_channel_mv  = mock_ads1115_read_channel_mv_impl,
    .get_status       = mock_ads1115_get_status_impl,
    .deinit           = mock_ads1115_deinit_impl
};

const hal_ads1115_interface_t* mock_ads1115_get_interface(void) {
    return &s_mock_ads1115_driver;
}

hal_status_t mock_ads1115_set_channel_mv(uint8_t channel, float millivolts) {
    if (channel >= ADS1115_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    float full = full_scale_mv();
    if (millivolts > full) millivolts = full;   /* the real chip clips too */
    if (millivolts < -full) millivolts = -full;
    s_channel_mv[channel] = millivolts;
    s_channel_raw[channel] = (int16_t)((millivolts / full) * 32767.0f);
    return HAL_OK;
}

hal_status_t mock_ads1115_set_channel_raw(uint8_t channel, int16_t raw_counts) {
    if (channel >= ADS1115_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    s_channel_raw[channel] = raw_counts;
    s_channel_mv[channel] = ((float)raw_counts / 32767.0f) * full_scale_mv();
    return HAL_OK;
}

hal_status_t mock_ads1115_set_status(ads1115_status_t status) {
    s_status = status;
    return HAL_OK;
}

hal_status_t mock_ads1115_simulate_i2c_nack(bool enable) {
    s_simulate_nack = enable;
    return HAL_OK;
}

void mock_ads1115_reset(void) {
    for (int i = 0; i < ADS1115_CHANNEL_COUNT; i++) {
        s_channel_raw[i] = 0;
        s_channel_mv[i] = 0.0f;
    }
    s_status = ADS1115_STATUS_READY;
    s_simulate_nack = false;
}
