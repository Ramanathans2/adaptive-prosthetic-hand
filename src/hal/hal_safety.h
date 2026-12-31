/**
 * @file hal_safety.h
 * @brief Hardware Abstraction Layer interface for Safety & Fault Supervision
 * 
 * Coordinates emergency stop states, fault reporting, acknowledgement,
 * and high-priority motor kill requests.
 * 
 * NOTE: Software safety functions do NOT substitute for a physical
 * emergency power-cut switch / hardware interlock.
 */

#ifndef HAL_SAFETY_H
#define HAL_SAFETY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

/**
 * @brief System safety state
 */
typedef enum {
    SAFETY_STATUS_NORMAL  = 0, /**< All systems nominal, motion permitted */
    SAFETY_STATUS_WARNING = 1, /**< Approaching limits (e.g. high grip force or temperature) */
    SAFETY_STATUS_FAULT   = 2, /**< Non-critical fault latched, motions restricted */
    SAFETY_STATUS_ESTOP   = 3  /**< EMERGENCY STOP ACTIVE: all actuators immediately disabled */
} safety_status_t;

/**
 * @brief Fault codes
 */
typedef enum {
    FAULT_NONE             = 0,
    FAULT_OVERGRIP_LIMIT   = 1, /**< Grip force exceeded maximum safe threshold */
    FAULT_MOTOR_STALL      = 2, /**< Motor current draw or no-tick condition detected */
    FAULT_COMM_TIMEOUT     = 3, /**< Inter-board heartbeat lost */
    FAULT_SENSOR_LOST      = 4, /**< ADC / I2C / EMG disconnected or open circuit */
    FAULT_BATTERY_LOW      = 5, /**< Battery voltage below brownout threshold */
    FAULT_HARDWARE_ESTOP   = 6, /**< Physical E-stop button / switch triggered */
    FAULT_SOFTWARE_ASSERT  = 7  /**< Critical software invariant violated */
} fault_code_t;

/**
 * @brief Function pointer table defining Safety HAL interface
 */
typedef struct {
    hal_status_t (*init)(void);
    hal_status_t (*trigger_estop)(fault_code_t reason);
    hal_status_t (*reset_estop)(void);
    bool         (*is_estop_active)(void);
    hal_status_t (*report_fault)(fault_code_t code);
    hal_status_t (*clear_fault)(fault_code_t code);
    hal_status_t (*get_status)(safety_status_t *out_status, fault_code_t *out_active_fault);
    hal_status_t (*request_motor_stop)(void);
    hal_status_t (*deinit)(void);
} hal_safety_interface_t;

/* Global driver management */
hal_status_t hal_safety_register_driver(const hal_safety_interface_t *driver);
hal_status_t hal_safety_init(void);
hal_status_t hal_safety_trigger_estop(fault_code_t reason);
hal_status_t hal_safety_reset_estop(void);
bool         hal_safety_is_estop_active(void);
hal_status_t hal_safety_report_fault(fault_code_t code);
hal_status_t hal_safety_clear_fault(fault_code_t code);
hal_status_t hal_safety_get_status(safety_status_t *out_status, fault_code_t *out_active_fault);
hal_status_t hal_safety_request_motor_stop(void);
hal_status_t hal_safety_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_SAFETY_H */
