/**
 * @file  finger_control.h
 * @brief Moves one finger safely, with or without an encoder (MOD-08, MOD-09).
 *
 * Position 0 = fully open, travel_ticks = fully closed. FORWARD closes.
 * With an encoder: homing finds the open end stop, a PID controls position, and
 * the motor is stopped on stall or if it turns the wrong way (swapped wires).
 * Without an encoder: the finger runs at a fixed speed until contact or timeout.
 */
#ifndef FINGER_CONTROL_H
#define FINGER_CONTROL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_encoder.h"
#include "hal/hal_motor.h"
#include "motion/closed_loop_pid.h"

typedef enum {
    FINGER_STATE_IDLE = 0,      /**< motor off                                            */
    FINGER_STATE_HOMING,        /**< opening slowly to find the end stop                  */
    FINGER_STATE_MOVING,
    FINGER_STATE_AT_TARGET,     /**< position reached, motor off                          */
    FINGER_STATE_HOLDING,       /**< stopped on an object, motor braked                   */
    FINGER_STATE_FAULT_STALL,   /**< blocked while opening                                */
    FINGER_STATE_FAULT_DIRECTION, /**< encoder counts opposite to the motor: check wires  */
    FINGER_STATE_FAULT_IO       /**< motor or encoder driver returned an error            */
} finger_state_t;

typedef struct {
    bool     has_encoder;
    int32_t  travel_ticks;       /**< encoder ticks from open to closed (measure it!)     */
    int32_t  tolerance_ticks;
    float    kp, ki, kd;         /**< duty counts per tick, per tick-second, per tick/s   */
    uint8_t  min_duty;           /**< smallest duty that moves the finger                 */
    uint8_t  max_duty;
    uint8_t  homing_duty;
    uint8_t  duty_ramp;          /**< largest duty increase per update (soft start)       */
    uint32_t stall_ms;           /**< no movement for this long while driven = stall      */
    int32_t  stall_ticks;        /**< movement smaller than this counts as none           */
    uint32_t timeout_ms;         /**< longest single movement                             */
} finger_config_t;

typedef struct {
    finger_config_t cfg;
    uint8_t  channel;
    finger_state_t state;
    pid_controller_t pid;
    int32_t  target, position;
    uint8_t  duty, duty_limit;
    uint32_t start_ms, last_ms, progress_ms;
    int32_t  start_pos, progress_pos;
    bool     closing, initialized;
} finger_t;

hal_status_t finger_default_config(finger_config_t *cfg);
/** The motor HAL (and encoder HAL if used) must already be initialised for this channel. */
hal_status_t finger_init(finger_t *f, uint8_t channel, const finger_config_t *cfg);
hal_status_t finger_home(finger_t *f, uint32_t now_ms);
/** closure 0 = open .. 1 = closed; duty_limit is clipped to max_duty. */
hal_status_t finger_move(finger_t *f, float closure, uint8_t duty_limit, uint32_t now_ms);
hal_status_t finger_stop(finger_t *f, bool brake);
/** Call every control tick. force_reached = true stops a closing finger. */
hal_status_t finger_update(finger_t *f, bool force_reached, uint32_t now_ms);
bool finger_is_busy(const finger_t *f);
bool finger_has_fault(const finger_t *f);

#ifdef __cplusplus
}
#endif
#endif
