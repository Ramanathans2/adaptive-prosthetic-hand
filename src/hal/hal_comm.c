/**
 * @file hal_comm.c
 * @brief Communication Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_comm.h"

static const hal_comm_interface_t *s_driver = NULL;
static bool s_initialized = false;

hal_status_t hal_comm_register_driver(const hal_comm_interface_t *driver) {
    if (!driver || !driver->init || !driver->send_bytes || !driver->read_bytes) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_comm_init(const comm_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (!config) return HAL_ERR_INVALID_ARG;
    hal_status_t res = s_driver->init(config);
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_comm_send_bytes(const uint8_t *data, size_t length, size_t *out_written) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!data || length == 0) return HAL_ERR_INVALID_ARG;
    return s_driver->send_bytes(data, length, out_written);
}

hal_status_t hal_comm_read_bytes(uint8_t *buffer, size_t max_length, size_t *out_read, uint32_t timeout_ms) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!buffer || max_length == 0 || !out_read) return HAL_ERR_INVALID_ARG;
    return s_driver->read_bytes(buffer, max_length, out_read, timeout_ms);
}

hal_status_t hal_comm_available(size_t *out_count) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_count) return HAL_ERR_INVALID_ARG;
    if (s_driver->available) {
        return s_driver->available(out_count);
    }
    *out_count = 0;
    return HAL_OK;
}

hal_status_t hal_comm_flush(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->flush) {
        return s_driver->flush();
    }
    return HAL_OK;
}

hal_status_t hal_comm_get_status(comm_status_t *out_status) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_status) return HAL_ERR_INVALID_ARG;
    if (s_driver->get_status) {
        return s_driver->get_status(out_status);
    }
    *out_status = COMM_STATUS_IDLE;
    return HAL_OK;
}

hal_status_t hal_comm_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
