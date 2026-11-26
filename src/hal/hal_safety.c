/**
 * @file hal_safety.c
 * @brief Safety & Fault Supervision Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_safety.h"

static const hal_safety_interface_t *s_driver = NULL;
static bool s_initialized = false;

hal_status_t hal_safety_register_driver(const hal_safety_interface_t *driver) {
    if (!driver || !driver->init || !driver->trigger_estop || !driver->is_estop_active) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_safety_init(void) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = s_driver->init();
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_safety_trigger_estop(fault_code_t reason) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    return s_driver->trigger_estop(reason);
}

hal_status_t hal_safety_reset_estop(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    return s_driver->reset_estop();
}

bool hal_safety_is_estop_active(void) {
    if (!s_driver || !s_initialized) return true; /* Fail-safe default */
    return s_driver->is_estop_active();
}

hal_status_t hal_safety_report_fault(fault_code_t code) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->report_fault) {
        return s_driver->report_fault(code);
    }
    return HAL_OK;
}

hal_status_t hal_safety_clear_fault(fault_code_t code) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->clear_fault) {
        return s_driver->clear_fault(code);
    }
    return HAL_OK;
}

hal_status_t hal_safety_get_status(safety_status_t *out_status, fault_code_t *out_active_fault) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_status || !out_active_fault) return HAL_ERR_INVALID_ARG;
    if (s_driver->get_status) {
        return s_driver->get_status(out_status, out_active_fault);
    }
    *out_status = SAFETY_STATUS_NORMAL;
    *out_active_fault = FAULT_NONE;
    return HAL_OK;
}

hal_status_t hal_safety_request_motor_stop(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (s_driver->request_motor_stop) {
        return s_driver->request_motor_stop();
    }
    return HAL_OK;
}

hal_status_t hal_safety_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
