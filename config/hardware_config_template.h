/**
 * @file hardware_config_template.h
 * @brief Editable Hardware Configuration Template for Adaptive Prosthetic Hand
 * 
 * ==============================================================================
 * IMPORTANT NOTICE FOR ELECTRONICS / HARDWARE TEAM:
 * ==============================================================================
 * This header is a configurable template. The software development team does NOT
 * have access to the physical circuit design or assembled hardware.
 * 
 * DO NOT modify core software algorithms when assigning physical pins.
 * Instead, copy this file to 'hardware_config.h' and fill in your confirmed
 * GPIO assignments, ADC channels, timer allocations, and electrical thresholds.
 * 
 * All values below are placeholder defaults for compilation and simulation.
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
 * 1. TARGET MICROCONTROLLER IDENTIFIERS
 * ============================================================================ */
#define TARGET_MCU_ESP32_C6   1
#define TARGET_MCU_ESP32_CAM  2

/* ============================================================================
 * 2. EMG SENSOR HARDWARE CONFIGURATION (ESP32-C6)
 * ============================================================================ */
/** @brief GPIO pin assigned to the analog EMG sensor output */
#define CONF_EMG_ADC_PIN                    0   /* PLACEHOLDER: Assign confirmed ADC pin */
/** @brief ADC Resolution in bits (typically 12-bit = 4096 counts on ESP32-C6) */
#define CONF_EMG_ADC_RESOLUTION_BITS        12
/** @brief Full scale reference voltage in millivolts */
#define CONF_EMG_ADC_VREF_MV                3300
/** @brief Sampling frequency in Hertz for EMG signal processing */
#define CONF_EMG_SAMPLING_FREQ_HZ           1000
/** @brief Mains interference notch frequency (50 Hz or 60 Hz) */
#define CONF_EMG_NOTCH_FREQ_HZ              50
/** @brief Muscle activation bandpass low cutoff in Hertz */
#define CONF_EMG_BANDPASS_LOW_HZ            20
/** @brief Muscle activation bandpass high cutoff in Hertz */
#define CONF_EMG_BANDPASS_HIGH_HZ           450

/* ============================================================================
 * 3. 5-CHANNEL FSR SENSOR HARDWARE CONFIGURATION (ESP32-C6)
 * ============================================================================ */
#define CONF_FSR_CHANNEL_COUNT              5
#define CONF_FSR_INDEX_THUMB                0
#define CONF_FSR_INDEX_INDEX                1
#define CONF_FSR_INDEX_MIDDLE               2
#define CONF_FSR_INDEX_RING                 3
#define CONF_FSR_INDEX_PINKY                4

/** @brief GPIO pins for FSR analog sensing */
#define CONF_FSR_PIN_THUMB                  1   /* PLACEHOLDER: Confirm with electronics team */
#define CONF_FSR_PIN_INDEX                  2   /* PLACEHOLDER */
#define CONF_FSR_PIN_MIDDLE                 3   /* PLACEHOLDER */
#define CONF_FSR_PIN_RING                   4   /* PLACEHOLDER */
#define CONF_FSR_PIN_PINKY                  5   /* PLACEHOLDER */

/** @brief FSR Sampling Rate in Hertz */
#define CONF_FSR_SAMPLING_FREQ_HZ           200
/** @brief Default pull-down / voltage divider reference resistance in Ohms */
#define CONF_FSR_DIVIDER_RESISTOR_OHM       10000

/* ============================================================================
 * 4. 5-MOTOR DIRECTION & PWM CONFIGURATION (ESP32-C6)
 * ============================================================================ */
#define CONF_MOTOR_COUNT                    5
#define CONF_MOTOR_INDEX_THUMB              0
#define CONF_MOTOR_INDEX_INDEX              1
#define CONF_MOTOR_INDEX_MIDDLE             2
#define CONF_MOTOR_INDEX_RING               3
#define CONF_MOTOR_INDEX_PINKY              4

/** @brief Motor Driver H-Bridge Direction Pins (IN1 / IN2) */
#define CONF_MOTOR_0_DIR_A_PIN              6   /* PLACEHOLDER */
#define CONF_MOTOR_0_DIR_B_PIN              7   /* PLACEHOLDER */
#define CONF_MOTOR_0_PWM_PIN                8   /* PLACEHOLDER */

#define CONF_MOTOR_1_DIR_A_PIN              9   /* PLACEHOLDER */
#define CONF_MOTOR_1_DIR_B_PIN              10  /* PLACEHOLDER */
#define CONF_MOTOR_1_PWM_PIN                11  /* PLACEHOLDER */

#define CONF_MOTOR_2_DIR_A_PIN              12  /* PLACEHOLDER */
#define CONF_MOTOR_2_DIR_B_PIN              13  /* PLACEHOLDER */
#define CONF_MOTOR_2_PWM_PIN                14  /* PLACEHOLDER */

#define CONF_MOTOR_3_DIR_A_PIN              15  /* PLACEHOLDER */
#define CONF_MOTOR_3_DIR_B_PIN              16  /* PLACEHOLDER */
#define CONF_MOTOR_3_PWM_PIN                17  /* PLACEHOLDER */

#define CONF_MOTOR_4_DIR_A_PIN              18  /* PLACEHOLDER */
#define CONF_MOTOR_4_DIR_B_PIN              19  /* PLACEHOLDER */
#define CONF_MOTOR_4_PWM_PIN                20  /* PLACEHOLDER */

/** @brief Motor PWM Frequency in Hertz (typically 20 kHz for silent operation) */
#define CONF_MOTOR_PWM_FREQ_HZ              20000
/** @brief Motor PWM Resolution in bits (typically 8 to 10 bits) */
#define CONF_MOTOR_PWM_RESOLUTION_BITS      8

/* ============================================================================
 * 5. 5-CHANNEL ENCODER INPUT CONFIGURATION (ESP32-C6)
 * ============================================================================ */
#define CONF_ENCODER_COUNT                  5

#define CONF_ENCODER_0_A_PIN                21  /* PLACEHOLDER */
#define CONF_ENCODER_0_B_PIN                22  /* PLACEHOLDER */

#define CONF_ENCODER_1_A_PIN                23  /* PLACEHOLDER */
#define CONF_ENCODER_1_B_PIN                24  /* PLACEHOLDER */

#define CONF_ENCODER_2_A_PIN                25  /* PLACEHOLDER */
#define CONF_ENCODER_2_B_PIN                26  /* PLACEHOLDER */

#define CONF_ENCODER_3_A_PIN                27  /* PLACEHOLDER */
#define CONF_ENCODER_3_B_PIN                28  /* PLACEHOLDER */

#define CONF_ENCODER_4_A_PIN                29  /* PLACEHOLDER */
#define CONF_ENCODER_4_B_PIN                30  /* PLACEHOLDER */

/** @brief Encoder ticks per full finger extension/flexion stroke */
#define CONF_ENCODER_DEFAULT_MAX_STROKE_TICKS 1000

/* ============================================================================
 * 6. AUXILIARY SERVO CONFIGURATION (ESP32-C6)
 * ============================================================================ */
#define CONF_SERVO_PIN                      31  /* PLACEHOLDER */
#define CONF_SERVO_PWM_FREQ_HZ              50
#define CONF_SERVO_MIN_PULSE_US             500
#define CONF_SERVO_MAX_PULSE_US             2500

/* ============================================================================
 * 7. INTER-BOARD SERIAL COMMUNICATION (ESP32-C6 <-> ESP32-CAM)
 * ============================================================================ */
#define CONF_COMM_UART_NUM                  1
#define CONF_COMM_C6_TX_PIN                 32  /* PLACEHOLDER */
#define CONF_COMM_C6_RX_PIN                 33  /* PLACEHOLDER */
#define CONF_COMM_BAUD_RATE                 115200
#define CONF_COMM_TIMEOUT_MS                100

/* ============================================================================
 * 8. EMERGENCY MOTOR STOP & SAFETY HARDWARE (ESP32-C6)
 * ============================================================================ */
/** @brief Dedicated hardware E-Stop input pin (active low / pull-up recommended) */
#define CONF_ESTOP_PIN                      34  /* PLACEHOLDER */
/** @brief Emergency motor driver power cut enable pin (active low to disable) */
#define CONF_MOTOR_POWER_ENABLE_PIN         35  /* PLACEHOLDER */

/* ============================================================================
 * 9. ESP32-CAM CAMERA PIN CONFIGURATION (ESP32-CAM NODE)
 * ============================================================================ */
/* Standard AI-Thinker ESP32-CAM pin assignments - to be confirmed */
#define CONF_CAM_PIN_PWDN                   32
#define CONF_CAM_PIN_RESET                  -1
#define CONF_CAM_PIN_XCLK                   0
#define CONF_CAM_PIN_SIOD                   26
#define CONF_CAM_PIN_SIOC                   27
#define CONF_CAM_PIN_D7                     35
#define CONF_CAM_PIN_D6                     34
#define CONF_CAM_PIN_D5                     39
#define CONF_CAM_PIN_D4                     36
#define CONF_CAM_PIN_D3                     21
#define CONF_CAM_PIN_D2                     19
#define CONF_CAM_PIN_D1                     18
#define CONF_CAM_PIN_D0                     5
#define CONF_CAM_PIN_VSYNC                  25
#define CONF_CAM_PIN_HREF                   23
#define CONF_CAM_PIN_PCLK                   22

#ifdef __cplusplus
}
#endif

#endif /* HARDWARE_CONFIG_TEMPLATE_H */
