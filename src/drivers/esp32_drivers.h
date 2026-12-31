/**
 * @file  esp32_drivers.h
 * @brief Real hardware drivers for the hand, written with native ESP-IDF APIs.
 *
 * Usage: call esp32_x_configure() with your pins, register the interface with the
 * matching hal_x_register_driver(), then use the normal hal_x_* functions.
 * A pin of -1 means "not connected"; starting such a part returns
 * HAL_ERR_NOT_INITIALIZED, so nothing is ever driven on a guessed pin.
 *
 * STATUS: compiled and linked for ESP32-C6 and ESP32. NOT YET RUN ON HARDWARE.
 * On a PC these files compile to nothing.
 */
#ifndef ESP32_DRIVERS_H
#define ESP32_DRIVERS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_adc_direct.h"
#include "hal/hal_ads1115.h"
#include "hal/hal_camera.h"
#include "hal/hal_comm.h"
#include "hal/hal_emg.h"
#include "hal/hal_encoder.h"
#include "hal/hal_motor.h"
#include "hal/hal_safety.h"
#include "hal/hal_servo.h"

/* I2C bus shared by the ADS1115 and the optional PCA9685. */
void esp32_i2c_configure(int sda_pin, int scl_pin, uint32_t clock_hz);
const hal_ads1115_interface_t *esp32_ads1115_get_interface(void);

/* On-chip ADC (ADC1 pins only). */
void esp32_emg_configure(int adc_pin);
const hal_emg_interface_t *esp32_emg_get_interface(void);
void esp32_adc_direct_configure(int adc_pin);
const hal_adc_direct_interface_t *esp32_adc_direct_get_interface(void);
/** Read any ADC1 pin in millivolts (battery divider). HAL_ERR_NOT_INITIALIZED for pin -1. */
hal_status_t esp32_adc_read_mv(int adc_pin, float *out_mv);

/* Motors: choose ONE of the two wirings before hal_motor_init(). */
typedef struct { int in1, in2, en; } esp32_motor_pins_t;
/** L293D driven directly: 3 GPIOs per finger. */
void esp32_motor_configure_gpio(const esp32_motor_pins_t pins[HAL_MOTOR_CHANNEL_COUNT]);
/** L293D driven by a PCA9685 on the I2C bus: outputs 3n, 3n+1, 3n+2 = IN1, IN2, EN of finger n. */
void esp32_motor_configure_pca9685(uint8_t i2c_address);
const hal_motor_interface_t *esp32_motor_get_interface(void);

typedef struct { int a, b; } esp32_encoder_pins_t;
void esp32_encoder_configure(const esp32_encoder_pins_t pins[HAL_ENCODER_CHANNEL_COUNT]);
const hal_encoder_interface_t *esp32_encoder_get_interface(void);

void esp32_servo_configure(int pwm_pin);
const hal_servo_interface_t *esp32_servo_get_interface(void);

void esp32_comm_configure(int tx_pin, int rx_pin);
const hal_comm_interface_t *esp32_comm_get_interface(void);

/** Normally closed switch between the pin and GND; -1 = software stop only. */
void esp32_safety_configure(int estop_pin);
const hal_safety_interface_t *esp32_safety_get_interface(void);

/** OV2640 with the AI-Thinker pin map. Only on the ESP32 (ESP32-CAM); NULL elsewhere. */
const hal_camera_interface_t *esp32_camera_get_interface(void);

#ifdef __cplusplus
}
#endif
#endif
