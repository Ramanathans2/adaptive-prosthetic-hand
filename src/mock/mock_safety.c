/**
 * @file mock_safety.c
 * @brief Desktop mock adapter implementation for Safety & Fault Supervision
 */

#include "mock/mock_safety.h"
#include <string.h>

static bool s_estop_active = false;
static safety_status_t s_status = SAFETY_STATUS_NORMAL;
static fault_code_t s_active_fault = FAULT_NONE;
static bool s_motor_stop_requested = false;

static hal_status_t mock_safety_init_impl(void) {
    s_estop_active = false;
    s_status = SAFETY_STATUS_NORMAL;
    s_active_fault = FAULT_NONE;
    s_motor_stop_requested = false;
    return HAL_OK;
}

static hal_status_t mock_safety_trigger_estop_impl(fault_code_t reason) {
    s_estop_active = true;
    s_status = SAFETY_STATUS_ESTOP;
    s_active_fault = reason;
    s_motor_stop_requested = true;
    return HAL_OK;
}

static hal_status_t mock_safety_reset_estop_impl(void) {
    s_estop_active = false;
    s_status = SAFETY_STATUS_NORMAL;
    s_active_fault = FAULT_NONE;
    s_motor_stop_requested = false;
    return HAL_OK;
}

static bool mock_safety_is_estop_active_impl(void) {
    return s_estop_active;
}

static hal_status_t mock_safety_report_fault_impl(fault_code_t code) {
    if (code == FAULT_HARDWARE_ESTOP || code == FAULT_OVERGRIP_LIMIT) {
        s_active_fault = code;
        s_status = SAFETY_STATUS_ESTOP;
        s_estop_active = true;
        s_motor_stop_requested = true;
    } else if (code != FAULT_NONE) {
        /* A latched E-stop has priority: a lesser fault must not downgrade the
         * reported status or overwrite the E-stop reason (single fault slot). */
        if (s_estop_active) return HAL_OK;
        s_active_fault = code;
        s_status = SAFETY_STATUS_FAULT;
    }
    return HAL_OK;
}

static hal_status_t mock_safety_clear_fault_impl(fault_code_t code) {
    /* An E-stop is only released through reset_estop(). */
    if (s_estop_active) return HAL_ERR_SAFETY_INTERLOCK;
    if (s_active_fault == code) {
        s_active_fault = FAULT_NONE;
        if (!s_estop_active) {
            s_status = SAFETY_STATUS_NORMAL;
        }
    }
    return HAL_OK;
}

static hal_status_t mock_safety_get_status_impl(safety_status_t *out_status, fault_code_t *out_active_fault) {
    if (!out_status || !out_active_fault) return HAL_ERR_INVALID_ARG;
    *out_status = s_status;
    *out_active_fault = s_active_fault;
    return HAL_OK;
}

static hal_status_t mock_safety_request_motor_stop_impl(void) {
    s_motor_stop_requested = true;
    return HAL_OK;
}

static hal_status_t mock_safety_deinit_impl(void) {
    return HAL_OK;
}

static const hal_safety_interface_t s_mock_safety_driver = {
    .init               = mock_safety_init_impl,
    .trigger_estop      = mock_safety_trigger_estop_impl,
    .reset_estop        = mock_safety_reset_estop_impl,
    .is_estop_active    = mock_safety_is_estop_active_impl,
    .report_fault       = mock_safety_report_fault_impl,
    .clear_fault        = mock_safety_clear_fault_impl,
    .get_status         = mock_safety_get_status_impl,
    .request_motor_stop = mock_safety_request_motor_stop_impl,
    .deinit             = mock_safety_deinit_impl
};

const hal_safety_interface_t* mock_safety_get_interface(void) {
    return &s_mock_safety_driver;
}

hal_status_t mock_safety_inject_fault(fault_code_t fault) {
    return mock_safety_report_fault_impl(fault);
}

bool mock_safety_was_motor_stop_requested(void) {
    return s_motor_stop_requested;
}

void mock_safety_reset(void) {
    s_estop_active = false;
    s_status = SAFETY_STATUS_NORMAL;
    s_active_fault = FAULT_NONE;
    s_motor_stop_requested = false;
}
