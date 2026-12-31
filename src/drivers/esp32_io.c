/** @file esp32_io.c - encoders, emergency switch and board-to-board UART */
#include "drivers/esp32_internal.h"
#ifdef ESP_PLATFORM
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

static hal_status_t isr_service(void) {
    esp_err_t e = gpio_install_isr_service(0);
    return e == ESP_OK || e == ESP_ERR_INVALID_STATE ? HAL_OK : HAL_ERR_IO;   /* already installed is fine */
}

/* ---- encoders: every edge of A and B is counted (4 ticks per pulse) ---- */
typedef struct { int a, b; volatile int32_t ticks; volatile uint8_t last; bool invert; int32_t mark; int64_t mark_us; float speed; } enc_t;
static enc_t s_enc[HAL_ENCODER_CHANNEL_COUNT] = { { .a = -1 }, { .a = -1 }, { .a = -1 }, { .a = -1 }, { .a = -1 } };
static portMUX_TYPE s_enc_lock = portMUX_INITIALIZER_UNLOCKED;
static const DRAM_ATTR int8_t STEP[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };

void esp32_encoder_configure(const esp32_encoder_pins_t pins[HAL_ENCODER_CHANNEL_COUNT]) {
    for (int i = 0; i < HAL_ENCODER_CHANNEL_COUNT; i++) { s_enc[i].a = pins[i].a; s_enc[i].b = pins[i].b; }
}

static void IRAM_ATTR enc_isr(void *arg) {
    enc_t *e = arg;
    portENTER_CRITICAL_ISR(&s_enc_lock);
    uint8_t now = (uint8_t)((gpio_get_level((gpio_num_t)e->a) << 1) | gpio_get_level((gpio_num_t)e->b));
    int8_t d = STEP[(e->last << 2) | now];
    e->last = now;
    e->ticks = e->ticks + (e->invert ? -d : d);
    portEXIT_CRITICAL_ISR(&s_enc_lock);
}

static hal_status_t enc_reset(uint8_t ch) {
    portENTER_CRITICAL(&s_enc_lock);
    s_enc[ch].ticks = 0; s_enc[ch].mark = 0; s_enc[ch].speed = 0.0f;
    portEXIT_CRITICAL(&s_enc_lock);
    return HAL_OK;
}
static hal_status_t enc_init(uint8_t ch, const encoder_config_t *c) {
    enc_t *e = &s_enc[ch];
    if (e->a < 0 || e->b < 0) return HAL_ERR_NOT_INITIALIZED;
    gpio_config_t g = { .pin_bit_mask = (1ULL << e->a) | (1ULL << e->b), .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_ANYEDGE };
    if (gpio_config(&g) != ESP_OK || isr_service() != HAL_OK) return HAL_ERR_IO;
    e->invert = c->invert_direction;
    e->last = (uint8_t)((gpio_get_level((gpio_num_t)e->a) << 1) | gpio_get_level((gpio_num_t)e->b));
    e->mark_us = esp_timer_get_time();
    enc_reset(ch);
    if (gpio_isr_handler_add((gpio_num_t)e->a, enc_isr, e) != ESP_OK || gpio_isr_handler_add((gpio_num_t)e->b, enc_isr, e) != ESP_OK) return HAL_ERR_IO;
    return HAL_OK;
}
static hal_status_t enc_ticks(uint8_t ch, int32_t *out) { *out = s_enc[ch].ticks; return HAL_OK; }
static hal_status_t enc_velocity(uint8_t ch, float *out) {      /* average since the last call, at least 10 ms */
    enc_t *e = &s_enc[ch];
    int64_t now = esp_timer_get_time();
    if (now - e->mark_us >= 10000) {
        int32_t t = e->ticks;
        e->speed = (float)(t - e->mark) * 1e6f / (float)(now - e->mark_us);
        e->mark = t; e->mark_us = now;
    }
    *out = e->speed;
    return HAL_OK;
}
static hal_status_t enc_state(uint8_t ch, encoder_state_t *o) {
    enc_velocity(ch, &o->velocity_ticks_per_sec);
    o->total_ticks = s_enc[ch].ticks;
    o->direction = o->velocity_ticks_per_sec > 0.0f ? ENCODER_DIR_FORWARD : o->velocity_ticks_per_sec < 0.0f ? ENCODER_DIR_REVERSE : ENCODER_DIR_STOPPED;
    o->channel_a_state = (s_enc[ch].last & 2) != 0;
    o->channel_b_state = (s_enc[ch].last & 1) != 0;
    o->timestamp_us = (hal_timestamp_us_t)esp_timer_get_time();
    return HAL_OK;
}
static hal_status_t enc_reset_all(void) { for (uint8_t c = 0; c < HAL_ENCODER_CHANNEL_COUNT; c++) enc_reset(c); return HAL_OK; }
static hal_status_t enc_deinit(uint8_t ch) {
    gpio_isr_handler_remove((gpio_num_t)s_enc[ch].a);
    gpio_isr_handler_remove((gpio_num_t)s_enc[ch].b);
    return HAL_OK;
}
const hal_encoder_interface_t *esp32_encoder_get_interface(void) {
    static const hal_encoder_interface_t I = { enc_init, enc_state, enc_ticks, enc_velocity, enc_reset, enc_reset_all, enc_deinit };
    return &I;
}

/* ---- emergency stop: latched by the interrupt, released only by reset ---- */
static int s_estop_pin = -1;
static volatile bool s_estop = true;
static safety_status_t s_status = SAFETY_STATUS_ESTOP;
static fault_code_t s_fault = FAULT_HARDWARE_ESTOP;

void esp32_safety_configure(int estop_pin) { s_estop_pin = estop_pin; }
static bool switch_open(void) { return s_estop_pin >= 0 && gpio_get_level((gpio_num_t)s_estop_pin) != 0; }
static void IRAM_ATTR estop_isr(void *arg) { (void)arg; s_estop = true; }

static hal_status_t safe_trigger(fault_code_t reason) { s_estop = true; s_status = SAFETY_STATUS_ESTOP; s_fault = reason; return HAL_OK; }
static hal_status_t safe_reset(void) {
    if (switch_open()) return HAL_ERR_SAFETY_INTERLOCK;
    s_estop = false; s_status = SAFETY_STATUS_NORMAL; s_fault = FAULT_NONE;
    if (switch_open()) s_estop = true;                      /* pressed in this very moment */
    return HAL_OK;
}
static hal_status_t safe_init(void) {
    if (s_estop_pin >= 0) {
        gpio_config_t g = { .pin_bit_mask = 1ULL << s_estop_pin, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_POSEDGE };
        if (gpio_config(&g) != ESP_OK || isr_service() != HAL_OK || gpio_isr_handler_add((gpio_num_t)s_estop_pin, estop_isr, NULL) != ESP_OK) return HAL_ERR_IO;
    }
    if (safe_reset() != HAL_OK) safe_trigger(FAULT_HARDWARE_ESTOP);   /* start stopped if the switch is pressed */
    return HAL_OK;
}
static bool safe_active(void) {
    if (switch_open()) s_estop = true;
    if (s_estop && s_status != SAFETY_STATUS_ESTOP) safe_trigger(FAULT_HARDWARE_ESTOP);
    return s_estop;
}
static hal_status_t safe_report(fault_code_t code) {
    if (code == FAULT_NONE || safe_active()) return HAL_OK;           /* the first E-stop reason is kept */
    if (code == FAULT_HARDWARE_ESTOP || code == FAULT_OVERGRIP_LIMIT) return safe_trigger(code);
    s_status = SAFETY_STATUS_FAULT; s_fault = code;
    return HAL_OK;
}
static hal_status_t safe_clear(fault_code_t code) {
    if (safe_active()) return HAL_ERR_SAFETY_INTERLOCK;
    if (s_fault == code) { s_fault = FAULT_NONE; s_status = SAFETY_STATUS_NORMAL; }
    return HAL_OK;
}
static hal_status_t safe_status(safety_status_t *st, fault_code_t *f) { safe_active(); *st = s_status; *f = s_fault; return HAL_OK; }
static hal_status_t safe_request(void) { return HAL_OK; }             /* the supervisor brakes the motors itself */
static hal_status_t safe_deinit(void) {
    if (s_estop_pin >= 0) gpio_isr_handler_remove((gpio_num_t)s_estop_pin);
    return safe_trigger(FAULT_HARDWARE_ESTOP);
}
const hal_safety_interface_t *esp32_safety_get_interface(void) {
    static const hal_safety_interface_t I = { safe_init, safe_trigger, safe_reset, safe_active, safe_report, safe_clear, safe_status, safe_request, safe_deinit };
    return &I;
}

/* ---- UART1 to the camera board ---- */
static int s_tx = -1, s_rx = -1;
void esp32_comm_configure(int tx_pin, int rx_pin) { s_tx = tx_pin; s_rx = rx_pin; }
static hal_status_t comm_init(const comm_config_t *c) {
    if (s_rx < 0) return HAL_ERR_NOT_INITIALIZED;               /* TX is optional: the camera only sends */
    uart_config_t u = { .baud_rate = (int)c->baud_rate, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT };
    if (!uart_is_driver_installed(UART_NUM_1) && uart_driver_install(UART_NUM_1, (int)c->rx_buffer_size, (int)c->tx_buffer_size, 0, NULL, 0) != ESP_OK) return HAL_ERR_IO;
    if (uart_param_config(UART_NUM_1, &u) != ESP_OK) return HAL_ERR_IO;
    return esp32_status(uart_set_pin(UART_NUM_1, s_tx, s_rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}
static hal_status_t comm_send(const uint8_t *d, size_t n, size_t *written) {
    int w = uart_write_bytes(UART_NUM_1, d, n);
    if (w < 0) return HAL_ERR_IO;
    if (written) *written = (size_t)w;
    return HAL_OK;
}
static hal_status_t comm_read(uint8_t *b, size_t max, size_t *got, uint32_t timeout_ms) {
    int n = uart_read_bytes(UART_NUM_1, b, max, pdMS_TO_TICKS(timeout_ms));
    *got = n > 0 ? (size_t)n : 0;
    return n < 0 ? HAL_ERR_IO : n == 0 ? HAL_ERR_TIMEOUT : HAL_OK;
}
static hal_status_t comm_available(size_t *n) { return esp32_status(uart_get_buffered_data_len(UART_NUM_1, n)); }
static hal_status_t comm_flush(void) { return esp32_status(uart_flush_input(UART_NUM_1)); }
static hal_status_t comm_status(comm_status_t *s) { *s = uart_is_driver_installed(UART_NUM_1) ? COMM_STATUS_IDLE : COMM_STATUS_ERROR; return HAL_OK; }
static hal_status_t comm_deinit(void) { return esp32_status(uart_driver_delete(UART_NUM_1)); }
const hal_comm_interface_t *esp32_comm_get_interface(void) {
    static const hal_comm_interface_t I = { comm_init, comm_send, comm_read, comm_available, comm_flush, comm_status, comm_deinit };
    return &I;
}
#endif
