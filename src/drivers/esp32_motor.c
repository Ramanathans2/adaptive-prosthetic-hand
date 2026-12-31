/** @file esp32_motor.c - L293D motors (direct GPIO or through a PCA9685) and servo */
#include "drivers/esp32_internal.h"
#ifdef ESP_PLATFORM
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_rom_sys.h"

static esp32_motor_pins_t s_pins[HAL_MOTOR_CHANNEL_COUNT] = { { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 } };
static uint8_t s_pca_address;                   /* 0 = direct GPIO wiring */
static i2c_master_dev_handle_t s_pca;
static motor_direction_t s_dir[HAL_MOTOR_CHANNEL_COUNT];
static uint8_t s_duty[HAL_MOTOR_CHANNEL_COUNT];
static bool s_ready[HAL_MOTOR_CHANNEL_COUNT], s_timer_ready;
static uint32_t s_full = 255;

void esp32_motor_configure_gpio(const esp32_motor_pins_t pins[HAL_MOTOR_CHANNEL_COUNT]) {
    for (int i = 0; i < HAL_MOTOR_CHANNEL_COUNT; i++) s_pins[i] = pins[i];
    s_pca_address = 0;
}
void esp32_motor_configure_pca9685(uint8_t i2c_address) { s_pca_address = i2c_address; }

static hal_status_t pca_write(uint8_t reg, uint8_t value) {
    uint8_t b[2] = { reg, value };
    return i2c_master_transmit(s_pca, b, 2, 5) == ESP_OK ? HAL_OK : HAL_ERR_IO;
}

static hal_status_t pca_start(uint32_t freq) {
    if (s_pca) return HAL_OK;
    if (freq < 24 || freq > 1526) return HAL_ERR_OUT_OF_RANGE;  /* chip limits */
    hal_status_t res = esp32_i2c_add_device(s_pca_address, &s_pca);
    if (res != HAL_OK) return res;
    uint8_t off[5] = { 0xFA, 0, 0, 0, 0x10 };                   /* ALL outputs fully off first */
    if (i2c_master_transmit(s_pca, off, 5, 5) != ESP_OK || pca_write(0x00, 0x30) != HAL_OK ||   /* sleep, auto-increment */
        pca_write(0xFE, (uint8_t)((25000000u + 2048u * freq) / (4096u * freq) - 1u)) != HAL_OK ||
        pca_write(0x01, 0x04) != HAL_OK || pca_write(0x00, 0x20) != HAL_OK) {
        i2c_master_bus_rm_device(s_pca); s_pca = NULL; return HAL_ERR_IO;
    }
    esp_rom_delay_us(500);
    return HAL_OK;
}

/* Write IN1, IN2, EN of one motor in a single I2C transfer, so they change together. */
static hal_status_t pca_output(uint8_t ch, bool in1, bool in2, uint32_t duty) {
    uint32_t level[3] = { in1 ? s_full : 0u, in2 ? s_full : 0u, duty };
    uint8_t b[13] = { (uint8_t)(0x06 + 12 * ch) };
    for (int i = 0; i < 3; i++) {
        uint32_t off = level[i] * 4096u / s_full;
        uint8_t *r = &b[1 + 4 * i];
        if (level[i] == 0) r[3] = 0x10;                         /* fully off */
        else if (off >= 4096u) r[1] = 0x10;                     /* fully on  */
        else { r[2] = (uint8_t)off; r[3] = (uint8_t)(off >> 8); }
    }
    return i2c_master_transmit(s_pca, b, sizeof b, 5) == ESP_OK ? HAL_OK : HAL_ERR_IO;
}

static hal_status_t ledc_set(ledc_channel_t ch, uint32_t duty) {
    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty) != ESP_OK) return HAL_ERR_IO;
    return esp32_status(ledc_update_duty(LEDC_LOW_SPEED_MODE, ch));
}

static hal_status_t apply(uint8_t ch) {
    if (!s_ready[ch]) return HAL_ERR_NOT_INITIALIZED;
    motor_direction_t d = s_dir[ch];
    bool in1 = d == MOTOR_DIR_FORWARD || d == MOTOR_DIR_BRAKE, in2 = d == MOTOR_DIR_REVERSE || d == MOTOR_DIR_BRAKE;
    uint32_t duty = d == MOTOR_DIR_COAST ? 0u : d == MOTOR_DIR_BRAKE ? s_full : s_duty[ch];
    if (s_pca_address) return pca_output(ch, in1, in2, duty);
    const esp32_motor_pins_t *p = &s_pins[ch];
    if (gpio_get_level((gpio_num_t)p->in1) != in1 || gpio_get_level((gpio_num_t)p->in2) != in2) {
        ledc_set((ledc_channel_t)ch, 0);                        /* never switch direction under power */
        gpio_set_level((gpio_num_t)p->in1, in1);
        gpio_set_level((gpio_num_t)p->in2, in2);
    }
    return ledc_set((ledc_channel_t)ch, duty >= s_full ? s_full + 1u : duty); /* 2^bits = always on */
}

static hal_status_t motor_init(uint8_t ch, const motor_channel_config_t *c) {
    s_full = (1u << c->pwm_resolution_bits) - 1u;
    s_dir[ch] = MOTOR_DIR_COAST;
    s_duty[ch] = 0;
    if (s_pca_address) {
        hal_status_t res = pca_start(c->pwm_frequency_hz);
        if (res != HAL_OK) return res;
        s_ready[ch] = true;
        return apply(ch);
    }
    const esp32_motor_pins_t *p = &s_pins[ch];
    if (p->in1 < 0 || p->in2 < 0 || p->en < 0) return HAL_ERR_NOT_INITIALIZED;
    gpio_config_t g = { .pin_bit_mask = (1ULL << p->in1) | (1ULL << p->in2), .mode = GPIO_MODE_INPUT_OUTPUT };
    if (gpio_set_level((gpio_num_t)p->in1, 0) != ESP_OK || gpio_set_level((gpio_num_t)p->in2, 0) != ESP_OK || gpio_config(&g) != ESP_OK) return HAL_ERR_IO;
    if (!s_timer_ready) {
        ledc_timer_config_t t = { .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = (ledc_timer_bit_t)c->pwm_resolution_bits,
                                  .timer_num = LEDC_TIMER_0, .freq_hz = c->pwm_frequency_hz, .clk_cfg = LEDC_AUTO_CLK };
        if (ledc_timer_config(&t) != ESP_OK) return HAL_ERR_IO;
        s_timer_ready = true;
    }
    ledc_channel_config_t l = { .gpio_num = p->en, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = (ledc_channel_t)ch, .timer_sel = LEDC_TIMER_0, .duty = 0 };
    if (ledc_channel_config(&l) != ESP_OK) return HAL_ERR_IO;
    s_ready[ch] = true;
    return HAL_OK;
}

static hal_status_t motor_direction(uint8_t ch, motor_direction_t d) { s_dir[ch] = d; return apply(ch); }
static hal_status_t motor_pwm(uint8_t ch, uint8_t duty) { s_duty[ch] = duty; return apply(ch); }
static hal_status_t motor_speed(uint8_t ch, motor_direction_t d, uint8_t duty) { s_dir[ch] = d; s_duty[ch] = duty; return apply(ch); }
static hal_status_t motor_stop(uint8_t ch, bool brake) { return motor_speed(ch, brake ? MOTOR_DIR_BRAKE : MOTOR_DIR_COAST, 0); }
static hal_status_t motor_stop_all(bool brake) {
    hal_status_t res = HAL_OK;
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++)
        if (s_ready[ch] && motor_stop(ch, brake) != HAL_OK) res = HAL_ERR_IO;   /* keep going: stop the others */
    return res;
}
static hal_status_t motor_status(uint8_t ch, motor_status_t *out) {  /* no current sensor: stall is found with the encoder */
    bool on = (s_dir[ch] == MOTOR_DIR_FORWARD || s_dir[ch] == MOTOR_DIR_REVERSE) && s_duty[ch] > 0;
    *out = on ? MOTOR_STATUS_RUNNING : MOTOR_STATUS_IDLE;
    return HAL_OK;
}
static hal_status_t motor_deinit(uint8_t ch) { hal_status_t res = motor_stop(ch, false); s_ready[ch] = false; return res; }

const hal_motor_interface_t *esp32_motor_get_interface(void) {
    static const hal_motor_interface_t I = { motor_init, motor_direction, motor_pwm, motor_speed, motor_stop, motor_stop_all, motor_status, motor_deinit };
    return &I;
}

/* ---- servo: LEDC channel 5, timer 1, 14 bit ---- */
static int s_servo_pin = -1;
static servo_config_t s_servo;
static float s_angle;
void esp32_servo_configure(int pwm_pin) { s_servo_pin = pwm_pin; }
static hal_status_t servo_pulse(uint16_t us) {
    return ledc_set(LEDC_CHANNEL_5, (uint32_t)((uint64_t)us * 16384u * s_servo.pwm_frequency_hz / 1000000u));
}
static hal_status_t servo_init(const servo_config_t *c) {   /* no pulse until the first command: the servo does not jump */
    if (s_servo_pin < 0) return HAL_ERR_NOT_INITIALIZED;
    s_servo = *c;
    s_angle = 0.5f * (c->min_angle_deg + c->max_angle_deg);
    ledc_timer_config_t t = { .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_14_BIT, .timer_num = LEDC_TIMER_1, .freq_hz = c->pwm_frequency_hz, .clk_cfg = LEDC_AUTO_CLK };
    ledc_channel_config_t l = { .gpio_num = s_servo_pin, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_5, .timer_sel = LEDC_TIMER_1, .duty = 0 };
    if (ledc_timer_config(&t) != ESP_OK) return HAL_ERR_IO;
    return esp32_status(ledc_channel_config(&l));
}
static hal_status_t servo_set(float deg) {
    s_angle = deg;
    return servo_pulse((uint16_t)((float)s_servo.min_pulse_us + deg / 180.0f * (float)(s_servo.max_pulse_us - s_servo.min_pulse_us)));
}
static hal_status_t servo_get(float *out) { *out = s_angle; return HAL_OK; }    /* last command; the MG90S has no feedback */
static hal_status_t servo_deinit(void) { return ledc_set(LEDC_CHANNEL_5, 0); }
const hal_servo_interface_t *esp32_servo_get_interface(void) {
    static const hal_servo_interface_t I = { servo_init, servo_set, servo_get, servo_pulse, servo_deinit };
    return &I;
}
#endif
