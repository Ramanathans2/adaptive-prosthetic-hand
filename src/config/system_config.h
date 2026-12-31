/**
 * @file system_config.h
 * @brief Centralized Hardware Configuration Structures for Adaptive Prosthetic Hand
 * 
 * Separates confirmed hardware specifications from provisional and unconfirmed
 * parameters. Unconfirmed values are marked with:
 * TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED
 */

#ifndef SYSTEM_CONFIG_H
#define SYSTEM_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"
#include "hal/hal_emg.h"
#include "hal/hal_ads1115.h"
#include "hal/hal_adc_direct.h"
#include "hal/hal_motor.h"
#include "hal/hal_encoder.h"
#include "hal/hal_servo.h"
#include "hal/hal_camera.h"
#include "hal/hal_comm.h"
#include "hal/hal_safety.h"

/**
 * @brief Board identity and hardware revision
 */
typedef struct {
    const char *main_board_name;        /**< "NPG Lite ESP32-C6" */
    uint32_t main_board_revision;       /**< TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
    const char *vision_board_name;      /**< "ESP32-CAM" */
    uint32_t vision_board_revision;     /**< TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
} board_identity_config_t;

/**
 * @brief FSR Calibration record per channel
 */
typedef struct {
    float min_voltage_mv;               /**< Voltage when unloaded */
    float max_voltage_mv;               /**< Voltage under maximum rated force */
    float rated_force_n;                /**< Force that produces max_voltage_mv (calibrate!) */
    float contact_threshold_mv;         /**< Voltage threshold detecting object touch */
    float max_safe_force_n;             /**< Force threshold triggering over-grip limit */
} fsr_calibration_record_t;

/**
 * @brief Safety threshold configuration
 */
typedef struct {
    float max_safe_grip_force_n;        /**< Over-grip limit */
    float motor_stall_current_ma;       /**< Stall current cutoff (L293D limit ~600 mA) */
    uint32_t motor_stall_timeout_ms;    /**< Max duration allowed in stall state */
    uint32_t comm_heartbeat_timeout_ms; /**< Inter-board link loss timeout */
    float battery_low_voltage_cutoff_mv;/**< Brownout protection threshold */
} safety_threshold_config_t;

/**
 * @brief Complete centralized system configuration record
 */
typedef struct {
    board_identity_config_t     board_identity;
    emg_config_t                emg;
    ads1115_config_t            ads1115;
    adc_direct_config_t         direct_adc;
    fsr_calibration_record_t    fsr_calibration[FINGER_COUNT];
    motor_channel_config_t      motors[HAL_MOTOR_CHANNEL_COUNT];
    encoder_config_t            encoders[HAL_ENCODER_CHANNEL_COUNT];
    servo_config_t              servo;
    camera_config_t             camera;
    comm_config_t               comm;
    safety_threshold_config_t   safety;
} system_config_t;

/* Configuration initialization and validation API */
hal_status_t system_config_get_default(system_config_t *out_config);
hal_status_t system_config_validate(const system_config_t *config);

#ifdef __cplusplus
}
#endif

#endif /* SYSTEM_CONFIG_H */
