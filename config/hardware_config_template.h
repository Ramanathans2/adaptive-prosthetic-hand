/**
 * @file hardware_config_template.h
 * @brief Authoritative Hardware Configuration Template for Adaptive Prosthetic Hand
 * 
 * ==============================================================================
 * PRIMARY HARDWARE REFERENCE:
 * Document: Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx
 * 
 * NOTICE FOR ELECTRONICS / HARDWARE TEAM:
 * ==============================================================================
 * This header defines the configuration parameters for the physical components:
 * 1. Main Controller: NPG Lite ESP32-C6 Board
 * 2. Vision Node: ESP32-CAM (OV2640)
 * 3. EMG Interface: 6 electrode inputs + 1 reference connected to NPG Lite
 * 4. FSR Sensors: 5x FSRs with 10 kOhm dividers (4 on ADS1115, 1 on NPG Lite ADC)
 * 5. Motor Drivers: 3x L293D ICs driving 5x N20 geared DC motors (1 channel unused)
 * 6. Encoders: 5x quadrature encoders (10 digital feedback lines: EN1 & EN2)
 * 7. Servo: MG90S 5V PWM servo (integration interface for completed angle control)
 * 8. Power Architecture: 6x 18650 cells, dual buck converters (5V and 3.3V)
 * 
 * INSTRUCTIONS:
 * - Copy this file to 'hardware_config.h'
 * - Replace all fields marked 'TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED'
 *   with verified hardware values from confirmed schematics and datasheets.
 * - Do NOT modify core software algorithms when assigning physical pins.
 * ==============================================================================
 */

#ifndef HARDWARE_CONFIG_TEMPLATE_H
#define HARDWARE_CONFIG_TEMPLATE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * 1. BOARD IDENTITY & BOARD REVISION
 * ============================================================================ */
/** @brief Main Controller Board Model (NPG Lite ESP32-C6) */
#define CONF_MAIN_BOARD_NAME                "NPG Lite ESP32-C6"
/** @brief Exact PCB / Hardware Revision (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_MAIN_BOARD_REVISION            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0

/** @brief Vision Processing Node Model */
#define CONF_VISION_BOARD_NAME              "ESP32-CAM"
/** @brief ESP32-CAM Variant (e.g. AI-Thinker, TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_VISION_BOARD_REVISION          /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0

/* ============================================================================
 * 2. NPG LITE EMG SENSOR ACQUISITION INTERFACE
 * ============================================================================ */
/** @brief EMG Analog Input Pin on NPG Lite (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_EMG_INPUT_PIN                  /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief EMG Sampling Frequency in Hertz */
#define CONF_EMG_SAMPLING_FREQ_HZ           1000
/** @brief EMG Raw ADC Bit Resolution (12-bit standard on ESP32-C6) */
#define CONF_EMG_ADC_RESOLUTION_BITS        12
/** @brief Full scale reference voltage in millivolts */
#define CONF_EMG_ADC_VREF_MV                3300
/** @brief EMG Signal Conditioning Type: 0 = Raw Differential, 1 = Pre-conditioned Envelope */
#define CONF_EMG_SIGNAL_TYPE                /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0
/** @brief Powerline interference notch filter frequency in Hz (50 or 60 Hz) */
#define CONF_EMG_NOTCH_FREQ_HZ              50
/** @brief Muscle activation bandpass filter low cutoff in Hz */
#define CONF_EMG_BANDPASS_LOW_HZ            20
/** @brief Muscle activation bandpass filter high cutoff in Hz */
#define CONF_EMG_BANDPASS_HIGH_HZ           450

/* ============================================================================
 * 3. 5-CHANNEL FSR SENSOR HARDWARE CONFIGURATION
 * ============================================================================ */
#define CONF_FSR_CHANNEL_COUNT              5
#define CONF_FSR_INDEX_THUMB                0
#define CONF_FSR_INDEX_INDEX                1
#define CONF_FSR_INDEX_MIDDLE               2
#define CONF_FSR_INDEX_RING                 3
#define CONF_FSR_INDEX_PINKY                4

/** @brief Voltage divider reference pull-down resistance in Ohms (5x 10 kOhm resistors confirmed) */
#define CONF_FSR_DIVIDER_RESISTANCE_OHM     10000
/** @brief FSR Acquisition Sampling Rate in Hertz */
#define CONF_FSR_SAMPLING_FREQ_HZ           200

/* --- 3A. ADS1115 I2C Configuration (Reads 4 FSR Channels) --- */
/** @brief ADS1115 7-bit I2C Slave Address (Default: 0x48 when ADDR connected to GND) */
#define CONF_ADS1115_I2C_ADDR               0x48
/** @brief NPG Lite I2C SDA Pin (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED; Provisional: GPIO23) */
#define CONF_ADS1115_I2C_SDA_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief NPG Lite I2C SCL Pin (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED; Provisional: GPIO22) */
#define CONF_ADS1115_I2C_SCL_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief ADS1115 I2C Bus Clock Speed in Hz */
#define CONF_ADS1115_I2C_FREQ_HZ            400000

/** @brief ADS1115 Channel Mappings for first 4 FSRs */
#define CONF_ADS1115_CHAN_THUMB             0   /* A0: Thumb FSR */
#define CONF_ADS1115_CHAN_INDEX             1   /* A1: Index FSR */
#define CONF_ADS1115_CHAN_MIDDLE            2   /* A2: Middle FSR */
#define CONF_ADS1115_CHAN_RING              3   /* A3: Ring FSR */

/* --- 3B. Fifth FSR Direct ADC Input on NPG Lite --- */
/** @brief NPG Lite Dedicated ADC Input Pin for 5th FSR (Pinky) */
#define CONF_FSR_PIN_PINKY_DIRECT_ADC       /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* ============================================================================
 * 4. 5-CHANNEL MOTOR DRIVER (3x L293D ICs) & PWM CONFIGURATION
 * ============================================================================ */
#define CONF_MOTOR_COUNT                    5
#define CONF_MOTOR_INDEX_THUMB              0
#define CONF_MOTOR_INDEX_INDEX              1
#define CONF_MOTOR_INDEX_MIDDLE             2
#define CONF_MOTOR_INDEX_RING               3
#define CONF_MOTOR_INDEX_PINKY              4

/** @brief Motor PWM Carrier Frequency in Hz (typically 20 kHz for ultrasonic/silent operation) */
#define CONF_MOTOR_PWM_FREQ_HZ              20000
/** @brief Motor PWM Resolution in Bits */
#define CONF_MOTOR_PWM_RESOLUTION_BITS      8

/* --- L293D Channel 1 (Thumb Motor) --- */
#define CONF_MOTOR_0_DIR_IN1_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_0_DIR_IN2_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_0_PWM_EN_PIN             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* --- L293D Channel 2 (Index Motor) --- */
#define CONF_MOTOR_1_DIR_IN1_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_1_DIR_IN2_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_1_PWM_EN_PIN             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* --- L293D Channel 3 (Middle Motor) --- */
#define CONF_MOTOR_2_DIR_IN1_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_2_DIR_IN2_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_2_PWM_EN_PIN             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* --- L293D Channel 4 (Ring Motor) --- */
#define CONF_MOTOR_3_DIR_IN1_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_3_DIR_IN2_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_3_PWM_EN_PIN             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* --- L293D Channel 5 (Pinky Motor) --- */
#define CONF_MOTOR_4_DIR_IN1_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_4_DIR_IN2_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_MOTOR_4_PWM_EN_PIN             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* Unused L293D Channel 6 must be disabled with inputs grounded in hardware */

/* ============================================================================
 * 5. 5-CHANNEL ENCODER INTERFACE (10 DIGITAL INPUT SIGNALS)
 * ============================================================================ */
#define CONF_ENCODER_COUNT                  5

/** @brief N20 Motor Encoder Counts Per Revolution (CPR) (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_ENCODER_CPR                    /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0
/** @brief Gearbox Reduction Ratio (e.g. 100:1, 150:1, 298:1) */
#define CONF_MOTOR_GEAR_RATIO               /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0

/* --- Encoder Signal Input Pins on NPG Lite (EN1 and EN2 per motor) --- */
#define CONF_ENCODER_0_EN1_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_ENCODER_0_EN2_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

#define CONF_ENCODER_1_EN1_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_ENCODER_1_EN2_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

#define CONF_ENCODER_2_EN1_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_ENCODER_2_EN2_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

#define CONF_ENCODER_3_EN1_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_ENCODER_3_EN2_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

#define CONF_ENCODER_4_EN1_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
#define CONF_ENCODER_4_EN2_PIN              /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* ============================================================================
 * 6. MG90S SERVO CONFIGURATION (AUXILIARY ACTUATOR)
 * ============================================================================ */
/** @brief Host Board: 1 = NPG Lite ESP32-C6, 2 = ESP32-CAM */
#define CONF_SERVO_HOST_BOARD               /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 1
/** @brief Servo PWM Signal Pin (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_SERVO_PWM_PIN                  /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Servo Operating Frequency (50 Hz standard for analog servos) */
#define CONF_SERVO_FREQ_HZ                  50
/** @brief Pulse width in microseconds for 0 degrees (calibrated safe lower limit) */
#define CONF_SERVO_MIN_PULSE_US             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 500
/** @brief Pulse width in microseconds for 180 degrees (calibrated safe upper limit) */
#define CONF_SERVO_MAX_PULSE_US             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 2500

/* ============================================================================
 * 7. INTER-BOARD SERIAL COMMUNICATION (ESP32-CAM <-> NPG LITE)
 * ============================================================================ */
/** @brief UART Baud Rate */
#define CONF_COMM_BAUD_RATE                 115200
/** @brief NPG Lite RX Pin (Provisional candidate: GPIO17) */
#define CONF_COMM_NPG_RX_PIN                /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief NPG Lite TX Pin (Provisional candidate: GPIO16) */
#define CONF_COMM_NPG_TX_PIN                /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Communication Timeout in milliseconds */
#define CONF_COMM_TIMEOUT_MS                100

/* ============================================================================
 * 8. SENSOR CALIBRATION VALUES & SAFETY THRESHOLDS
 * ============================================================================ */
/** @brief EMG Muscle Activation Minimum Threshold (normalized scale 0.0 - 1.0) */
#define CONF_EMG_ACTIVATION_THRESHOLD       /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0.35f
/** @brief EMG Baseline Noise Calibration Window Duration (milliseconds) */
#define CONF_EMG_CALIBRATION_WINDOW_MS      2000

/** @brief Minimum FSR Contact Force Threshold (ADC counts / calibrated mN) */
#define CONF_FSR_CONTACT_THRESHOLD          /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 200
/** @brief Maximum Safe Grip Force Limit before triggering Over-Grip Cutoff */
#define CONF_FSR_OVERGRIP_LIMIT             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 3500

/** @brief Motor Stall Current Threshold (mA) to prevent L293D thermal overload */
#define CONF_MOTOR_STALL_CURRENT_MA         /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 500
/** @brief Motor Maximum Continuous Run Timeout (milliseconds) */
#define CONF_MOTOR_MAX_RUN_TIMEOUT_MS       3000

/* ============================================================================
 * 9. EMERGENCY MOTOR STOP & POWER SUPERVISION
 * ============================================================================ */
/** @brief Dedicated Emergency Stop Physical Pin on NPG Lite (-1 if software-only) */
#define CONF_ESTOP_PIN                      /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Battery Voltage Sensing ADC Pin on NPG Lite (-1 if unmonitored) */
#define CONF_BATTERY_MONITOR_ADC_PIN        /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Battery Low-Voltage Cutoff in millivolts (e.g. 3S cutoff ~9600 mV) */
#define CONF_BATTERY_LOW_VOLTAGE_MV         /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 9600

#ifdef __cplusplus
}
#endif

#endif /* HARDWARE_CONFIG_TEMPLATE_H */
