/**
 * @file system_config.c
 * @brief Centralized Hardware Configuration Implementation & Validation
 */

#include "config/system_config.h"
#include <string.h>
#include <math.h>

hal_status_t system_config_get_default(system_config_t *out_config) {
    if (!out_config) return HAL_ERR_INVALID_ARG;
    memset(out_config, 0, sizeof(system_config_t));

    /* 1. Board Identity */
    out_config->board_identity.main_board_name = "NPG Lite ESP32-C6";
    out_config->board_identity.main_board_revision = 0; /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
    out_config->board_identity.vision_board_name = "ESP32-CAM";
    out_config->board_identity.vision_board_revision = 0; /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */

    /* 2. EMG Configuration */
    out_config->emg.mode = EMG_MODE_RAW_DIFFERENTIAL;
    out_config->emg.sampling_rate_hz = 1000;
    out_config->emg.adc_resolution_bits = 12;
    out_config->emg.reference_voltage_mv = 3300.0f;

    /* 3. ADS1115 4-Channel Configuration (A0–A3) */
    out_config->ads1115.i2c_address = 0x48; /* Default when ADDR pin connected to GND */
    out_config->ads1115.i2c_clock_speed = 400000;
    out_config->ads1115.gain = ADS1115_FSR_4_096V; /* the 3.3 V divider would clip at 2.048 V */
    out_config->ads1115.rate = ADS1115_DR_860_SPS; /* about 1.2 ms per conversion */

    /* 4. Direct ADC Configuration (5th FSR - Pinky) */
    out_config->direct_adc.resolution_bits = 12;
    out_config->direct_adc.vref_mv = 3300.0f;
    out_config->direct_adc.sampling_rate_hz = 200;

    /* 5. 5-Channel FSR Calibration Records */
    for (int ch = 0; ch < FINGER_COUNT; ch++) {
        out_config->fsr_calibration[ch].min_voltage_mv = 50.0f;
        out_config->fsr_calibration[ch].max_voltage_mv = 3100.0f;
        out_config->fsr_calibration[ch].rated_force_n = 30.0f; /* NOT measured: calibrate with weights */
        out_config->fsr_calibration[ch].contact_threshold_mv = 150.0f;
        out_config->fsr_calibration[ch].max_safe_force_n = 20.0f;
    }

    /* 6. 5-Channel Motor Configuration (3x L293D) */
    for (int ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        out_config->motors[ch].pwm_frequency_hz = 20000; /* 20 kHz silent */
        out_config->motors[ch].pwm_resolution_bits = 8;  /* 0-255 */
        out_config->motors[ch].max_duty_percent = 95;    /* 95% limit to protect drivers */
    }

    /* 7. 5-Channel Quadrature Encoders */
    for (int ch = 0; ch < HAL_ENCODER_CHANNEL_COUNT; ch++) {
        out_config->encoders[ch].counts_per_revolution = 12;  /* Motor shaft CPR TODO: CONFIRM */
        out_config->encoders[ch].gear_ratio = 150.0f;        /* N20 gearbox TODO: CONFIRM */
        out_config->encoders[ch].invert_direction = false;
    }

    /* 8. MG90S Auxiliary Servo */
    out_config->servo.min_angle_deg = 15.0f;   /* Safe mechanical travel limit */
    out_config->servo.max_angle_deg = 165.0f;  /* Safe mechanical travel limit */
    out_config->servo.min_pulse_us = 500;
    out_config->servo.max_pulse_us = 2500;
    out_config->servo.pwm_frequency_hz = 50;

    /* 9. ESP32-CAM (OV2640) */
    out_config->camera.width = 96;
    out_config->camera.height = 96;
    out_config->camera.format = CAM_PIXFORMAT_GRAYSCALE;
    out_config->camera.frame_count = 2;

    /* 10. Inter-Board Communication (UART) */
    out_config->comm.baud_rate = 115200;
    out_config->comm.rx_timeout_ms = 100;
    out_config->comm.rx_buffer_size = 512;
    out_config->comm.tx_buffer_size = 512;

    /* 11. Safety Thresholds */
    out_config->safety.max_safe_grip_force_n = 25.0f;
    out_config->safety.motor_stall_current_ma = 550.0f; /* Must remain below L293D 600mA limit */
    out_config->safety.motor_stall_timeout_ms = 1500;
    out_config->safety.comm_heartbeat_timeout_ms = 500;
    out_config->safety.battery_low_voltage_cutoff_mv = 9600.0f; /* 3S Li-ion cutoff */

    return HAL_OK;
}

hal_status_t system_config_validate(const system_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;

    /* Validate EMG */
    /* isfinite() guards: NaN compares false against everything, so plain
     * "<= 0" / ">=" checks would silently accept NaN. */
    if (config->emg.sampling_rate_hz == 0 || config->emg.sampling_rate_hz > HAL_EMG_MAX_SAMPLING_RATE_HZ ||
        !isfinite(config->emg.reference_voltage_mv) ||
        config->emg.reference_voltage_mv <= 0.0f) {
        return HAL_ERR_OUT_OF_RANGE;
    }

    /* Validate ADS1115 */
    if (config->ads1115.i2c_address < 0x48 || config->ads1115.i2c_address > 0x4B) {
        return HAL_ERR_OUT_OF_RANGE;
    }

    /* Validate Motors */
    for (int ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        if (config->motors[ch].pwm_frequency_hz == 0 || config->motors[ch].max_duty_percent > 100) {
            return HAL_ERR_OUT_OF_RANGE;
        }
    }

    /* Validate Servo */
    if (!isfinite(config->servo.min_angle_deg) || !isfinite(config->servo.max_angle_deg) ||
        config->servo.min_angle_deg >= config->servo.max_angle_deg ||
        config->servo.min_pulse_us >= config->servo.max_pulse_us) {
        return HAL_ERR_OUT_OF_RANGE;
    }

    /* Validate Comm */
    if (config->comm.baud_rate == 0 || config->comm.rx_timeout_ms == 0) {
        return HAL_ERR_OUT_OF_RANGE;
    }

    /* Validate Safety */
    if (!isfinite(config->safety.max_safe_grip_force_n) || !isfinite(config->safety.motor_stall_current_ma) ||
        config->safety.max_safe_grip_force_n <= 0.0f || config->safety.motor_stall_current_ma <= 0.0f) {
        return HAL_ERR_OUT_OF_RANGE;
    }

    return HAL_OK;
}
