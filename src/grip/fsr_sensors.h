/**
 * @file  fsr_sensors.h
 * @brief Five fingertip force readings in newton (MOD-05).
 *
 * Thumb..Ring use the ADS1115, Pinky uses the on-chip ADC. One ADS1115 channel
 * is read per call so that the control loop never waits for four conversions:
 * at a 10 ms tick every finger is refreshed at least every 40 ms.
 *
 * Force model: FSR conductance rises linearly with force, and the divider gives
 *   conductance ~ V / (Vsupply - V)
 * The two calibration points (no load, rated force) come from system_config.
 * The defaults are NOT measured: calibrate with known weights.
 */
#ifndef FSR_SENSORS_H
#define FSR_SENSORS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "config/system_config.h"

#define FSR_SUPPLY_MV        3300.0f
#define FSR_MAX_READ_ERRORS  5u      /**< failed reads in a row before a sensor is "lost" */

typedef struct {
    bool     enabled, valid;
    float    voltage_mv, force_n;
    uint32_t errors;
} fsr_reading_t;

typedef struct {
    fsr_calibration_record_t cal[FINGER_COUNT];
    fsr_reading_t reading[FINGER_COUNT];
    uint8_t next_ads;
    bool initialized;
} fsr_sensors_t;

/** enabled[f] = false for a finger without a sensor. The ADC HALs must be initialised first. */
hal_status_t fsr_sensors_init(fsr_sensors_t *s, const fsr_calibration_record_t cal[FINGER_COUNT], const bool enabled[FINGER_COUNT]);
hal_status_t fsr_sensors_update(fsr_sensors_t *s);
/** Convert one voltage; exposed for calibration and tests. */
float fsr_voltage_to_force(const fsr_calibration_record_t *cal, float mv);
/** True when an enabled sensor failed FSR_MAX_READ_ERRORS times in a row. */
bool fsr_sensors_any_lost(const fsr_sensors_t *s);

#ifdef __cplusplus
}
#endif
#endif
