/** @file safety_supervisor.c - see safety_supervisor.h */
#include "safety/safety_supervisor.h"
#include "hal/hal_motor.h"
#include <math.h>
#include <string.h>

hal_status_t safety_supervisor_init(safety_supervisor_t *s, float battery_cutoff_mv, uint32_t battery_ticks) {
    if (!s || !(battery_cutoff_mv > 0.0f) || !isfinite(battery_cutoff_mv) || battery_ticks == 0) return HAL_ERR_INVALID_ARG;
    memset(s, 0, sizeof *s);
    s->battery_cutoff_mv = battery_cutoff_mv;
    s->battery_ticks = battery_ticks;
    s->initialized = true;
    return HAL_OK;
}

static bool battery_low(const safety_supervisor_t *s, const safety_inputs_t *in) {
    return in->battery_known && !(in->battery_mv >= s->battery_cutoff_mv); /* NaN counts as low */
}

static fault_code_t find_cause(const safety_supervisor_t *s, const safety_inputs_t *in) {
    if (in->overgrip) return FAULT_OVERGRIP_LIMIT;
    if (in->finger_fault) return FAULT_MOTOR_STALL;
    if (in->force_sensor_lost) return FAULT_SENSOR_LOST;
    if (s->low_ticks >= s->battery_ticks) return FAULT_BATTERY_LOW;
    return FAULT_NONE;
}

hal_status_t safety_supervisor_update(safety_supervisor_t *s, const safety_inputs_t *in) {
    if (!s || !in) return HAL_ERR_INVALID_ARG;
    if (!s->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!battery_low(s, in)) s->low_ticks = 0;
    else if (s->low_ticks < s->battery_ticks) s->low_ticks++;
    s->warnings = (uint8_t)((in->camera_lost ? SAFETY_WARN_CAMERA_LOST : 0u) | (in->emg_lost ? SAFETY_WARN_EMG_LOST : 0u));

    safety_status_t status = SAFETY_STATUS_FAULT;
    fault_code_t active = FAULT_SOFTWARE_ASSERT, cause = find_cause(s, in);
    if (cause != FAULT_NONE) {
        hal_safety_get_status(&status, &active);
        if (status < SAFETY_STATUS_FAULT) hal_safety_report_fault(cause); /* keep the first cause */
    }
    hal_status_t res = hal_safety_get_status(&status, &active);
    s->motion_allowed = res == HAL_OK && status < SAFETY_STATUS_FAULT && !hal_safety_is_estop_active();
    s->fault = s->motion_allowed ? FAULT_NONE : active;
    if (!s->motion_allowed) {
        hal_safety_request_motor_stop();
        hal_motor_stop_all(true);
    }
    return res;
}

hal_status_t safety_supervisor_reset(safety_supervisor_t *s, const safety_inputs_t *in) {
    if (!s || !in) return HAL_ERR_INVALID_ARG;
    if (!s->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (in->overgrip || in->force_sensor_lost || battery_low(s, in)) return HAL_ERR_SAFETY_INTERLOCK;
    hal_status_t res = hal_safety_reset_estop();  /* a real driver refuses while the switch is open */
    if (res != HAL_OK) return res;
    s->low_ticks = 0;
    return hal_safety_is_estop_active() ? HAL_ERR_SAFETY_INTERLOCK : HAL_OK;
}
