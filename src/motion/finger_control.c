/** @file finger_control.c - see finger_control.h */
#include "motion/finger_control.h"
#include <math.h>
#include <string.h>

hal_status_t finger_default_config(finger_config_t *cfg) {
    if (!cfg) return HAL_ERR_INVALID_ARG;
    /* Starting values from the virtual hand. NOT measured on the real motors. */
    cfg->has_encoder = true;
    cfg->travel_ticks = 900;
    cfg->tolerance_ticks = 15;
    cfg->kp = 0.6f; cfg->ki = 0.1f; cfg->kd = 0.02f;
    cfg->min_duty = 60; cfg->max_duty = 160; cfg->homing_duty = 90;
    cfg->duty_ramp = 15;
    cfg->stall_ms = 250; cfg->stall_ticks = 8;
    cfg->timeout_ms = 3000;
    return HAL_OK;
}

hal_status_t finger_init(finger_t *f, uint8_t channel, const finger_config_t *cfg) {
    if (!f || !cfg || channel >= HAL_MOTOR_CHANNEL_COUNT) return HAL_ERR_INVALID_ARG;
    if (cfg->travel_ticks <= 0 || cfg->tolerance_ticks <= 0 || cfg->tolerance_ticks >= cfg->travel_ticks ||
        cfg->min_duty == 0 || cfg->max_duty < cfg->min_duty || cfg->homing_duty < cfg->min_duty ||
        cfg->homing_duty > cfg->max_duty || cfg->duty_ramp == 0 || cfg->stall_ms == 0 ||
        cfg->stall_ticks <= 0 || cfg->timeout_ms == 0) return HAL_ERR_OUT_OF_RANGE;
    memset(f, 0, sizeof *f);
    f->cfg = *cfg;
    f->channel = channel;
    hal_status_t res = pid_init(&f->pid, cfg->kp, cfg->ki, cfg->kd, (float)cfg->max_duty);
    f->initialized = res == HAL_OK;
    return res;
}

static hal_status_t finish(finger_t *f, finger_state_t state, bool brake) {
    f->state = state;
    f->duty = 0;
    return hal_motor_stop(f->channel, brake);
}

static hal_status_t fail_io(finger_t *f) {
    finish(f, FINGER_STATE_FAULT_IO, true);
    return HAL_ERR_IO;
}

static hal_status_t drive(finger_t *f, bool close, uint8_t wanted) {
    if (wanted > f->duty + f->cfg.duty_ramp) wanted = (uint8_t)(f->duty + f->cfg.duty_ramp);
    f->duty = wanted;
    return hal_motor_set_speed(f->channel, close ? MOTOR_DIR_FORWARD : MOTOR_DIR_REVERSE, wanted);
}

static hal_status_t begin(finger_t *f, uint32_t now_ms) {
    if (f->cfg.has_encoder && hal_encoder_get_ticks(f->channel, &f->position) != HAL_OK) return fail_io(f);
    pid_reset(&f->pid);
    f->duty = 0;
    f->start_ms = f->last_ms = f->progress_ms = now_ms;
    f->start_pos = f->progress_pos = f->position;
    return HAL_OK;
}

hal_status_t finger_home(finger_t *f, uint32_t now_ms) {
    if (!f) return HAL_ERR_INVALID_ARG;
    if (!f->initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = begin(f, now_ms);
    if (res != HAL_OK) return res;
    f->closing = false;
    f->state = FINGER_STATE_HOMING;
    return HAL_OK;
}

hal_status_t finger_move(finger_t *f, float closure, uint8_t duty_limit, uint32_t now_ms) {
    if (!f || !(closure >= 0.0f && closure <= 1.0f)) return HAL_ERR_INVALID_ARG;
    if (!f->initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = begin(f, now_ms);
    if (res != HAL_OK) return res;
    f->duty_limit = duty_limit > f->cfg.max_duty ? f->cfg.max_duty : duty_limit < f->cfg.min_duty ? f->cfg.min_duty : duty_limit;
    f->target = (int32_t)(closure * (float)f->cfg.travel_ticks);
    f->closing = f->cfg.has_encoder ? f->target > f->position : closure > 0.0f;
    f->state = FINGER_STATE_MOVING;
    return HAL_OK;
}

hal_status_t finger_stop(finger_t *f, bool brake) {
    if (!f) return HAL_ERR_INVALID_ARG;
    if (!f->initialized) return HAL_ERR_NOT_INITIALIZED;
    return finish(f, finger_has_fault(f) ? f->state : FINGER_STATE_IDLE, brake);
}

/* The open end stop is the zero position. */
static hal_status_t set_zero(finger_t *f) {
    f->position = 0;
    if (f->cfg.has_encoder && hal_encoder_reset_count(f->channel) != HAL_OK) return fail_io(f);
    return finish(f, FINGER_STATE_AT_TARGET, false);
}

hal_status_t finger_update(finger_t *f, bool force_reached, uint32_t now_ms) {
    if (!f) return HAL_ERR_INVALID_ARG;
    if (!f->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (f->cfg.has_encoder && !finger_has_fault(f) && hal_encoder_get_ticks(f->channel, &f->position) != HAL_OK) return fail_io(f);
    if (!finger_is_busy(f)) return HAL_OK;

    float dt = (float)(now_ms - f->last_ms) / 1000.0f;
    f->last_ms = now_ms;
    bool homing = f->state == FINGER_STATE_HOMING;
    bool timeout = now_ms - f->start_ms >= f->cfg.timeout_ms;
    hal_status_t res;

    if (f->closing && force_reached) return finish(f, FINGER_STATE_HOLDING, true);

    if (!f->cfg.has_encoder) {
        if (timeout) return finish(f, f->closing ? FINGER_STATE_HOLDING : FINGER_STATE_AT_TARGET, f->closing);
        res = drive(f, f->closing, homing ? f->cfg.homing_duty : f->duty_limit);
        return res == HAL_OK ? HAL_OK : fail_io(f);
    }

    int32_t moved = f->position - f->start_pos;
    if ((f->closing ? -moved : moved) > 4 * f->cfg.stall_ticks) return finish(f, FINGER_STATE_FAULT_DIRECTION, true);

    int32_t progress = f->position - f->progress_pos;
    if (progress >= f->cfg.stall_ticks || progress <= -f->cfg.stall_ticks) {
        f->progress_pos = f->position;
        f->progress_ms = now_ms;
    }
    bool stalled = now_ms - f->progress_ms >= f->cfg.stall_ms;

    if (homing) {
        if (stalled) return set_zero(f);
        if (timeout) return finish(f, FINGER_STATE_FAULT_STALL, true);  /* never reached a stop: slipping gear? */
        res = drive(f, false, f->cfg.homing_duty);
        return res == HAL_OK ? HAL_OK : fail_io(f);
    }

    int32_t error = f->target - f->position;
    if (error <= f->cfg.tolerance_ticks && error >= -f->cfg.tolerance_ticks) return finish(f, FINGER_STATE_AT_TARGET, true);
    if (stalled || timeout) {
        if (f->closing) return finish(f, FINGER_STATE_HOLDING, true);   /* object without sensor contact */
        if (f->position < f->cfg.travel_ticks / 10) return set_zero(f); /* reached the open end stop early */
        return finish(f, FINGER_STATE_FAULT_STALL, true);
    }
    float u = pid_update(&f->pid, (float)f->target, (float)f->position, dt);
    float duty = fabsf(u);
    if (duty < (float)f->cfg.min_duty) duty = (float)f->cfg.min_duty;
    if (duty > (float)f->duty_limit) duty = (float)f->duty_limit;
    /* Drive towards the target; near it the derivative may ask for braking, so slow down instead. */
    if ((u > 0.0f) != (error > 0)) duty = (float)f->cfg.min_duty;
    res = drive(f, error > 0, (uint8_t)duty);
    return res == HAL_OK ? HAL_OK : fail_io(f);
}

bool finger_is_busy(const finger_t *f) {
    return f && (f->state == FINGER_STATE_HOMING || f->state == FINGER_STATE_MOVING);
}

bool finger_has_fault(const finger_t *f) {
    return f && f->state >= FINGER_STATE_FAULT_STALL;
}
