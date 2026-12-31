/**
 * @file hal_emg.c
 * @brief EMG Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_emg.h"

static const hal_emg_interface_t *s_driver = NULL;
static bool s_initialized = false;

hal_status_t hal_emg_register_driver(const hal_emg_interface_t *driver) {
    if (!driver || !driver->read_sample || !driver->init) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_emg_init(const emg_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (!config) return HAL_ERR_INVALID_ARG;
    /* Shared software limit (microsecond timestamps), enforced before any
     * driver sees the configuration. Added 2026-11-26 (review of D-D);
     * the signature is unchanged. */
    if (config->sampling_rate_hz > HAL_EMG_MAX_SAMPLING_RATE_HZ) return HAL_ERR_OUT_OF_RANGE;
    hal_status_t res = s_driver->init(config);
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_emg_read_sample(emg_sample_t *out_sample) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_sample) return HAL_ERR_INVALID_ARG;
    return s_driver->read_sample(out_sample);
}

hal_status_t hal_emg_get_status(emg_status_t *out_status) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_status) return HAL_ERR_INVALID_ARG;
    if (s_driver->get_status) {
        return s_driver->get_status(out_status);
    }
    *out_status = EMG_STATUS_OK;
    return HAL_OK;
}

hal_status_t hal_emg_set_mode(emg_mode_t mode) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->set_mode) {
        return s_driver->set_mode(mode);
    }
    return HAL_ERR_NOT_SUPPORTED;
}

hal_status_t hal_emg_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
