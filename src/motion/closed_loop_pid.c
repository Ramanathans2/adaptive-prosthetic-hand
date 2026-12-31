/** @file closed_loop_pid.c - see closed_loop_pid.h */
#include "motion/closed_loop_pid.h"
#include <math.h>

hal_status_t pid_init(pid_controller_t *p, float kp, float ki, float kd, float out_limit) {
    if (!p || !(kp >= 0.0f) || !(ki >= 0.0f) || !(kd >= 0.0f) || !(out_limit > 0.0f) ||
        !isfinite(kp) || !isfinite(ki) || !isfinite(kd) || !isfinite(out_limit)) return HAL_ERR_INVALID_ARG;
    p->kp = kp; p->ki = ki; p->kd = kd; p->out_limit = out_limit;
    pid_reset(p);
    return HAL_OK;
}

void pid_reset(pid_controller_t *p) {
    p->integral = 0.0f;
    p->last_measured = 0.0f;
    p->primed = false;
}

float pid_update(pid_controller_t *p, float target, float measured, float dt_s) {
    if (!(dt_s > 0.0f) || !isfinite(target) || !isfinite(measured)) return 0.0f;
    float error = target - measured;
    float rate = p->primed ? (measured - p->last_measured) / dt_s : 0.0f;
    p->last_measured = measured;
    p->primed = true;
    float step = p->ki * error * dt_s;
    float out = p->kp * error + p->integral + step - p->kd * rate;
    if (out > p->out_limit) {
        if (step < 0.0f) p->integral += step;   /* integrate only when it leaves the limit */
        return p->out_limit;
    }
    if (out < -p->out_limit) {
        if (step > 0.0f) p->integral += step;
        return -p->out_limit;
    }
    p->integral += step;
    return out;
}
