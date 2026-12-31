/**
 * @file hardware_config.h
 * @brief THE ONE FILE TO EDIT when the hardware is ready.
 *
 * 1. Leave CONF_SIMULATION_MODE at 1 and upload: the program runs a virtual hand.
 *    No pin is used, so this is safe on a bare board.
 * 2. Enter the confirmed pins below. -1 means "not connected": that part is simply
 *    switched off, so the hand can be connected and tested step by step.
 * 3. Set CONF_SIMULATION_MODE to 0 and upload again.
 *
 * Values marked TODO are starting values or unknown. They must come from the real
 * circuit, a datasheet or a measurement. See docs/HANDOVER_GUIDE.md.
 */

#ifndef HARDWARE_CONFIG_H
#define HARDWARE_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/** 1 = virtual hand, no pins used. 0 = real hardware. */
#ifndef CONF_SIMULATION_MODE
#define CONF_SIMULATION_MODE                1
#endif

/* ============================================================================
 * 2. NPG LITE EMG SENSOR ACQUISITION INTERFACE
 * ============================================================================ */
/** @brief EMG Analog Input Pin on NPG Lite (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_EMG_INPUT_PIN                  /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief EMG Sampling Frequency in Hertz */
#define CONF_EMG_SAMPLING_FREQ_HZ           1000
/** @brief EMG Signal Conditioning Type: 0 = Raw Differential, 1 = Pre-conditioned Envelope */
#define CONF_EMG_SIGNAL_TYPE                /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 0
/** @brief Powerline interference notch filter frequency in Hz (50 or 60 Hz) */
#define CONF_EMG_NOTCH_FREQ_HZ              50

/* ============================================================================
 * 3. 5-CHANNEL FSR SENSOR HARDWARE CONFIGURATION
 * ============================================================================ */

/* --- 3A. ADS1115 I2C Configuration (Reads 4 FSR Channels) --- */
/** @brief ADS1115 7-bit I2C Slave Address (Default: 0x48 when ADDR connected to GND) */
#define CONF_ADS1115_I2C_ADDR               0x48
/** @brief NPG Lite I2C SDA Pin (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED; Provisional: GPIO23) */
#define CONF_ADS1115_I2C_SDA_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief NPG Lite I2C SCL Pin (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED; Provisional: GPIO22) */
#define CONF_ADS1115_I2C_SCL_PIN            /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief ADS1115 I2C Bus Clock Speed in Hz */
#define CONF_ADS1115_I2C_FREQ_HZ            400000

/* --- 3B. Fifth FSR Direct ADC Input on NPG Lite --- */
/** @brief NPG Lite Dedicated ADC Input Pin for 5th FSR (Pinky) */
#define CONF_FSR_PIN_PINKY_DIRECT_ADC       /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* ============================================================================
 * 4. 5-CHANNEL MOTOR DRIVER (3x L293D ICs) & PWM CONFIGURATION
 * ============================================================================ */

/** @brief Motor PWM Carrier Frequency in Hz (typically 20 kHz for ultrasonic/silent operation) */
#define CONF_MOTOR_PWM_FREQ_HZ              20000
/** @brief 1 = motors through a PCA9685 board on the ADS1115's I2C bus (saves 15 GPIOs):
 *  outputs 0,1,2 = thumb IN1,IN2,EN; 3,4,5 = index; ... 12,13,14 = pinky. PWM is then 1000 Hz.
 *  0 = every L293D input has its own GPIO, listed below. */
#ifndef CONF_MOTOR_USE_PCA9685
#define CONF_MOTOR_USE_PCA9685              0
#endif
#define CONF_PCA9685_I2C_ADDR               0x40
#define CONF_PCA9685_FINGERS                5     /* connected fingers, counted from the thumb */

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

/** @brief N20 Motor Encoder Counts Per Revolution (CPR) (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_ENCODER_CPR                    /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 12
/** @brief Gearbox Reduction Ratio (e.g. 100:1, 150:1, 298:1) */
#define CONF_MOTOR_GEAR_RATIO               /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 150
/** @brief Encoder ticks from fully open to fully closed. Measure with diag_encoder_tracking. */
#define CONF_FINGER_TRAVEL_TICKS            /* TODO: MEASURE */ 900
/** @brief Longest movement of one finger; also the run time of fingers without encoder. */
#define CONF_FINGER_TIMEOUT_MS              /* TODO: MEASURE */ 3000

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
/** @brief Servo PWM Signal Pin (TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED) */
#define CONF_SERVO_PWM_PIN                  /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Pulse width in microseconds for 0 degrees (calibrated safe lower limit) */
#define CONF_SERVO_MIN_PULSE_US             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 500
/** @brief Pulse width in microseconds for 180 degrees (calibrated safe upper limit) */
#define CONF_SERVO_MAX_PULSE_US             /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 2500

/* ============================================================================
 * 7. INTER-BOARD SERIAL COMMUNICATION (ESP32-CAM <-> NPG LITE)
 * ============================================================================ */
/** @brief NPG Lite RX Pin (Provisional candidate: GPIO17) */
#define CONF_COMM_NPG_RX_PIN                /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief NPG Lite TX Pin (Provisional candidate: GPIO16) */
#define CONF_COMM_NPG_TX_PIN                /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1

/* ============================================================================
 * 8. SENSOR CALIBRATION VALUES & SAFETY THRESHOLDS
 * ============================================================================ */
/** @brief Smallest EMG rise above rest that counts as a contraction, in mV */
#define CONF_EMG_MIN_RISE_MV                /* TODO: TUNE WITH REAL SIGNALS */ 20.0f

/** @brief FSR calibration: voltage without load, and voltage at a known force */
#define CONF_FSR_NO_LOAD_MV                 /* TODO: MEASURE */ 50.0f
#define CONF_FSR_RATED_MV                   /* TODO: MEASURE */ 3100.0f
#define CONF_FSR_RATED_FORCE_N              /* TODO: MEASURE */ 30.0f
/** @brief The hand stops when any finger presses harder than this */
#define CONF_MAX_GRIP_FORCE_N               /* TODO: CONFIRM */ 20.0f

/* ============================================================================
 * 9. EMERGENCY MOTOR STOP & POWER SUPERVISION
 * ============================================================================ */
/** @brief Dedicated Emergency Stop Physical Pin on NPG Lite (-1 if software-only) */
#define CONF_ESTOP_PIN                      /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Battery Voltage Sensing ADC Pin on NPG Lite (-1 if unmonitored) */
#define CONF_BATTERY_MONITOR_ADC_PIN        /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ -1
/** @brief Battery voltage divided by the voltage at that pin (resistor divider ratio) */
#define CONF_BATTERY_DIVIDER_RATIO          /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 5.0f
/** @brief Battery Low-Voltage Cutoff in millivolts (e.g. 3S cutoff ~9600 mV) */
#define CONF_BATTERY_LOW_VOLTAGE_MV         /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */ 9600

#ifdef __cplusplus
}
#endif

#endif /* HARDWARE_CONFIG_H */
