/**
 * @file  safety_supervisor.h
 * @brief Decides every tick whether the hand may move (MOD-14).
 *
 * Latched stops (motors braked until an operator resets): emergency switch,
 * over-grip, finger fault, lost force sensor, low battery.
 * Warnings (hand keeps working): camera link lost, EMG signal lost. Losing the
 * EMG must not open the hand, because the user could drop what they hold.
 *
 * Software is no substitute for a switch that cuts the motor supply.
 */
#ifndef SAFETY_SUPERVISOR_H
#define SAFETY_SUPERVISOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_safety.h"

#define SAFETY_WARN_CAMERA_LOST 0x01u
#define SAFETY_WARN_EMG_LOST    0x02u

typedef struct {
    bool  overgrip, finger_fault, force_sensor_lost;
    bool  camera_lost, emg_lost;
    bool  battery_known;
    float battery_mv;
} safety_inputs_t;

typedef struct {
    float    battery_cutoff_mv;
    uint32_t battery_ticks;        /**< ticks in a row below the cut-off before stopping */
    uint32_t low_ticks;
    bool     motion_allowed;
    fault_code_t fault;
    uint8_t  warnings;
    bool     initialized;
} safety_supervisor_t;

/** The safety and motor HALs must be initialised first. */
hal_status_t safety_supervisor_init(safety_supervisor_t *s, float battery_cutoff_mv, uint32_t battery_ticks);
/** Call every tick before any motor command. Brakes all motors when motion is not allowed. */
hal_status_t safety_supervisor_update(safety_supervisor_t *s, const safety_inputs_t *in);
/** Operator reset. HAL_ERR_SAFETY_INTERLOCK while the cause is still present. */
hal_status_t safety_supervisor_reset(safety_supervisor_t *s, const safety_inputs_t *in);

#ifdef __cplusplus
}
#endif
#endif
