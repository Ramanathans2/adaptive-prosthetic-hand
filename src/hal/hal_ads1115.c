/**
 * @file hal_ads1115.c
 * @brief ADS1115 I2C ADC Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_ads1115.h"

static const hal_ads1115_interface_t *s_driver = NULL;
static bool s_initialized = false;

hal_status_t hal_ads1115_register_driver(const hal_ads1115_interface_t *driver) {
    if (!driver || !driver->init || !driver->read_channel_raw) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_ads1115_init(const ads1115_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (!config) return HAL_ERR_INVALID_ARG;
    hal_status_t res = s_driver->init(config);
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_ads1115_read_channel_raw(uint8_t channel, int16_t *out_raw) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= ADS1115_CHANNEL_COUNT || !out_raw) return HAL_ERR_INVALID_ARG;
    return s_driver->read_channel_raw(channel, out_raw);
}

hal_status_t hal_ads1115_read_channel_mv(uint8_t channel, float *out_mv) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (channel >= ADS1115_CHANNEL_COUNT || !out_mv) return HAL_ERR_INVALID_ARG;
    if (s_driver->read_channel_mv) {
        return s_driver->read_channel_mv(channel, out_mv);
    }
    int16_t raw = 0;
    hal_status_t res = s_driver->read_channel_raw(channel, &raw);
    if (res == HAL_OK) {
        /* Default nominal conversion for standard 2.048V range */
        *out_mv = (float)raw * (2048.0f / 32768.0f);
    }
    return res;
}

hal_status_t hal_ads1115_get_status(ads1115_status_t *out_status) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_status) return HAL_ERR_INVALID_ARG;
    if (s_driver->get_status) {
        return s_driver->get_status(out_status);
    }
    *out_status = ADS1115_STATUS_READY;
    return HAL_OK;
}

hal_status_t hal_ads1115_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
