/**
 * @file  closed_loop_pid.h
 * @brief Small PID controller with output limit and anti-windup (MOD-09).
 * The derivative acts on the measurement, so a new target causes no kick.
 */
#ifndef CLOSED_LOOP_PID_H
#define CLOSED_LOOP_PID_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"

typedef struct {
    float kp, ki, kd, out_limit;
    float integral, last_measured;
    bool  primed;
} pid_controller_t;

hal_status_t pid_init(pid_controller_t *p, float kp, float ki, float kd, float out_limit);
void  pid_reset(pid_controller_t *p);
/** Returns a value in -out_limit..+out_limit. dt_s must be > 0, otherwise 0 is returned. */
float pid_update(pid_controller_t *p, float target, float measured, float dt_s);

#ifdef __cplusplus
}
#endif
#endif
