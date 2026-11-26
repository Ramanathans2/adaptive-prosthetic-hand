/**
 * @file hal_adc_direct.c
 * @brief Direct On-Chip ADC Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_adc_direct.h"

static const hal_adc_direct_interface_t *s_driver = NULL;
static bool s_initialized = false;

hal_status_t hal_adc_direct_register_driver(const hal_adc_direct_interface_t *driver) {
    if (!driver || !driver->init || !driver->read_raw) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_adc_direct_init(const adc_direct_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (!config) return HAL_ERR_INVALID_ARG;
    hal_status_t res = s_driver->init(config);
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_adc_direct_read_raw(uint16_t *out_raw) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_raw) return HAL_ERR_INVALID_ARG;
    return s_driver->read_raw(out_raw);
}

hal_status_t hal_adc_direct_read_voltage_mv(float *out_mv) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_mv) return HAL_ERR_INVALID_ARG;
    if (s_driver->read_voltage_mv) {
        return s_driver->read_voltage_mv(out_mv);
    }
    uint16_t raw = 0;
    hal_status_t res = s_driver->read_raw(&raw);
    if (res == HAL_OK) {
        *out_mv = ((float)raw / 4095.0f) * 3300.0f;
    }
    return res;
}

hal_status_t hal_adc_direct_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
