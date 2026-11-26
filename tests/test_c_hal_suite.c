/**
 * @file test_c_hal_suite.c
 * @brief Comprehensive C implementation unit test suite for MOD-01 and MOD-02
 * 
 * Directly tests the actual C source code in src/hal/, src/mock/, and src/config/.
 * Exercises all 10 HAL subsystems, mock drivers, error paths, and configuration validation.
 */

#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>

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

#include "mock/mock_emg.h"
#include "mock/mock_ads1115.h"
#include "mock/mock_adc_direct.h"
#include "mock/mock_motor.h"
#include "mock/mock_encoder.h"
#include "mock/mock_servo.h"
#include "mock/mock_camera.h"
#include "mock/mock_comm.h"
#include "mock/mock_safety.h"

#include "config/system_config.h"

static int s_tests_passed = 0;
static int s_tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { \
        s_tests_passed++; \
    } else { \
        s_tests_failed++; \
        printf("[FAIL] Line %d: %s\n", __LINE__, msg); \
    } \
} while (0)

static void test_system_config_c(void) {
    printf("[TEST] Central Hardware Configuration System (MOD-02)...\n");
    system_config_t cfg;
    hal_status_t res = system_config_get_default(&cfg);
    TEST_ASSERT(res == HAL_OK, "system_config_get_default failed");
    TEST_ASSERT(strcmp(cfg.board_identity.main_board_name, "NPG Lite ESP32-C6") == 0, "Main board name mismatch");
    TEST_ASSERT(strcmp(cfg.board_identity.vision_board_name, "ESP32-CAM") == 0, "Vision board name mismatch");
    TEST_ASSERT(cfg.emg.sampling_rate_hz == 1000, "EMG sample rate mismatch");
    TEST_ASSERT(cfg.ads1115.i2c_address == 0x48, "ADS1115 I2C address mismatch");

    res = system_config_validate(&cfg);
    TEST_ASSERT(res == HAL_OK, "Default system_config validation failed");

    /* Out of range tests */
    cfg.emg.sampling_rate_hz = 0;
    TEST_ASSERT(system_config_validate(&cfg) == HAL_ERR_OUT_OF_RANGE, "EMG 0Hz should fail");
    cfg.emg.sampling_rate_hz = 1000;

    cfg.ads1115.i2c_address = 0x50;
    TEST_ASSERT(system_config_validate(&cfg) == HAL_ERR_OUT_OF_RANGE, "Invalid I2C address should fail");
    cfg.ads1115.i2c_address = 0x48;

    cfg.motors[0].max_duty_percent = 105;
    TEST_ASSERT(system_config_validate(&cfg) == HAL_ERR_OUT_OF_RANGE, "Motor duty > 100% should fail");
    cfg.motors[0].max_duty_percent = 95;

    cfg.servo.min_angle_deg = 170.0f;
    cfg.servo.max_angle_deg = 20.0f;
    TEST_ASSERT(system_config_validate(&cfg) == HAL_ERR_OUT_OF_RANGE, "Inverted servo limits should fail");
}

static void test_emg_c(void) {
    printf("[TEST] EMG Interface & Mock Adapter (MOD-01 Subsystem A)...\n");
    TEST_ASSERT(hal_emg_register_driver(mock_emg_get_interface()) == HAL_OK, "Register EMG driver");
    
    emg_config_t cfg = {
        .mode = EMG_MODE_RAW_DIFFERENTIAL,
        .sampling_rate_hz = 1000,
        .adc_resolution_bits = 12,
        .reference_voltage_mv = 3300.0f
    };
    TEST_ASSERT(hal_emg_init(&cfg) == HAL_OK, "Init EMG");

    /* 1. Resting scenario */
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_RESTING);
    emg_sample_t s;
    TEST_ASSERT(hal_emg_read_sample(&s) == HAL_OK, "Read resting sample");
    TEST_ASSERT(s.status == EMG_STATUS_OK, "Resting status OK");
    TEST_ASSERT(s.voltage_mv >= 1630.0f && s.voltage_mv <= 1670.0f, "Resting voltage within baseline");

    /* 2. Contraction scenario */
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_CONTRACTION);
    TEST_ASSERT(hal_emg_read_sample(&s) == HAL_OK, "Read contraction sample");
    TEST_ASSERT(s.status == EMG_STATUS_OK, "Contraction status OK");

    /* 3. Interrupted (lead-off) scenario */
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_INTERRUPTED);
    TEST_ASSERT(hal_emg_read_sample(&s) == HAL_OK, "Read lead-off sample");
    TEST_ASSERT(s.status == EMG_STATUS_DISCONNECTED, "Status should be DISCONNECTED");
    TEST_ASSERT(s.voltage_mv == 0.0f, "Lead-off voltage should be 0V");

    /* 4. Rail saturated scenario */
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_SATURATED);
    TEST_ASSERT(hal_emg_read_sample(&s) == HAL_OK, "Read saturated sample");
    TEST_ASSERT(s.status == EMG_STATUS_NOISE_SATURATED, "Status should be NOISE_SATURATED");
    TEST_ASSERT(s.raw_counts == 4095, "Saturated count should be 4095");

    /* 5. Direct sample injection */
    mock_emg_inject_sample(2500, 2014.0f, EMG_STATUS_OK);
    TEST_ASSERT(hal_emg_read_sample(&s) == HAL_OK, "Read injected sample");
    TEST_ASSERT(s.raw_counts == 2500, "Injected count matches");

    TEST_ASSERT(hal_emg_deinit() == HAL_OK, "Deinit EMG");
}

static void test_ads1115_c(void) {
    printf("[TEST] ADS1115 Interface & Mock Adapter (MOD-01 Subsystem B)...\n");
    TEST_ASSERT(hal_ads1115_register_driver(mock_ads1115_get_interface()) == HAL_OK, "Register ADS1115 driver");

    ads1115_config_t cfg = {
        .i2c_address = 0x48,
        .i2c_clock_speed = 400000,
        .gain = ADS1115_FSR_2_048V,
        .rate = ADS1115_DR_128_SPS
    };
    TEST_ASSERT(hal_ads1115_init(&cfg) == HAL_OK, "Init ADS1115");

    /* Independent 4-channel read */
    mock_ads1115_set_channel_mv(0, 150.0f);
    mock_ads1115_set_channel_mv(1, 1200.0f);
    mock_ads1115_set_channel_mv(2, 800.0f);
    mock_ads1115_set_channel_mv(3, 450.0f);

    float mv = 0.0f;
    TEST_ASSERT(hal_ads1115_read_channel_mv(0, &mv) == HAL_OK && fabsf(mv - 150.0f) < 2.0f, "Ch 0 mV");
    TEST_ASSERT(hal_ads1115_read_channel_mv(1, &mv) == HAL_OK && fabsf(mv - 1200.0f) < 2.0f, "Ch 1 mV");
    TEST_ASSERT(hal_ads1115_read_channel_mv(2, &mv) == HAL_OK && fabsf(mv - 800.0f) < 2.0f, "Ch 2 mV");
    TEST_ASSERT(hal_ads1115_read_channel_mv(3, &mv) == HAL_OK && fabsf(mv - 450.0f) < 2.0f, "Ch 3 mV");

    /* Out of range channel */
    TEST_ASSERT(hal_ads1115_read_channel_mv(4, &mv) == HAL_ERR_INVALID_ARG, "Ch 4 must be rejected");

    /* I2C NACK error simulation */
    mock_ads1115_simulate_i2c_nack(true);
    TEST_ASSERT(hal_ads1115_read_channel_mv(0, &mv) == HAL_ERR_IO, "NACK simulation must return IO error");
    mock_ads1115_simulate_i2c_nack(false);

    TEST_ASSERT(hal_ads1115_deinit() == HAL_OK, "Deinit ADS1115");
}

static void test_adc_direct_c(void) {
    printf("[TEST] Direct ADC Interface & Mock Adapter (MOD-01 Subsystem C)...\n");
    TEST_ASSERT(hal_adc_direct_register_driver(mock_adc_direct_get_interface()) == HAL_OK, "Register Direct ADC");

    adc_direct_config_t cfg = {
        .resolution_bits = 12,
        .vref_mv = 3300.0f,
        .sampling_rate_hz = 200
    };
    TEST_ASSERT(hal_adc_direct_init(&cfg) == HAL_OK, "Init Direct ADC");

    mock_adc_direct_set_voltage_mv(1650.0f);
    float mv = 0.0f;
    TEST_ASSERT(hal_adc_direct_read_voltage_mv(&mv) == HAL_OK && fabsf(mv - 1650.0f) < 2.0f, "Read direct mV");

    mock_adc_direct_simulate_disconnect(true);
    TEST_ASSERT(hal_adc_direct_read_voltage_mv(&mv) == HAL_OK && mv == 0.0f, "Disconnected direct ADC is 0V");
    mock_adc_direct_simulate_disconnect(false);

    TEST_ASSERT(hal_adc_direct_deinit() == HAL_OK, "Deinit Direct ADC");
}

static void test_motor_c(void) {
    printf("[TEST] 5-Channel Motor Interface & Mock Adapter (MOD-01 Subsystem D)...\n");
    TEST_ASSERT(hal_motor_register_driver(mock_motor_get_interface()) == HAL_OK, "Register Motor driver");

    motor_channel_config_t cfg = {
        .pwm_frequency_hz = 20000,
        .pwm_resolution_bits = 8,
        .max_duty_percent = 95
    };
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        TEST_ASSERT(hal_motor_init(ch, &cfg) == HAL_OK, "Init motor channel");
    }

    /* Drive forward and reverse */
    TEST_ASSERT(hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 200) == HAL_OK, "Set speed FWD ch 0");
    TEST_ASSERT(hal_motor_set_speed(1, MOTOR_DIR_REVERSE, 150) == HAL_OK, "Set speed REV ch 1");

    motor_status_t status = MOTOR_STATUS_IDLE;
    hal_motor_get_status(0, &status);
    TEST_ASSERT(status == MOTOR_STATUS_RUNNING, "Ch 0 status RUNNING");

    /* Stall injection */
    mock_motor_inject_stall(0, true);
    hal_motor_get_status(0, &status);
    TEST_ASSERT(status == MOTOR_STATUS_STALL, "Ch 0 status STALL");
    mock_motor_inject_stall(0, false);

    /* Out of range channel */
    TEST_ASSERT(hal_motor_set_speed(5, MOTOR_DIR_FORWARD, 100) == HAL_ERR_INVALID_ARG, "Ch 5 must be rejected");

    /* Stop all */
    TEST_ASSERT(hal_motor_stop_all(true) == HAL_OK, "Stop all active brake");
    hal_motor_get_status(0, &status);
    TEST_ASSERT(status == MOTOR_STATUS_IDLE, "Ch 0 status IDLE after stop");
}

static void test_encoder_c(void) {
    printf("[TEST] 5-Channel Encoder Interface & Mock Adapter (MOD-01 Subsystem E)...\n");
    TEST_ASSERT(hal_encoder_register_driver(mock_encoder_get_interface()) == HAL_OK, "Register Encoder driver");

    encoder_config_t cfg = {
        .counts_per_revolution = 12,
        .gear_ratio = 150.0f,
        .invert_direction = false
    };
    for (uint8_t ch = 0; ch < HAL_ENCODER_CHANNEL_COUNT; ch++) {
        TEST_ASSERT(hal_encoder_init(ch, &cfg) == HAL_OK, "Init encoder channel");
    }

    mock_encoder_set_ticks(0, 300);
    mock_encoder_set_ticks(1, -150);

    int32_t ticks = 0;
    TEST_ASSERT(hal_encoder_get_ticks(0, &ticks) == HAL_OK && ticks == 300, "Ch 0 ticks 300");
    TEST_ASSERT(hal_encoder_get_ticks(1, &ticks) == HAL_OK && ticks == -150, "Ch 1 ticks -150");

    TEST_ASSERT(hal_encoder_get_ticks(5, &ticks) == HAL_ERR_INVALID_ARG, "Ch 5 must be rejected");

    hal_encoder_reset_count(0);
    hal_encoder_get_ticks(0, &ticks);
    TEST_ASSERT(ticks == 0, "Ch 0 reset ticks to 0");
}

static void test_servo_c(void) {
    printf("[TEST] MG90S Auxiliary Servo Interface (MOD-01 Subsystem F)...\n");
    TEST_ASSERT(hal_servo_register_driver(mock_servo_get_interface()) == HAL_OK, "Register Servo driver");

    servo_config_t cfg = {
        .min_angle_deg = 15.0f,
        .max_angle_deg = 165.0f,
        .min_pulse_us = 500,
        .max_pulse_us = 2500,
        .pwm_frequency_hz = 50
    };
    TEST_ASSERT(hal_servo_init(&cfg) == HAL_OK, "Init Servo");

    TEST_ASSERT(hal_servo_set_angle(90.0f) == HAL_OK, "Set angle 90 deg");
    float angle = 0.0f;
    hal_servo_get_angle(&angle);
    TEST_ASSERT(angle == 90.0f, "Get angle 90 deg");

    /* Out of limit checks */
    TEST_ASSERT(hal_servo_set_angle(5.0f) == HAL_ERR_OUT_OF_RANGE, "Angle < 15 must be rejected");
    TEST_ASSERT(hal_servo_set_angle(175.0f) == HAL_ERR_OUT_OF_RANGE, "Angle > 165 must be rejected");
    TEST_ASSERT(hal_servo_set_angle(NAN) == HAL_ERR_OUT_OF_RANGE, "NaN angle must be rejected");

    TEST_ASSERT(hal_servo_deinit() == HAL_OK, "Deinit Servo");
}

static void test_camera_c(void) {
    printf("[TEST] ESP32-CAM Camera Interface (MOD-01 Subsystem G)...\n");
    TEST_ASSERT(hal_camera_register_driver(mock_camera_get_interface()) == HAL_OK, "Register Camera driver");

    camera_config_t cfg = {
        .width = 96,
        .height = 96,
        .format = CAM_PIXFORMAT_GRAYSCALE,
        .frame_count = 2
    };
    TEST_ASSERT(hal_camera_init(&cfg) == HAL_OK, "Init Camera");

    camera_frame_t *frame = NULL;
    TEST_ASSERT(hal_camera_capture_frame(&frame) == HAL_OK, "Capture frame");
    TEST_ASSERT(frame != NULL && frame->width == 96 && frame->height == 96, "Frame dimensions 96x96");
    TEST_ASSERT(frame->length == 96 * 96, "Frame length 9216 bytes");

    /* Double capture without release must return BUSY */
    camera_frame_t *frame2 = NULL;
    TEST_ASSERT(hal_camera_capture_frame(&frame2) == HAL_ERR_BUSY, "Double capture must return BUSY");

    /* Releasing frame */
    TEST_ASSERT(hal_camera_release_frame(frame) == HAL_OK, "Release frame");

    /* Frame drop simulation */
    mock_camera_simulate_frame_drop(true);
    TEST_ASSERT(hal_camera_capture_frame(&frame) == HAL_ERR_TIMEOUT, "Simulated drop returns TIMEOUT");
    mock_camera_simulate_frame_drop(false);

    TEST_ASSERT(hal_camera_deinit() == HAL_OK, "Deinit Camera");
}

static void test_comm_c(void) {
    printf("[TEST] Inter-Board Communication Interface (MOD-01 Subsystem H)...\n");
    TEST_ASSERT(hal_comm_register_driver(mock_comm_get_interface()) == HAL_OK, "Register Comm driver");

    comm_config_t cfg = {
        .baud_rate = 115200,
        .rx_timeout_ms = 100,
        .rx_buffer_size = 512,
        .tx_buffer_size = 512
    };
    TEST_ASSERT(hal_comm_init(&cfg) == HAL_OK, "Init Comm");

    /* Full duplex loopback */
    uint8_t packet[8] = {0xAA, 0x55, 0x01, 0x04, 0xDE, 0xAD, 0xBE, 0xEF};
    mock_comm_inject_rx_bytes(packet, 8);

    uint8_t rx_buf[16] = {0};
    size_t bytes_read = 0;
    TEST_ASSERT(hal_comm_read_bytes(rx_buf, sizeof(rx_buf), &bytes_read, 100) == HAL_OK, "Read loopback bytes");
    TEST_ASSERT(bytes_read == 8 && memcmp(packet, rx_buf, 8) == 0, "Loopback payload verified");

    /* Timeout on empty buffer */
    TEST_ASSERT(hal_comm_read_bytes(rx_buf, sizeof(rx_buf), &bytes_read, 100) == HAL_ERR_TIMEOUT, "Empty buffer returns TIMEOUT");

    TEST_ASSERT(hal_comm_deinit() == HAL_OK, "Deinit Comm");
}

static void test_safety_c(void) {
    printf("[TEST] Safety & Fault Supervision Interface (MOD-01 Subsystem I)...\n");
    TEST_ASSERT(hal_safety_register_driver(mock_safety_get_interface()) == HAL_OK, "Register Safety driver");
    TEST_ASSERT(hal_safety_init() == HAL_OK, "Init Safety");

    TEST_ASSERT(!hal_safety_is_estop_active(), "E-stop initially inactive");

    /* Trigger E-stop */
    TEST_ASSERT(hal_safety_trigger_estop(FAULT_HARDWARE_ESTOP) == HAL_OK, "Trigger E-stop");
    TEST_ASSERT(hal_safety_is_estop_active(), "E-stop latched active");
    TEST_ASSERT(mock_safety_was_motor_stop_requested(), "Motor stop broadcast requested");

    safety_status_t status;
    fault_code_t fault;
    hal_safety_get_status(&status, &fault);
    TEST_ASSERT(status == SAFETY_STATUS_ESTOP && fault == FAULT_HARDWARE_ESTOP, "Status ESTOP with FAULT_HARDWARE_ESTOP");

    /* Reset E-stop */
    TEST_ASSERT(hal_safety_reset_estop() == HAL_OK, "Reset E-stop");
    TEST_ASSERT(!hal_safety_is_estop_active(), "E-stop inactive after reset");

    /* Non-critical fault */
    hal_safety_report_fault(FAULT_COMM_TIMEOUT);
    hal_safety_get_status(&status, &fault);
    TEST_ASSERT(status == SAFETY_STATUS_FAULT && fault == FAULT_COMM_TIMEOUT, "Non-critical fault latched");

    hal_safety_clear_fault(FAULT_COMM_TIMEOUT);
    hal_safety_get_status(&status, &fault);
    TEST_ASSERT(status == SAFETY_STATUS_NORMAL && fault == FAULT_NONE, "Status recovered to NORMAL");

    TEST_ASSERT(hal_safety_deinit() == HAL_OK, "Deinit Safety");
}

/* ======================================================================
 * EXTENDED COVERAGE (added in Phase 1 final verification)
 * Every check below calls the real C HAL dispatchers / mock drivers.
 * ====================================================================== */

#define EXPECT_EQ(expr, expected, msg) TEST_ASSERT((expr) == (expected), msg)
#define NEAR(a, b, tol) (fabsf((float)(a) - (float)(b)) <= (tol))

/* Must run first: every HAL dispatcher starts with no driver registered. */
static void test_pre_registration_c(void) {
    printf("[TEST] Unregistered / uninitialised HAL behaviour...\n");
    emg_config_t emg_cfg = { EMG_MODE_RAW_DIFFERENTIAL, 1000, 12, 3300.0f };
    ads1115_config_t ads_cfg = { 0x48, 400000, ADS1115_FSR_2_048V, ADS1115_DR_128_SPS };
    adc_direct_config_t adc_cfg = { 12, 3300.0f, 200 };
    motor_channel_config_t mot_cfg = { 20000, 8, 95 };
    encoder_config_t enc_cfg = { 12, 150.0f, false };
    servo_config_t srv_cfg = { 15.0f, 165.0f, 500, 2500, 50 };
    camera_config_t cam_cfg = { 96, 96, CAM_PIXFORMAT_GRAYSCALE, 2 };
    comm_config_t com_cfg = { 115200, 100, 512, 512 };
    emg_sample_t s; float f; uint16_t u16; int16_t i16; int32_t i32;
    motor_status_t ms; camera_frame_t *fp = NULL; camera_frame_t dummy;
    uint8_t buf[4] = {1, 2, 3, 4}; size_t n;
    safety_status_t ss; fault_code_t fc;

    /* No driver registered -> NOT_INITIALIZED */
    EXPECT_EQ(hal_emg_init(&emg_cfg), HAL_ERR_NOT_INITIALIZED, "EMG init w/o driver");
    EXPECT_EQ(hal_emg_read_sample(&s), HAL_ERR_NOT_INITIALIZED, "EMG read w/o driver");
    EXPECT_EQ(hal_ads1115_init(&ads_cfg), HAL_ERR_NOT_INITIALIZED, "ADS init w/o driver");
    EXPECT_EQ(hal_adc_direct_init(&adc_cfg), HAL_ERR_NOT_INITIALIZED, "ADC init w/o driver");
    EXPECT_EQ(hal_motor_init(0, &mot_cfg), HAL_ERR_NOT_INITIALIZED, "Motor init w/o driver");
    EXPECT_EQ(hal_motor_set_pwm(0, 10), HAL_ERR_NOT_INITIALIZED, "Motor pwm w/o driver");
    EXPECT_EQ(hal_motor_set_pwm(9, 10), HAL_ERR_NOT_INITIALIZED, "Motor: no-driver check precedes channel check");
    EXPECT_EQ(hal_motor_stop_all(true), HAL_ERR_NOT_INITIALIZED, "Motor stop_all w/o driver");
    EXPECT_EQ(hal_encoder_init(0, &enc_cfg), HAL_ERR_NOT_INITIALIZED, "Encoder init w/o driver");
    EXPECT_EQ(hal_encoder_reset_all(), HAL_ERR_NOT_INITIALIZED, "Encoder reset_all w/o driver");
    EXPECT_EQ(hal_servo_init(&srv_cfg), HAL_ERR_NOT_INITIALIZED, "Servo init w/o driver");
    EXPECT_EQ(hal_camera_init(&cam_cfg), HAL_ERR_NOT_INITIALIZED, "Camera init w/o driver");
    EXPECT_EQ(hal_comm_init(&com_cfg), HAL_ERR_NOT_INITIALIZED, "Comm init w/o driver");
    EXPECT_EQ(hal_safety_init(), HAL_ERR_NOT_INITIALIZED, "Safety init w/o driver");
    TEST_ASSERT(hal_safety_is_estop_active(), "E-stop reads ACTIVE (fail-safe) w/o driver");

    /* NULL / incomplete driver registration */
    EXPECT_EQ(hal_emg_register_driver(NULL), HAL_ERR_INVALID_ARG, "EMG register NULL");
    EXPECT_EQ(hal_ads1115_register_driver(NULL), HAL_ERR_INVALID_ARG, "ADS register NULL");
    EXPECT_EQ(hal_adc_direct_register_driver(NULL), HAL_ERR_INVALID_ARG, "ADC register NULL");
    EXPECT_EQ(hal_motor_register_driver(NULL), HAL_ERR_INVALID_ARG, "Motor register NULL");
    EXPECT_EQ(hal_encoder_register_driver(NULL), HAL_ERR_INVALID_ARG, "Encoder register NULL");
    EXPECT_EQ(hal_servo_register_driver(NULL), HAL_ERR_INVALID_ARG, "Servo register NULL");
    EXPECT_EQ(hal_camera_register_driver(NULL), HAL_ERR_INVALID_ARG, "Camera register NULL");
    EXPECT_EQ(hal_comm_register_driver(NULL), HAL_ERR_INVALID_ARG, "Comm register NULL");
    EXPECT_EQ(hal_safety_register_driver(NULL), HAL_ERR_INVALID_ARG, "Safety register NULL");
    {
        static const hal_emg_interface_t e0; static const hal_motor_interface_t m0;
        static const hal_camera_interface_t c0; static const hal_safety_interface_t s0;
        static const hal_comm_interface_t k0; static const hal_servo_interface_t v0;
        EXPECT_EQ(hal_emg_register_driver(&e0), HAL_ERR_INVALID_ARG, "EMG register empty vtable");
        EXPECT_EQ(hal_motor_register_driver(&m0), HAL_ERR_INVALID_ARG, "Motor register empty vtable");
        EXPECT_EQ(hal_camera_register_driver(&c0), HAL_ERR_INVALID_ARG, "Camera register empty vtable");
        EXPECT_EQ(hal_safety_register_driver(&s0), HAL_ERR_INVALID_ARG, "Safety register empty vtable");
        EXPECT_EQ(hal_comm_register_driver(&k0), HAL_ERR_INVALID_ARG, "Comm register empty vtable");
        EXPECT_EQ(hal_servo_register_driver(&v0), HAL_ERR_INVALID_ARG, "Servo register empty vtable");
    }
    EXPECT_EQ(hal_emg_init(&emg_cfg), HAL_ERR_NOT_INITIALIZED, "Rejected registration leaves no driver");

    /* Registered but not initialised */
    hal_emg_register_driver(mock_emg_get_interface());
    hal_ads1115_register_driver(mock_ads1115_get_interface());
    hal_adc_direct_register_driver(mock_adc_direct_get_interface());
    hal_motor_register_driver(mock_motor_get_interface());
    hal_encoder_register_driver(mock_encoder_get_interface());
    hal_servo_register_driver(mock_servo_get_interface());
    hal_camera_register_driver(mock_camera_get_interface());
    hal_comm_register_driver(mock_comm_get_interface());
    hal_safety_register_driver(mock_safety_get_interface());

    EXPECT_EQ(hal_emg_read_sample(&s), HAL_ERR_NOT_INITIALIZED, "EMG read before init");
    EXPECT_EQ(hal_emg_set_mode(EMG_MODE_CONDITIONED_ENVELOPE), HAL_ERR_NOT_INITIALIZED, "EMG set_mode before init");
    EXPECT_EQ(hal_emg_deinit(), HAL_ERR_NOT_INITIALIZED, "EMG deinit before init");
    EXPECT_EQ(hal_emg_init(NULL), HAL_ERR_INVALID_ARG, "EMG init NULL cfg");
    EXPECT_EQ(hal_ads1115_read_channel_mv(0, &f), HAL_ERR_NOT_INITIALIZED, "ADS read before init");
    EXPECT_EQ(hal_ads1115_read_channel_raw(0, &i16), HAL_ERR_NOT_INITIALIZED, "ADS raw before init");
    EXPECT_EQ(hal_adc_direct_read_raw(&u16), HAL_ERR_NOT_INITIALIZED, "ADC raw before init");
    EXPECT_EQ(hal_motor_set_pwm(0, 10), HAL_ERR_NOT_INITIALIZED, "Motor pwm before channel init");
    EXPECT_EQ(hal_motor_set_speed(5, MOTOR_DIR_FORWARD, 10), HAL_ERR_INVALID_ARG, "Motor bad channel reported before init state");
    EXPECT_EQ(hal_motor_get_status(0, &ms), HAL_ERR_NOT_INITIALIZED, "Motor status before init");
    EXPECT_EQ(hal_motor_get_status(0, NULL), HAL_ERR_INVALID_ARG, "Motor status NULL before init");
    EXPECT_EQ(hal_motor_deinit(0), HAL_ERR_NOT_INITIALIZED, "Motor deinit before init");
    EXPECT_EQ(hal_encoder_get_ticks(0, &i32), HAL_ERR_NOT_INITIALIZED, "Encoder ticks before init");
    EXPECT_EQ(hal_encoder_get_ticks(7, &i32), HAL_ERR_INVALID_ARG, "Encoder bad channel before init");
    EXPECT_EQ(hal_encoder_reset_count(0), HAL_ERR_NOT_INITIALIZED, "Encoder reset before init");
    EXPECT_EQ(hal_servo_set_angle(90.0f), HAL_ERR_NOT_INITIALIZED, "Servo angle before init");
    EXPECT_EQ(hal_servo_set_pulse_us(1500), HAL_ERR_NOT_INITIALIZED, "Servo pulse before init");
    EXPECT_EQ(hal_camera_capture_frame(&fp), HAL_ERR_NOT_INITIALIZED, "Camera capture before init");
    EXPECT_EQ(hal_camera_release_frame(&dummy), HAL_ERR_NOT_INITIALIZED, "Camera release before init");
    EXPECT_EQ(mock_camera_get_interface()->capture_frame(&fp), HAL_ERR_NOT_INITIALIZED, "Mock camera capture before init");
    EXPECT_EQ(hal_comm_send_bytes(buf, 4, &n), HAL_ERR_NOT_INITIALIZED, "Comm send before init");
    EXPECT_EQ(hal_comm_read_bytes(buf, 4, &n, 10), HAL_ERR_NOT_INITIALIZED, "Comm read before init");
    EXPECT_EQ(hal_comm_available(&n), HAL_ERR_NOT_INITIALIZED, "Comm available before init");
    EXPECT_EQ(hal_comm_flush(), HAL_ERR_NOT_INITIALIZED, "Comm flush before init");
    EXPECT_EQ(hal_safety_trigger_estop(FAULT_SOFTWARE_ASSERT), HAL_ERR_NOT_INITIALIZED, "Safety estop before init");
    EXPECT_EQ(hal_safety_get_status(&ss, &fc), HAL_ERR_NOT_INITIALIZED, "Safety status before init");
    TEST_ASSERT(hal_safety_is_estop_active(), "E-stop reads ACTIVE (fail-safe) before init");
}

static void test_system_config_ext_c(void) {
    printf("[TEST] Configuration: NULL, boundaries, NaN/Inf...\n");
    system_config_t cfg;
    EXPECT_EQ(system_config_get_default(NULL), HAL_ERR_INVALID_ARG, "get_default(NULL)");
    EXPECT_EQ(system_config_validate(NULL), HAL_ERR_INVALID_ARG, "validate(NULL)");

    system_config_get_default(&cfg);
    for (int ch = 0; ch < FINGER_COUNT; ch++) {
        TEST_ASSERT(cfg.fsr_calibration[ch].contact_threshold_mv == 150.0f, "FSR contact threshold default");
    }
    TEST_ASSERT(cfg.camera.width == 96 && cfg.camera.height == 96, "Camera default 96x96");
    TEST_ASSERT(cfg.safety.motor_stall_current_ma < 600.0f, "Stall cutoff below L293D 600 mA");
    TEST_ASSERT(cfg.servo.min_angle_deg == 15.0f && cfg.servo.max_angle_deg == 165.0f, "Servo default limits");

#define CHECK_FIELD(field, bad, good, msg) do { \
        system_config_get_default(&cfg); cfg.field = (bad); \
        EXPECT_EQ(system_config_validate(&cfg), HAL_ERR_OUT_OF_RANGE, msg " rejected"); \
        cfg.field = (good); \
        EXPECT_EQ(system_config_validate(&cfg), HAL_OK, msg " restored OK"); \
    } while (0)

    CHECK_FIELD(ads1115.i2c_address, 0x47, 0x4B, "I2C 0x47 / 0x4B boundary");
    CHECK_FIELD(motors[4].max_duty_percent, 101, 100, "Motor ch4 duty 101 / 100 boundary");
    CHECK_FIELD(motors[4].pwm_frequency_hz, 0, 1, "Motor ch4 PWM 0 Hz");
    CHECK_FIELD(emg.reference_voltage_mv, 0.0f, 3300.0f, "EMG vref 0");
    CHECK_FIELD(emg.reference_voltage_mv, NAN, 3300.0f, "EMG vref NaN");
    CHECK_FIELD(emg.reference_voltage_mv, INFINITY, 3300.0f, "EMG vref Inf");
    CHECK_FIELD(servo.min_angle_deg, 165.0f, 15.0f, "Servo min == max");
    CHECK_FIELD(servo.min_angle_deg, NAN, 15.0f, "Servo min NaN");
    CHECK_FIELD(servo.max_angle_deg, INFINITY, 165.0f, "Servo max Inf");
    CHECK_FIELD(servo.min_pulse_us, 2500, 500, "Servo pulse min == max");
    CHECK_FIELD(comm.baud_rate, 0, 115200, "Comm baud 0");
    CHECK_FIELD(comm.rx_timeout_ms, 0, 100, "Comm rx timeout 0");
    CHECK_FIELD(safety.max_safe_grip_force_n, 0.0f, 25.0f, "Safety grip 0 N");
    CHECK_FIELD(safety.max_safe_grip_force_n, NAN, 25.0f, "Safety grip NaN");
    CHECK_FIELD(safety.motor_stall_current_ma, -1.0f, 550.0f, "Safety stall negative");
    CHECK_FIELD(safety.motor_stall_current_ma, NAN, 550.0f, "Safety stall NaN");
#undef CHECK_FIELD
}

static void test_emg_ext_c(void) {
    printf("[TEST] EMG: NULLs, status, mode, custom waveform, lifecycle...\n");
    emg_config_t cfg = { EMG_MODE_RAW_DIFFERENTIAL, 1000, 12, 3300.0f };
    emg_sample_t s; emg_status_t st;
    mock_emg_reset();
    EXPECT_EQ(hal_emg_init(&cfg), HAL_OK, "EMG re-init");
    EXPECT_EQ(hal_emg_read_sample(NULL), HAL_ERR_INVALID_ARG, "EMG read NULL");
    EXPECT_EQ(hal_emg_get_status(NULL), HAL_ERR_INVALID_ARG, "EMG status NULL");
    EXPECT_EQ(hal_emg_set_mode(EMG_MODE_CONDITIONED_ENVELOPE), HAL_OK, "EMG set envelope mode");

    hal_emg_read_sample(&s); hal_timestamp_us_t t0 = s.timestamp_us;
    hal_emg_read_sample(&s);
    EXPECT_EQ(s.timestamp_us - t0, 1000ULL, "EMG timestamps advance 1 ms per sample");

    mock_emg_set_scenario(MOCK_EMG_SCENARIO_INTERRUPTED);
    EXPECT_EQ(hal_emg_get_status(&st), HAL_OK, "EMG get_status");
    EXPECT_EQ(st, EMG_STATUS_DISCONNECTED, "EMG status DISCONNECTED");
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_SATURATED);
    hal_emg_get_status(&st);
    EXPECT_EQ(st, EMG_STATUS_NOISE_SATURATED, "EMG status SATURATED");
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_NOISE);
    hal_emg_get_status(&st);
    EXPECT_EQ(st, EMG_STATUS_OK, "EMG status OK under mains noise");
    int in_range = 1;
    for (int i = 0; i < 200; i++) {
        hal_emg_read_sample(&s);
        if (s.raw_counts < 0 || s.raw_counts > 4095) in_range = 0;
    }
    TEST_ASSERT(in_range, "EMG noise scenario counts clamped to 0..4095");

    mock_emg_config_t cc = { MOCK_EMG_SCENARIO_RESTING, 1000.0f, 0.0f, 0.0f, 10 };
    EXPECT_EQ(mock_emg_set_custom_config(&cc), HAL_OK, "EMG custom config");
    EXPECT_EQ(mock_emg_set_custom_config(NULL), HAL_ERR_INVALID_ARG, "EMG custom config NULL");
    hal_emg_read_sample(&s);
    TEST_ASSERT(NEAR(s.voltage_mv, 1000.0f, 0.01f), "Custom DC 1000 mV");
    TEST_ASSERT(s.raw_counts == (int32_t)((1000.0f / 3300.0f) * 4095.0f), "Custom DC counts");

    EXPECT_EQ(hal_emg_deinit(), HAL_OK, "EMG deinit");
    EXPECT_EQ(hal_emg_deinit(), HAL_ERR_NOT_INITIALIZED, "EMG double deinit");
    EXPECT_EQ(hal_emg_read_sample(&s), HAL_ERR_NOT_INITIALIZED, "EMG read after deinit");
    mock_emg_reset();
}

static void test_ads1115_ext_c(void) {
    printf("[TEST] ADS1115: raw path, bus states, bounds...\n");
    ads1115_config_t cfg = { 0x48, 400000, ADS1115_FSR_2_048V, ADS1115_DR_128_SPS };
    int16_t raw; float mv; ads1115_status_t st;
    mock_ads1115_reset();
    EXPECT_EQ(hal_ads1115_init(NULL), HAL_ERR_INVALID_ARG, "ADS init NULL");
    EXPECT_EQ(hal_ads1115_init(&cfg), HAL_OK, "ADS re-init");
    EXPECT_EQ(mock_ads1115_set_channel_raw(2, 16384), HAL_OK, "ADS inject raw");
    EXPECT_EQ(hal_ads1115_read_channel_raw(2, &raw), HAL_OK, "ADS read raw");
    EXPECT_EQ(raw, 16384, "ADS raw value");
    hal_ads1115_read_channel_mv(2, &mv);
    TEST_ASSERT(NEAR(mv, 1024.0f, 1.0f), "ADS raw->mV ~1024");
    EXPECT_EQ(hal_ads1115_read_channel_raw(3, &raw), HAL_OK, "ADS ch3 upper bound");
    EXPECT_EQ(hal_ads1115_read_channel_raw(255, &raw), HAL_ERR_INVALID_ARG, "ADS ch255");
    EXPECT_EQ(hal_ads1115_read_channel_raw(0, NULL), HAL_ERR_INVALID_ARG, "ADS raw NULL");
    EXPECT_EQ(hal_ads1115_read_channel_mv(0, NULL), HAL_ERR_INVALID_ARG, "ADS mV NULL");
    EXPECT_EQ(hal_ads1115_get_status(NULL), HAL_ERR_INVALID_ARG, "ADS status NULL");
    EXPECT_EQ(mock_ads1115_set_channel_mv(4, 1.0f), HAL_ERR_INVALID_ARG, "Mock ADS ch4 setter");

    mock_ads1115_set_status(ADS1115_STATUS_BUSY);
    EXPECT_EQ(hal_ads1115_read_channel_mv(0, &mv), HAL_ERR_BUSY, "ADS busy -> BUSY");
    hal_ads1115_get_status(&st);
    EXPECT_EQ(st, ADS1115_STATUS_BUSY, "ADS status BUSY");
    mock_ads1115_set_status(ADS1115_STATUS_ERROR);
    EXPECT_EQ(hal_ads1115_read_channel_raw(0, &raw), HAL_ERR_IO, "ADS error -> IO");
    mock_ads1115_set_status(ADS1115_STATUS_READY);
    mock_ads1115_simulate_i2c_nack(true);
    hal_ads1115_get_status(&st);
    EXPECT_EQ(st, ADS1115_STATUS_ERROR, "ADS NACK -> status ERROR");
    mock_ads1115_simulate_i2c_nack(false);
    EXPECT_EQ(hal_ads1115_read_channel_raw(0, &raw), HAL_OK, "ADS recovers after NACK");

    EXPECT_EQ(hal_ads1115_deinit(), HAL_OK, "ADS deinit");
    EXPECT_EQ(hal_ads1115_read_channel_raw(0, &raw), HAL_ERR_NOT_INITIALIZED, "ADS read after deinit");
    mock_ads1115_reset();
}

static void test_adc_direct_ext_c(void) {
    printf("[TEST] Direct ADC: clamping, raw path, NULLs...\n");
    adc_direct_config_t cfg = { 12, 3300.0f, 200 };
    uint16_t raw; float mv;
    mock_adc_direct_reset();
    EXPECT_EQ(hal_adc_direct_init(NULL), HAL_ERR_INVALID_ARG, "ADC init NULL");
    EXPECT_EQ(hal_adc_direct_init(&cfg), HAL_OK, "ADC re-init");
    mock_adc_direct_set_raw(5000);
    hal_adc_direct_read_raw(&raw);
    EXPECT_EQ(raw, 4095, "ADC raw clamped to 4095");
    hal_adc_direct_read_voltage_mv(&mv);
    TEST_ASSERT(NEAR(mv, 3300.0f, 0.5f), "ADC full scale 3300 mV");
    mock_adc_direct_set_voltage_mv(-50.0f);
    hal_adc_direct_read_voltage_mv(&mv);
    TEST_ASSERT(mv == 0.0f, "ADC negative mV clamped to 0");
    mock_adc_direct_set_voltage_mv(9999.0f);
    hal_adc_direct_read_raw(&raw);
    EXPECT_EQ(raw, 4095, "ADC over-voltage clamped");
    EXPECT_EQ(hal_adc_direct_read_raw(NULL), HAL_ERR_INVALID_ARG, "ADC raw NULL");
    EXPECT_EQ(hal_adc_direct_read_voltage_mv(NULL), HAL_ERR_INVALID_ARG, "ADC mV NULL");
    mock_adc_direct_simulate_disconnect(true);
    hal_adc_direct_read_raw(&raw);
    EXPECT_EQ(raw, 0, "ADC disconnected raw 0");
    mock_adc_direct_simulate_disconnect(false);
    EXPECT_EQ(hal_adc_direct_deinit(), HAL_OK, "ADC deinit");
    EXPECT_EQ(hal_adc_direct_deinit(), HAL_ERR_NOT_INITIALIZED, "ADC double deinit");
    mock_adc_direct_reset();
}

static void test_motor_ext_c(void) {
    printf("[TEST] Motor: duty limits, direction enum, bounds, lifecycle...\n");
    motor_channel_config_t cfg = { 20000, 8, 95 };
    motor_status_t st; mock_motor_channel_state_t ms;

    /* Config validation in init */
    motor_channel_config_t bad = cfg; bad.max_duty_percent = 101;
    EXPECT_EQ(hal_motor_init(0, &bad), HAL_ERR_INVALID_ARG, "Motor init duty 101%");
    bad = cfg; bad.pwm_resolution_bits = 0;
    EXPECT_EQ(hal_motor_init(0, &bad), HAL_ERR_INVALID_ARG, "Motor init 0-bit PWM");
    bad = cfg; bad.pwm_resolution_bits = 9;
    EXPECT_EQ(hal_motor_init(0, &bad), HAL_ERR_INVALID_ARG, "Motor init 9-bit PWM (uint8 duty)");
    bad = cfg; bad.pwm_frequency_hz = 0;
    EXPECT_EQ(hal_motor_init(0, &bad), HAL_ERR_INVALID_ARG, "Motor init 0 Hz");
    EXPECT_EQ(hal_motor_init(0, NULL), HAL_ERR_INVALID_ARG, "Motor init NULL");
    EXPECT_EQ(hal_motor_init(HAL_MOTOR_CHANNEL_COUNT, &cfg), HAL_ERR_INVALID_ARG, "Motor init ch5");

    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) hal_motor_init(ch, &cfg);

    /* Duty limit: 95% of 255 = 242 */
    EXPECT_EQ(hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 242), HAL_OK, "Duty 242 (95%) accepted");
    EXPECT_EQ(hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 243), HAL_ERR_OUT_OF_RANGE, "Duty 243 rejected");
    EXPECT_EQ(hal_motor_set_pwm(0, 255), HAL_ERR_OUT_OF_RANGE, "set_pwm 255 rejected");
    mock_motor_get_channel_state(0, &ms);
    EXPECT_EQ(ms.duty_cycle, 242, "Rejected duty did not reach driver");
    EXPECT_EQ(hal_motor_set_pwm(0, 0), HAL_OK, "Duty 0 accepted");

    bad = cfg; bad.max_duty_percent = 0;
    hal_motor_init(3, &bad);
    EXPECT_EQ(hal_motor_set_pwm(3, 1), HAL_ERR_OUT_OF_RANGE, "0% limit rejects duty 1");
    bad = cfg; bad.pwm_resolution_bits = 4; bad.max_duty_percent = 50;
    hal_motor_init(3, &bad);
    EXPECT_EQ(hal_motor_set_pwm(3, 7), HAL_OK, "4-bit 50% allows 7");
    EXPECT_EQ(hal_motor_set_pwm(3, 8), HAL_ERR_OUT_OF_RANGE, "4-bit 50% rejects 8");
    hal_motor_init(3, &cfg);

    /* Direction enum */
    EXPECT_EQ(hal_motor_set_direction(0, (motor_direction_t)7), HAL_ERR_INVALID_ARG, "Invalid direction enum");
    EXPECT_EQ(hal_motor_set_speed(0, (motor_direction_t)-1, 10), HAL_ERR_INVALID_ARG, "Negative direction enum");

    /* Channel boundaries on every per-channel API */
    EXPECT_EQ(hal_motor_set_speed(4, MOTOR_DIR_REVERSE, 100), HAL_OK, "Ch4 upper bound OK");
    EXPECT_EQ(hal_motor_set_direction(5, MOTOR_DIR_FORWARD), HAL_ERR_INVALID_ARG, "set_direction ch5");
    EXPECT_EQ(hal_motor_set_pwm(255, 10), HAL_ERR_INVALID_ARG, "set_pwm ch255");
    EXPECT_EQ(hal_motor_stop(5, true), HAL_ERR_INVALID_ARG, "stop ch5");
    EXPECT_EQ(hal_motor_get_status(5, &st), HAL_ERR_INVALID_ARG, "get_status ch5");
    EXPECT_EQ(hal_motor_get_status(0, NULL), HAL_ERR_INVALID_ARG, "get_status NULL");
    EXPECT_EQ(hal_motor_deinit(5), HAL_ERR_INVALID_ARG, "deinit ch5");

    /* Mock physics */
    hal_motor_set_speed(1, MOTOR_DIR_REVERSE, 150);
    mock_motor_get_channel_state(1, &ms);
    TEST_ASSERT(ms.virtual_speed_rpm < 0.0f, "Reverse gives negative RPM");
    TEST_ASSERT(NEAR(ms.current_draw_ma, 105.0f, 0.01f), "Current 30 + 0.5*150 mA");
    hal_motor_set_speed(2, MOTOR_DIR_FORWARD, 204);
    mock_motor_get_channel_state(2, &ms);
    float p0 = ms.virtual_position_degrees;
    mock_motor_step_physics(0.5f);
    mock_motor_get_channel_state(2, &ms);
    TEST_ASSERT(NEAR(ms.virtual_position_degrees - p0, 288.0f, 0.1f), "96 RPM x 0.5 s = 288 deg");
    mock_motor_inject_stall(2, true);
    mock_motor_get_channel_state(2, &ms);
    TEST_ASSERT(ms.status == MOTOR_STATUS_STALL && ms.current_draw_ma == 950.0f && ms.virtual_speed_rpm == 0.0f, "Stall: 950 mA, 0 RPM");
    p0 = ms.virtual_position_degrees;
    mock_motor_step_physics(1.0f);
    mock_motor_get_channel_state(2, &ms);
    TEST_ASSERT(ms.virtual_position_degrees == p0, "Stalled motor does not move");
    mock_motor_inject_stall(2, false);
    EXPECT_EQ(mock_motor_inject_stall(5, true), HAL_ERR_INVALID_ARG, "Mock stall ch5");

    hal_motor_set_pwm(3, 0);
    mock_motor_inject_stall(3, true);
    hal_motor_get_status(3, &st);
    EXPECT_EQ(st, MOTOR_STATUS_IDLE, "Stall flag on idle motor keeps IDLE");
    mock_motor_inject_stall(3, false);

    hal_motor_stop(1, false);
    mock_motor_get_channel_state(1, &ms);
    TEST_ASSERT(ms.direction == MOTOR_DIR_COAST && ms.duty_cycle == 0, "Coast stop");
    hal_motor_set_speed(1, MOTOR_DIR_FORWARD, 100);
    hal_motor_stop(1, true);
    mock_motor_get_channel_state(1, &ms);
    TEST_ASSERT(ms.direction == MOTOR_DIR_BRAKE && ms.duty_cycle == 0, "Brake stop");

    /* Deinit lifecycle */
    EXPECT_EQ(hal_motor_deinit(3), HAL_OK, "Deinit ch3");
    EXPECT_EQ(hal_motor_set_pwm(3, 10), HAL_ERR_NOT_INITIALIZED, "pwm after deinit");
    EXPECT_EQ(hal_motor_deinit(3), HAL_ERR_NOT_INITIALIZED, "double deinit ch3");
    EXPECT_EQ(hal_motor_init(3, &cfg), HAL_OK, "Re-init ch3");
    EXPECT_EQ(hal_motor_stop_all(false), HAL_OK, "stop_all coast");
    int all_idle = 1;
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        if (hal_motor_get_status(ch, &st) != HAL_OK || st != MOTOR_STATUS_IDLE) all_idle = 0;
    }
    TEST_ASSERT(all_idle, "All 5 channels IDLE after stop_all");
}

static void test_encoder_ext_c(void) {
    printf("[TEST] Encoder: extremes, state, velocity, motor link, lifecycle...\n");
    encoder_config_t cfg = { 12, 150.0f, false };
    encoder_state_t es; int32_t t; float v;
    EXPECT_EQ(hal_encoder_init(5, &cfg), HAL_ERR_INVALID_ARG, "Encoder init ch5");
    EXPECT_EQ(hal_encoder_init(0, NULL), HAL_ERR_INVALID_ARG, "Encoder init NULL");
    EXPECT_EQ(hal_encoder_get_ticks(0, NULL), HAL_ERR_INVALID_ARG, "ticks NULL");
    EXPECT_EQ(hal_encoder_get_state(5, &es), HAL_ERR_INVALID_ARG, "state ch5");
    EXPECT_EQ(hal_encoder_get_state(0, NULL), HAL_ERR_INVALID_ARG, "state NULL");
    EXPECT_EQ(hal_encoder_get_velocity(5, &v), HAL_ERR_INVALID_ARG, "velocity ch5");
    EXPECT_EQ(hal_encoder_get_velocity(4, &v), HAL_OK, "velocity ch4 upper bound");
    EXPECT_EQ(hal_encoder_reset_count(9), HAL_ERR_INVALID_ARG, "reset ch9");
    EXPECT_EQ(hal_encoder_deinit(5), HAL_ERR_INVALID_ARG, "deinit ch5");
    EXPECT_EQ(mock_encoder_set_ticks(5, 1), HAL_ERR_INVALID_ARG, "Mock set_ticks ch5");

    mock_encoder_set_ticks(3, INT32_MAX);
    hal_encoder_get_ticks(3, &t);
    EXPECT_EQ(t, INT32_MAX, "INT32_MAX ticks");
    mock_encoder_set_ticks(3, INT32_MIN);
    hal_encoder_get_ticks(3, &t);
    EXPECT_EQ(t, INT32_MIN, "INT32_MIN ticks");
    mock_encoder_set_ticks(1, -150);
    mock_encoder_add_ticks(1, 50);
    hal_encoder_get_ticks(1, &t);
    EXPECT_EQ(t, -100, "add_ticks -150+50");

    mock_encoder_set_ticks(2, 5);
    mock_encoder_set_velocity(2, 10.0f);
    hal_encoder_get_state(2, &es);
    TEST_ASSERT(es.total_ticks == 5 && es.channel_a_state && !es.channel_b_state, "Quadrature bits for tick 5");
    EXPECT_EQ(es.direction, ENCODER_DIR_FORWARD, "Positive velocity FORWARD");
    mock_encoder_set_velocity(2, -10.0f);
    hal_encoder_get_state(2, &es);
    EXPECT_EQ(es.direction, ENCODER_DIR_REVERSE, "Negative velocity REVERSE");
    mock_encoder_set_velocity(2, 0.0f);
    hal_encoder_get_state(2, &es);
    EXPECT_EQ(es.direction, ENCODER_DIR_STOPPED, "Zero velocity STOPPED");

    hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 204);
    mock_encoder_link_to_mock_motor(true);
    hal_encoder_get_state(0, &es);
    TEST_ASSERT(NEAR(es.velocity_ticks_per_sec, 19.2f, 0.01f), "Linked: 96 RPM x 12 CPR / 60 = 19.2 t/s");
    mock_encoder_link_to_mock_motor(false);
    hal_motor_stop(0, true);

    EXPECT_EQ(hal_encoder_reset_all(), HAL_OK, "reset_all");
    int zero = 1;
    for (uint8_t ch = 0; ch < HAL_ENCODER_CHANNEL_COUNT; ch++) {
        hal_encoder_get_ticks(ch, &t);
        if (t != 0) zero = 0;
    }
    TEST_ASSERT(zero, "All channels zero after reset_all");

    EXPECT_EQ(hal_encoder_deinit(2), HAL_OK, "Encoder deinit ch2");
    EXPECT_EQ(hal_encoder_get_ticks(2, &t), HAL_ERR_NOT_INITIALIZED, "ticks after deinit");
    EXPECT_EQ(hal_encoder_deinit(2), HAL_ERR_NOT_INITIALIZED, "double deinit ch2");
    EXPECT_EQ(hal_encoder_init(2, &cfg), HAL_OK, "Re-init ch2");
    mock_encoder_reset();
}

static void test_servo_ext_c(void) {
    printf("[TEST] Servo: config validation, NaN/Inf, boundaries, pulse envelope...\n");
    servo_config_t cfg = { 15.0f, 165.0f, 500, 2500, 50 };
    servo_config_t bad; float a; uint16_t p;
    EXPECT_EQ(hal_servo_init(NULL), HAL_ERR_INVALID_ARG, "Servo init NULL");
    bad = cfg; bad.min_angle_deg = 170.0f;
    EXPECT_EQ(hal_servo_init(&bad), HAL_ERR_INVALID_ARG, "Servo inverted limits");
    bad = cfg; bad.min_angle_deg = NAN;
    EXPECT_EQ(hal_servo_init(&bad), HAL_ERR_INVALID_ARG, "Servo NaN min limit");
    bad = cfg; bad.max_angle_deg = INFINITY;
    EXPECT_EQ(hal_servo_init(&bad), HAL_ERR_INVALID_ARG, "Servo Inf max limit");
    bad = cfg; bad.min_pulse_us = 2500;
    EXPECT_EQ(hal_servo_init(&bad), HAL_ERR_INVALID_ARG, "Servo pulse min == max");
    EXPECT_EQ(hal_servo_set_angle(90.0f), HAL_ERR_NOT_INITIALIZED, "Failed init leaves servo uninitialised");

    EXPECT_EQ(hal_servo_init(&cfg), HAL_OK, "Servo re-init");
    EXPECT_EQ(hal_servo_set_angle(15.0f), HAL_OK, "Angle 15 lower bound");
    EXPECT_EQ(hal_servo_set_angle(165.0f), HAL_OK, "Angle 165 upper bound");
    EXPECT_EQ(hal_servo_set_angle(14.99f), HAL_ERR_OUT_OF_RANGE, "Angle 14.99");
    EXPECT_EQ(hal_servo_set_angle(165.01f), HAL_ERR_OUT_OF_RANGE, "Angle 165.01");
    EXPECT_EQ(hal_servo_set_angle(INFINITY), HAL_ERR_OUT_OF_RANGE, "Angle +Inf");
    EXPECT_EQ(hal_servo_set_angle(-INFINITY), HAL_ERR_OUT_OF_RANGE, "Angle -Inf");
    EXPECT_EQ(hal_servo_set_angle(-NAN), HAL_ERR_OUT_OF_RANGE, "Angle -NaN");
    hal_servo_get_angle(&a);
    TEST_ASSERT(a == 165.0f, "Rejected angles did not move servo");
    EXPECT_EQ(hal_servo_get_angle(NULL), HAL_ERR_INVALID_ARG, "get_angle NULL");

    hal_servo_set_angle(90.0f);
    mock_servo_get_commanded_pulse_us(&p);
    EXPECT_EQ(p, 1500, "90 deg -> 1500 us");
    EXPECT_EQ(mock_servo_get_commanded_pulse_us(NULL), HAL_ERR_INVALID_ARG, "Mock pulse getter NULL");

    EXPECT_EQ(hal_servo_set_pulse_us(499), HAL_ERR_OUT_OF_RANGE, "Pulse 499 us rejected");
    EXPECT_EQ(hal_servo_set_pulse_us(2501), HAL_ERR_OUT_OF_RANGE, "Pulse 2501 us rejected");
    EXPECT_EQ(hal_servo_set_pulse_us(0), HAL_ERR_OUT_OF_RANGE, "Pulse 0 us rejected");
    EXPECT_EQ(hal_servo_set_pulse_us(1500), HAL_OK, "Pulse 1500 us accepted");
    hal_servo_get_angle(&a);
    TEST_ASSERT(NEAR(a, 90.0f, 0.01f), "1500 us -> 90 deg");

    EXPECT_EQ(hal_servo_deinit(), HAL_OK, "Servo deinit");
    EXPECT_EQ(hal_servo_deinit(), HAL_ERR_NOT_INITIALIZED, "Servo double deinit");
    EXPECT_EQ(hal_servo_set_pulse_us(1500), HAL_ERR_NOT_INITIALIZED, "Pulse after deinit");
    mock_servo_reset();
}

static void test_camera_lifecycle_c(void) {
    printf("[TEST] Camera: frame ownership, duplicate/invalid/after-shutdown release, patterns...\n");
    camera_config_t cfg = { 96, 96, CAM_PIXFORMAT_GRAYSCALE, 2 };
    camera_config_t bad;
    camera_frame_t *f = NULL, *f2 = NULL;
    camera_frame_t foreign;
    const hal_camera_interface_t *drv = mock_camera_get_interface();
    memset(&foreign, 0, sizeof(foreign));
    mock_camera_reset();

    /* After the original test's deinit the HAL is shut down */
    EXPECT_EQ(hal_camera_capture_frame(&f), HAL_ERR_NOT_INITIALIZED, "Capture after shutdown");
    EXPECT_EQ(hal_camera_deinit(), HAL_ERR_NOT_INITIALIZED, "Double deinit");

    /* Init validation */
    EXPECT_EQ(hal_camera_init(NULL), HAL_ERR_INVALID_ARG, "Init NULL");
    bad = cfg; bad.width = 0;
    EXPECT_EQ(hal_camera_init(&bad), HAL_ERR_INVALID_ARG, "Init width 0");
    bad = cfg; bad.format = (camera_pixformat_t)9;
    EXPECT_EQ(hal_camera_init(&bad), HAL_ERR_INVALID_ARG, "Init bad format");
    bad = cfg; bad.width = 320; bad.height = 240;
    EXPECT_EQ(hal_camera_init(&bad), HAL_ERR_NOT_SUPPORTED, "Init 320x240 exceeds mock buffer");
    bad = cfg; bad.width = 128; bad.height = 128; bad.format = CAM_PIXFORMAT_RGB565;
    EXPECT_EQ(hal_camera_init(&bad), HAL_OK, "Init 128x128 RGB565 (exact buffer size)");
    mock_camera_set_test_pattern(MOCK_CAM_PATTERN_CHECKERBOARD, 0);
    EXPECT_EQ(hal_camera_capture_frame(&f), HAL_OK, "Capture max-size checkerboard");
    TEST_ASSERT(f->length == 128u * 128u * 2u, "Max frame length 32768");
    hal_camera_release_frame(f);
    hal_camera_deinit();

    /* 1. Valid acquisition and release */
    EXPECT_EQ(hal_camera_init(&cfg), HAL_OK, "Init 96x96");
    EXPECT_EQ(hal_camera_capture_frame(NULL), HAL_ERR_INVALID_ARG, "Capture NULL out-ptr");
    EXPECT_EQ(hal_camera_capture_frame(&f), HAL_OK, "Acquire frame");
    TEST_ASSERT(f != NULL && f->buffer != NULL, "Frame and buffer non-NULL");
    EXPECT_EQ(hal_camera_capture_frame(&f2), HAL_ERR_BUSY, "Second acquire while held -> BUSY");
    EXPECT_EQ(hal_camera_release_frame(f), HAL_OK, "Release held frame");

    /* 2. Duplicate release */
    EXPECT_EQ(hal_camera_release_frame(f), HAL_ERR_INVALID_ARG, "Duplicate release rejected");
    EXPECT_EQ(drv->release_frame(f), HAL_ERR_INVALID_ARG, "Duplicate release rejected at mock layer");

    /* 3. Invalid pointer release (while a frame is legitimately held) */
    EXPECT_EQ(hal_camera_capture_frame(&f), HAL_OK, "Re-acquire after release");
    EXPECT_EQ(hal_camera_release_frame(NULL), HAL_ERR_INVALID_ARG, "Release NULL");
    EXPECT_EQ(hal_camera_release_frame(&foreign), HAL_ERR_INVALID_ARG, "Release foreign pointer");
    EXPECT_EQ(hal_camera_capture_frame(&f2), HAL_ERR_BUSY, "Rejected releases did not free real frame");
    EXPECT_EQ(hal_camera_release_frame(f), HAL_OK, "Release real frame");

    /* 4. Release after shutdown */
    EXPECT_EQ(hal_camera_capture_frame(&f), HAL_OK, "Acquire before shutdown");
    EXPECT_EQ(hal_camera_deinit(), HAL_OK, "Shutdown with frame held");
    EXPECT_EQ(hal_camera_release_frame(f), HAL_ERR_NOT_INITIALIZED, "HAL release after shutdown");
    EXPECT_EQ(drv->release_frame(f), HAL_ERR_NOT_INITIALIZED, "Mock release after shutdown");
    EXPECT_EQ(hal_camera_init(&cfg), HAL_OK, "Re-init after shutdown");
    EXPECT_EQ(hal_camera_release_frame(f), HAL_ERR_INVALID_ARG, "Stale pre-shutdown frame rejected after re-init");

    /* 5. Full lifecycle, repeated; frame drop must not leak ownership */
    int cycles_ok = 1;
    for (int i = 0; i < 50; i++) {
        if (hal_camera_capture_frame(&f) != HAL_OK) cycles_ok = 0;
        if (hal_camera_release_frame(f) != HAL_OK) cycles_ok = 0;
        if (hal_camera_release_frame(f) != HAL_ERR_INVALID_ARG) cycles_ok = 0;
    }
    TEST_ASSERT(cycles_ok, "50 acquire/release/duplicate cycles");
    mock_camera_simulate_frame_drop(true);
    EXPECT_EQ(hal_camera_capture_frame(&f2), HAL_ERR_TIMEOUT, "Drop -> TIMEOUT");
    mock_camera_simulate_frame_drop(false);
    EXPECT_EQ(hal_camera_capture_frame(&f), HAL_OK, "Capture after drop (no leaked ownership)");

    /* Pattern content */
    hal_camera_release_frame(f);
    mock_camera_set_test_pattern(MOCK_CAM_PATTERN_SOLID, 77);
    hal_camera_capture_frame(&f);
    int solid = 1;
    for (size_t i = 0; i < f->length; i++) if (f->buffer[i] != 77) solid = 0;
    TEST_ASSERT(solid, "Solid pattern fills 9216 bytes with 77");
    hal_camera_release_frame(f);
    mock_camera_set_test_pattern(MOCK_CAM_PATTERN_GRADIENT, 0);
    hal_camera_capture_frame(&f);
    EXPECT_EQ(f->buffer[300], 300 % 256, "Gradient byte 300");
    hal_camera_release_frame(f);
    mock_camera_set_test_pattern(MOCK_CAM_PATTERN_CHECKERBOARD, 0);
    hal_camera_capture_frame(&f);
    TEST_ASSERT(f->buffer[0] == 0 && f->buffer[8] == 255 && f->buffer[8 * 96] == 255 && f->buffer[8 * 96 + 8] == 0, "Checkerboard 8px tiles");
    hal_camera_release_frame(f);
    uint8_t custom[4] = {9, 8, 7, 6};
    EXPECT_EQ(mock_camera_inject_frame_data(NULL, 4), HAL_ERR_INVALID_ARG, "Inject NULL");
    EXPECT_EQ(mock_camera_inject_frame_data(custom, 0), HAL_ERR_INVALID_ARG, "Inject length 0");
    EXPECT_EQ(mock_camera_inject_frame_data(custom, 4), HAL_OK, "Inject custom");
    hal_camera_capture_frame(&f);
    TEST_ASSERT(memcmp(f->buffer, custom, 4) == 0, "Custom frame data preserved");
    hal_camera_release_frame(f);

    EXPECT_EQ(hal_camera_deinit(), HAL_OK, "Camera final deinit");
    mock_camera_reset();
}

static void test_comm_ext_c(void) {
    printf("[TEST] Comm: TX path, NULLs, errors, FIFO wrap/overflow...\n");
    comm_config_t cfg = { 115200, 100, 512, 512 };
    static uint8_t big[2048];
    uint8_t rx[8]; size_t n = 0, w = 0; comm_status_t st;
    uint8_t tx[4] = {0x12, 0x34, 0x56, 0x78};
    EXPECT_EQ(hal_comm_init(NULL), HAL_ERR_INVALID_ARG, "Comm init NULL");
    EXPECT_EQ(hal_comm_init(&cfg), HAL_OK, "Comm re-init");

    EXPECT_EQ(hal_comm_send_bytes(tx, 4, &w), HAL_OK, "Send 4 bytes");
    EXPECT_EQ(w, 4u, "4 bytes written");
    mock_comm_get_tx_bytes(rx, sizeof(rx), &n);
    TEST_ASSERT(n == 4 && memcmp(rx, tx, 4) == 0, "TX bytes captured");
    EXPECT_EQ(hal_comm_send_bytes(NULL, 4, &w), HAL_ERR_INVALID_ARG, "Send NULL");
    EXPECT_EQ(hal_comm_send_bytes(tx, 0, &w), HAL_ERR_INVALID_ARG, "Send length 0");
    EXPECT_EQ(hal_comm_send_bytes(tx, 4, NULL), HAL_OK, "Send with NULL out_written");
    hal_comm_flush();
    EXPECT_EQ(hal_comm_read_bytes(NULL, 4, &n, 10), HAL_ERR_INVALID_ARG, "Read NULL buffer");
    EXPECT_EQ(hal_comm_read_bytes(rx, 0, &n, 10), HAL_ERR_INVALID_ARG, "Read max 0");
    EXPECT_EQ(hal_comm_read_bytes(rx, 4, NULL, 10), HAL_ERR_INVALID_ARG, "Read NULL out_read");
    EXPECT_EQ(hal_comm_available(NULL), HAL_ERR_INVALID_ARG, "Available NULL");
    EXPECT_EQ(hal_comm_get_status(NULL), HAL_ERR_INVALID_ARG, "Status NULL");

    uint8_t five[5] = {1, 2, 3, 4, 5};
    mock_comm_inject_rx_bytes(five, 5);
    hal_comm_available(&n);
    EXPECT_EQ(n, 5u, "Available 5");
    hal_comm_read_bytes(rx, 3, &n, 10);
    TEST_ASSERT(n == 3 && rx[0] == 1 && rx[2] == 3, "Partial read 3");
    hal_comm_available(&n);
    EXPECT_EQ(n, 2u, "Available 2 after partial");
    hal_comm_read_bytes(rx, 8, &n, 10);
    TEST_ASSERT(n == 2 && rx[0] == 4 && rx[1] == 5, "Read remainder in order");

    /* Error simulation */
    mock_comm_simulate_timeout(true);
    EXPECT_EQ(hal_comm_send_bytes(tx, 4, &w), HAL_ERR_TIMEOUT, "Send timeout");
    EXPECT_EQ(hal_comm_read_bytes(rx, 4, &n, 10), HAL_ERR_TIMEOUT, "Read timeout");
    hal_comm_get_status(&st);
    EXPECT_EQ(st, COMM_STATUS_TIMEOUT, "Status TIMEOUT");
    mock_comm_simulate_timeout(false);
    mock_comm_simulate_corruption(true);
    hal_comm_send_bytes(tx, 4, &w);
    mock_comm_get_tx_bytes(rx, sizeof(rx), &n);
    TEST_ASSERT(rx[0] == (uint8_t)(0x12 ^ 0xFF) && rx[1] == 0x34, "Corruption flips first byte only");
    hal_comm_get_status(&st);
    EXPECT_EQ(st, COMM_STATUS_CORRUPTED, "Status CORRUPTED");
    mock_comm_simulate_corruption(false);
    hal_comm_get_status(&st);
    EXPECT_EQ(st, COMM_STATUS_IDLE, "Status IDLE after recovery");

    /* Flush */
    mock_comm_inject_rx_bytes(five, 5);
    EXPECT_EQ(hal_comm_flush(), HAL_OK, "Flush");
    hal_comm_available(&n);
    EXPECT_EQ(n, 0u, "Empty after flush");

    /* Ring buffer wraparound and overflow (capacity 1024 -> 1023 usable) */
    for (size_t i = 0; i < sizeof(big); i++) big[i] = (uint8_t)i;
    mock_comm_inject_rx_bytes(big, 1000);
    hal_comm_read_bytes(big + 1024, 1000, &n, 10);
    EXPECT_EQ(n, 1000u, "Drain 1000");
    mock_comm_inject_rx_bytes(big, 100);
    hal_comm_available(&n);
    EXPECT_EQ(n, 100u, "Available 100 across wraparound");
    hal_comm_read_bytes(big + 1024, 1024, &n, 10);
    TEST_ASSERT(n == 100 && big[1024] == 0 && big[1024 + 99] == 99, "Wrapped data intact");
    for (size_t i = 0; i < sizeof(big); i++) big[i] = (uint8_t)i;
    mock_comm_inject_rx_bytes(big, 2000);
    hal_comm_available(&n);
    EXPECT_EQ(n, 1023u, "RX overflow capped at 1023");
    hal_comm_flush();
    hal_comm_send_bytes(big, 1100, &w);
    EXPECT_EQ(w, 1024u, "TX partial write capped at 1024");
    hal_comm_flush();

    EXPECT_EQ(hal_comm_deinit(), HAL_OK, "Comm deinit");
    EXPECT_EQ(hal_comm_send_bytes(tx, 4, &w), HAL_ERR_NOT_INITIALIZED, "Send after deinit");
    mock_comm_reset();
}

static void test_safety_ext_c(void) {
    printf("[TEST] Safety: fail-safe, escalation, E-stop priority, interlock...\n");
    safety_status_t st; fault_code_t fc;
    TEST_ASSERT(hal_safety_is_estop_active(), "After deinit E-stop reads ACTIVE (fail-safe)");
    EXPECT_EQ(hal_safety_report_fault(FAULT_MOTOR_STALL), HAL_ERR_NOT_INITIALIZED, "Report after deinit");
    EXPECT_EQ(hal_safety_request_motor_stop(), HAL_ERR_NOT_INITIALIZED, "Motor stop after deinit");

    EXPECT_EQ(hal_safety_init(), HAL_OK, "Safety re-init");
    EXPECT_EQ(hal_safety_get_status(NULL, &fc), HAL_ERR_INVALID_ARG, "Status NULL status");
    EXPECT_EQ(hal_safety_get_status(&st, NULL), HAL_ERR_INVALID_ARG, "Status NULL fault");

    /* Over-grip escalates to E-stop */
    EXPECT_EQ(hal_safety_report_fault(FAULT_OVERGRIP_LIMIT), HAL_OK, "Report over-grip");
    TEST_ASSERT(hal_safety_is_estop_active(), "Over-grip escalates to E-stop");
    TEST_ASSERT(mock_safety_was_motor_stop_requested(), "Over-grip requests motor stop");
    hal_safety_get_status(&st, &fc);
    TEST_ASSERT(st == SAFETY_STATUS_ESTOP && fc == FAULT_OVERGRIP_LIMIT, "Status ESTOP / OVERGRIP");

    /* A lesser fault during E-stop must not downgrade it */
    EXPECT_EQ(hal_safety_report_fault(FAULT_BATTERY_LOW), HAL_OK, "Report battery low during E-stop");
    hal_safety_get_status(&st, &fc);
    TEST_ASSERT(st == SAFETY_STATUS_ESTOP && fc == FAULT_OVERGRIP_LIMIT, "E-stop status/reason preserved");
    EXPECT_EQ(hal_safety_clear_fault(FAULT_OVERGRIP_LIMIT), HAL_ERR_SAFETY_INTERLOCK, "clear_fault cannot release E-stop");
    TEST_ASSERT(hal_safety_is_estop_active(), "E-stop still latched");
    EXPECT_EQ(hal_safety_reset_estop(), HAL_OK, "Explicit E-stop reset");
    hal_safety_get_status(&st, &fc);
    TEST_ASSERT(st == SAFETY_STATUS_NORMAL && fc == FAULT_NONE && !mock_safety_was_motor_stop_requested(), "Clean after reset");

    /* Clearing a non-active fault code is a no-op */
    hal_safety_report_fault(FAULT_COMM_TIMEOUT);
    hal_safety_clear_fault(FAULT_SENSOR_LOST);
    hal_safety_get_status(&st, &fc);
    TEST_ASSERT(st == SAFETY_STATUS_FAULT && fc == FAULT_COMM_TIMEOUT, "Clearing other code keeps fault");
    TEST_ASSERT(!hal_safety_is_estop_active(), "Non-critical fault does not E-stop");
    hal_safety_clear_fault(FAULT_COMM_TIMEOUT);

    /* FAULT_NONE report is a no-op */
    hal_safety_report_fault(FAULT_NONE);
    hal_safety_get_status(&st, &fc);
    TEST_ASSERT(st == SAFETY_STATUS_NORMAL, "FAULT_NONE report leaves NORMAL");

    /* Mock injection & explicit motor stop */
    EXPECT_EQ(mock_safety_inject_fault(FAULT_HARDWARE_ESTOP), HAL_OK, "Inject HW E-stop");
    TEST_ASSERT(hal_safety_is_estop_active(), "Injected HW E-stop latched");
    hal_safety_reset_estop();
    EXPECT_EQ(hal_safety_request_motor_stop(), HAL_OK, "Request motor stop");
    TEST_ASSERT(mock_safety_was_motor_stop_requested(), "Motor stop flag set");

    EXPECT_EQ(hal_safety_deinit(), HAL_OK, "Safety deinit");
    EXPECT_EQ(hal_safety_deinit(), HAL_ERR_NOT_INITIALIZED, "Safety double deinit");
    mock_safety_reset();
}

int main(void) {
    printf("======================================================================\n");
    printf("RUNNING C IMPLEMENTATION VERIFICATION SUITE (MOD-01 & MOD-02)\n");
    printf("======================================================================\n");

    test_pre_registration_c();
    test_system_config_c();
    test_emg_c();
    test_ads1115_c();
    test_adc_direct_c();
    test_motor_c();
    test_encoder_c();
    test_servo_c();
    test_camera_c();
    test_comm_c();
    test_safety_c();

    test_system_config_ext_c();
    test_emg_ext_c();
    test_ads1115_ext_c();
    test_adc_direct_ext_c();
    test_motor_ext_c();
    test_encoder_ext_c();
    test_servo_ext_c();
    test_camera_lifecycle_c();
    test_comm_ext_c();
    test_safety_ext_c();

    printf("======================================================================\n");
    printf("TOTAL C ASSERTIONS EVALUATED: %d\n", s_tests_passed + s_tests_failed);
    printf("ASSERTIONS PASSED:            %d\n", s_tests_passed);
    printf("ASSERTIONS FAILED:            %d\n", s_tests_failed);
    printf("======================================================================\n");

    return (s_tests_failed == 0) ? 0 : 1;
}
