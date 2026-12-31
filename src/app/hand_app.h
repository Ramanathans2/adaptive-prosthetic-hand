/**
 * @file  hand_app.h
 * @brief The complete hand program (MOD-15): sensors -> safety -> decisions -> motors.
 *
 *   CALIBRATING -> HOMING -> READY -> CLOSING -> HOLDING -> OPENING -> READY
 *                             any state -> FAULT -> (reset) -> HOMING
 *
 * One muscle contraction closes the hand, the next one opens it. The camera
 * chooses the grip; without a fresh, confident result the default grip is used.
 * Contains no hardware code: register real or mock drivers first, then call
 * hand_app_step() every HAND_APP_TICK_MS milliseconds.
 */
#ifndef HAND_APP_H
#define HAND_APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "comm/comm_protocol.h"
#include "config/system_config.h"
#include "emg/emg_acquisition.h"
#include "emg/emg_activation.h"
#include "emg/emg_pipeline.h"
#include "grip/grip_force.h"
#include "motion/finger_control.h"
#include "safety/safety_supervisor.h"
#include "vision/tinyml_vision.h"

#define HAND_APP_TICK_MS    10u
#define HAND_APP_EMG_WINDOW 100u
#define HAND_APP_EMG_BUFFER 64u

typedef enum {
    HAND_CALIBRATING = 0, HAND_HOMING, HAND_READY, HAND_CLOSING, HAND_HOLDING, HAND_OPENING, HAND_FAULT
} hand_state_t;

typedef enum { HAND_CMD_CLOSE, HAND_CMD_OPEN, HAND_CMD_STOP, HAND_CMD_RESET, HAND_CMD_CALIBRATE } hand_command_t;

/** How to hold one kind of object. */
typedef struct {
    float   closure[FINGER_COUNT];  /**< 0 = open .. 1 = closed        */
    float   force_n;                /**< each finger stops at this     */
    uint8_t duty;                   /**< closing speed                 */
    float   servo_deg;
} hand_grip_t;

typedef struct {
    system_config_t         sys;
    emg_activation_config_t activation;
    finger_config_t         finger[FINGER_COUNT];
    bool                    finger_enabled[FINGER_COUNT];
    bool                    fsr_enabled[FINGER_COUNT];
    bool                    emg_enabled, servo_enabled, camera_enabled;
    bool                    emg_queued;            /**< true: the driver has a queue, read it empty (real
                                                        hardware). false: read by elapsed time (mock)     */
    double                  mains_hz;              /**< notch filter: 50 or 60, 0 = off   */
    uint8_t                 min_confidence;        /**< percent                           */
    uint32_t                vision_max_age_ms;
    hand_grip_t             grip[VISION_CLASS_COUNT]; /**< [VISION_NONE] is the default grip */
    float                 (*read_battery_mv)(void);   /**< NULL = battery not measured       */
} hand_app_config_t;

typedef struct {
    hand_app_config_t cfg;
    hand_state_t  state;
    const char   *failed_part;       /**< set when hand_app_init() fails */
    emg_acq_t     acq;
    emg_acq_record_t acq_buffer[HAND_APP_EMG_BUFFER];
    emg_pipeline_t pipeline;
    float         emg_window[HAND_APP_EMG_WINDOW];
    float         envelope;
    emg_activation_t activation;
    emg_activation_output_t muscle;
    fsr_sensors_t fsr;
    grip_force_t  force;
    finger_t      finger[FINGER_COUNT];
    comm_parser_t parser;
    vision_result_t vision;
    uint32_t      vision_ms, link_ms;
    bool          vision_seen, link_seen;
    vision_class_t grip_used;
    safety_supervisor_t safety;
    safety_inputs_t safety_in;
    uint32_t      last_ms;
    bool          started, initialized;
} hand_app_t;

hal_status_t hand_app_default_config(hand_app_config_t *cfg);
/** Checks the configuration and starts every enabled part. All drivers must be registered. */
hal_status_t hand_app_init(hand_app_t *a, const hand_app_config_t *cfg);
hal_status_t hand_app_step(hand_app_t *a, uint32_t now_ms);
/** Operator commands, e.g. from the serial port. HAL_ERR_BUSY if not possible in this state. */
hal_status_t hand_app_command(hand_app_t *a, hand_command_t cmd, uint32_t now_ms);
const char *hand_state_name(hand_state_t s);
const char *hand_fault_name(fault_code_t f);

#ifdef __cplusplus
}
#endif
#endif
