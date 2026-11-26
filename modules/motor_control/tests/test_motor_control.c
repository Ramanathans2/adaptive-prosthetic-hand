/**
 * @file    test_motor_control.c
 * @module  Motor Control (MOD-07): module-specific native C tests
 * @brief   Exercises the REAL motor HAL dispatcher (src/hal/hal_motor.c)
 *          bound to the REAL desktop mock driver (src/mock/mock_motor.c).
 *
 * Nothing in this file re-implements motor logic. Every check calls the
 * production C functions and inspects their return codes or the mock's
 * recorded channel state.
 *
 * Build and run: tools/build_and_test.ps1 (section "motor tests"), or see
 *                modules/motor_control/README.md §7.
 * Exit code:     0 = all checks passed, 1 = at least one failure.
 *
 * NOTE: test_registration() must run first, because the HAL keeps its
 * registered driver in static storage for the lifetime of the process.
 */

#include <stdio.h>
#include <math.h>
#include "hal/hal_motor.h"
#include "mock/mock_motor.h"

static int s_pass = 0;
static int s_fail = 0;

#define CHECK(cond, msg) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("  [FAIL] line %d: %s\n", __LINE__, msg); } \
} while (0)
#define CHECK_EQ(expr, expected, msg) CHECK((expr) == (expected), msg)
#define NEAR(a, b) (fabsf((float)(a) - (float)(b)) < 0.01f)

/* Default channel configuration: 20 kHz, 8-bit, 95 % ceiling -> 242 counts. */
static const motor_channel_config_t CFG = { 20000, 8, 95 };

static mock_motor_channel_state_t state_of(uint8_t ch) {
    mock_motor_channel_state_t s;
    mock_motor_get_channel_state(ch, &s);
    return s;
}

static void init_all(void) {
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) hal_motor_init(ch, &CFG);
}

/* ------------------------------------------------------------------ */
static void test_registration(void) {
    printf("[T01] Driver registration and calls before registration\n");
    static const hal_motor_interface_t empty; /* all function pointers NULL */
    CHECK_EQ(hal_motor_init(0, &CFG), HAL_ERR_NOT_INITIALIZED, "init before any driver");
    CHECK_EQ(hal_motor_stop_all(true), HAL_ERR_NOT_INITIALIZED, "stop_all before any driver");
    CHECK_EQ(hal_motor_register_driver(NULL), HAL_ERR_INVALID_ARG, "register NULL");
    CHECK_EQ(hal_motor_register_driver(&empty), HAL_ERR_INVALID_ARG, "register incomplete vtable");
    CHECK_EQ(hal_motor_init(0, &CFG), HAL_ERR_NOT_INITIALIZED, "rejected registration leaves no driver");
    CHECK_EQ(hal_motor_register_driver(mock_motor_get_interface()), HAL_OK, "register mock driver");
}

static void test_init_validation(void) {
    printf("[T02] Channel initialisation and configuration validation\n");
    motor_channel_config_t c;
    CHECK_EQ(hal_motor_set_pwm(0, 10), HAL_ERR_NOT_INITIALIZED, "command before init");
    CHECK_EQ(hal_motor_init(0, NULL), HAL_ERR_INVALID_ARG, "NULL config");
    CHECK_EQ(hal_motor_init(5, &CFG), HAL_ERR_INVALID_ARG, "channel 5");
    c = CFG; c.max_duty_percent = 101;
    CHECK_EQ(hal_motor_init(0, &c), HAL_ERR_INVALID_ARG, "max_duty_percent 101");
    c = CFG; c.pwm_resolution_bits = 0;
    CHECK_EQ(hal_motor_init(0, &c), HAL_ERR_INVALID_ARG, "0-bit resolution");
    c = CFG; c.pwm_resolution_bits = 9;
    CHECK_EQ(hal_motor_init(0, &c), HAL_ERR_INVALID_ARG, "9-bit resolution (duty is uint8_t)");
    c = CFG; c.pwm_frequency_hz = 0;
    CHECK_EQ(hal_motor_init(0, &c), HAL_ERR_INVALID_ARG, "0 Hz PWM");
    CHECK_EQ(hal_motor_set_pwm(0, 10), HAL_ERR_NOT_INITIALIZED, "failed init leaves channel uninitialised");
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        CHECK_EQ(hal_motor_init(ch, &CFG), HAL_OK, "init channel 0..4");
        mock_motor_channel_state_t s = state_of(ch);
        CHECK(s.direction == MOTOR_DIR_COAST && s.duty_cycle == 0 && s.status == MOTOR_STATUS_IDLE,
              "fresh channel is COAST / duty 0 / IDLE");
    }
}

static void test_five_independent_channels(void) {
    printf("[T03] Five channels are independent\n");
    const motor_direction_t dir[5] = { MOTOR_DIR_FORWARD, MOTOR_DIR_REVERSE, MOTOR_DIR_FORWARD,
                                       MOTOR_DIR_REVERSE, MOTOR_DIR_FORWARD };
    const uint8_t duty[5] = { 51, 102, 153, 204, 242 };
    for (uint8_t ch = 0; ch < 5; ch++) {
        CHECK_EQ(hal_motor_set_speed(ch, dir[ch], duty[ch]), HAL_OK, "set_speed per channel");
    }
    for (uint8_t ch = 0; ch < 5; ch++) {
        mock_motor_channel_state_t s = state_of(ch);
        float rpm = (float)duty[ch] / 255.0f * 120.0f;
        if (dir[ch] == MOTOR_DIR_REVERSE) rpm = -rpm;
        CHECK(s.direction == dir[ch] && s.duty_cycle == duty[ch], "channel keeps its own direction/duty");
        CHECK(NEAR(s.virtual_speed_rpm, rpm), "channel speed matches its own duty");
    }
    CHECK_EQ(hal_motor_stop(2, true), HAL_OK, "stop only channel 2");
    CHECK(state_of(2).duty_cycle == 0, "channel 2 stopped");
    CHECK(state_of(1).duty_cycle == 102 && state_of(3).duty_cycle == 204, "neighbours unaffected");
    hal_motor_stop_all(false);
}

static void test_forward_reverse(void) {
    printf("[T04] Forward and reverse\n");
    motor_status_t st;
    CHECK_EQ(hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 128), HAL_OK, "forward 128");
    CHECK_EQ(hal_motor_get_status(0, &st), HAL_OK, "get_status");
    CHECK_EQ(st, MOTOR_STATUS_RUNNING, "forward -> RUNNING");
    CHECK(state_of(0).virtual_speed_rpm > 0.0f, "forward -> positive RPM");
    CHECK(NEAR(state_of(0).current_draw_ma, 30.0f + 0.5f * 128.0f), "synthetic current 30 + 0.5*duty mA");
    CHECK_EQ(hal_motor_set_speed(0, MOTOR_DIR_REVERSE, 128), HAL_OK, "reverse 128");
    CHECK(state_of(0).virtual_speed_rpm < 0.0f, "reverse -> negative RPM");
    CHECK(NEAR(state_of(0).virtual_speed_rpm, -128.0f / 255.0f * 120.0f), "reverse magnitude");
    CHECK_EQ(hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 0), HAL_OK, "forward with duty 0");
    hal_motor_get_status(0, &st);
    CHECK_EQ(st, MOTOR_STATUS_IDLE, "duty 0 -> IDLE even when FORWARD");
}

/*
 * REGRESSION TEST (mock defect fixed 2026-11-26, see src/mock/mock_motor.c
 * mock_motor_update_derived): before the fix, set_direction() updated status
 * but not speed, so a reversed channel kept the old speed sign and a
 * re-enabled channel reported RUNNING at 0 RPM. Against the old mock this
 * group failed 2 checks ("speed sign follows direction",
 * "RUNNING implies non-zero speed"). Do not remove.
 */
static void test_direction_change_updates_speed(void) {
    printf("[T05] set_direction alone keeps speed and status consistent\n");
    hal_motor_set_speed(1, MOTOR_DIR_FORWARD, 120);
    CHECK_EQ(hal_motor_set_direction(1, MOTOR_DIR_REVERSE), HAL_OK, "reverse via set_direction");
    CHECK(state_of(1).virtual_speed_rpm < 0.0f, "speed sign follows direction");
    CHECK_EQ(hal_motor_set_direction(1, MOTOR_DIR_BRAKE), HAL_OK, "brake via set_direction");
    CHECK(state_of(1).status == MOTOR_STATUS_IDLE && state_of(1).virtual_speed_rpm == 0.0f, "brake -> IDLE, 0 RPM");
    CHECK_EQ(hal_motor_set_direction(1, MOTOR_DIR_FORWARD), HAL_OK, "forward again (duty retained)");
    CHECK(state_of(1).status == MOTOR_STATUS_RUNNING, "RUNNING after re-enable");
    CHECK(NEAR(state_of(1).virtual_speed_rpm, 120.0f / 255.0f * 120.0f), "RUNNING implies non-zero speed");
    CHECK_EQ(hal_motor_set_pwm(1, 60), HAL_OK, "set_pwm alone changes speed");
    CHECK(NEAR(state_of(1).virtual_speed_rpm, 60.0f / 255.0f * 120.0f), "speed follows new duty");
    hal_motor_stop(1, false);
}

static void test_stop(void) {
    printf("[T06] Stop: coast, brake, stop_all\n");
    hal_motor_set_speed(2, MOTOR_DIR_FORWARD, 200);
    CHECK_EQ(hal_motor_stop(2, false), HAL_OK, "coast stop");
    CHECK(state_of(2).direction == MOTOR_DIR_COAST && state_of(2).duty_cycle == 0, "COAST, duty 0");
    hal_motor_set_speed(2, MOTOR_DIR_REVERSE, 200);
    CHECK_EQ(hal_motor_stop(2, true), HAL_OK, "brake stop");
    CHECK(state_of(2).direction == MOTOR_DIR_BRAKE && state_of(2).duty_cycle == 0, "BRAKE, duty 0");
    init_all();
    for (uint8_t ch = 0; ch < 5; ch++) hal_motor_set_speed(ch, MOTOR_DIR_FORWARD, 100);
    CHECK_EQ(hal_motor_stop_all(true), HAL_OK, "stop_all brake");
    int all = 1;
    for (uint8_t ch = 0; ch < 5; ch++) {
        mock_motor_channel_state_t s = state_of(ch);
        if (s.direction != MOTOR_DIR_BRAKE || s.duty_cycle != 0 || s.status != MOTOR_STATUS_IDLE) all = 0;
    }
    CHECK(all, "all five channels BRAKE / duty 0 / IDLE");
}

static void test_pwm_changes(void) {
    printf("[T07] PWM duty-cycle changes\n");
    int monotonic = 1; float prev = -1.0f;
    for (int d = 0; d <= 240; d += 40) {
        CHECK_EQ(hal_motor_set_speed(3, MOTOR_DIR_FORWARD, (uint8_t)d), HAL_OK, "duty step accepted");
        float rpm = state_of(3).virtual_speed_rpm;
        if (rpm < prev) monotonic = 0;
        prev = rpm;
    }
    CHECK(monotonic, "speed rises monotonically with duty");
    CHECK(NEAR(state_of(3).virtual_speed_rpm, 240.0f / 255.0f * 120.0f), "duty 240 -> 112.94 RPM (mock model)");
    hal_motor_stop(3, false);
}

static void test_duty_limit(void) {
    printf("[T08] Maximum duty-cycle enforcement\n");
    motor_channel_config_t c;
    CHECK_EQ(hal_motor_set_speed(4, MOTOR_DIR_FORWARD, 242), HAL_OK, "242 = floor(255*95/100) accepted");
    CHECK_EQ(hal_motor_set_speed(4, MOTOR_DIR_FORWARD, 243), HAL_ERR_OUT_OF_RANGE, "243 rejected");
    CHECK_EQ(hal_motor_set_pwm(4, 255), HAL_ERR_OUT_OF_RANGE, "set_pwm 255 rejected");
    CHECK_EQ(state_of(4).duty_cycle, 242, "rejected command did not reach the driver");
    c = CFG; c.max_duty_percent = 100;
    hal_motor_init(4, &c);
    CHECK_EQ(hal_motor_set_pwm(4, 255), HAL_OK, "100 % ceiling allows 255");
    c = CFG; c.max_duty_percent = 0;
    hal_motor_init(4, &c);
    CHECK_EQ(hal_motor_set_pwm(4, 0), HAL_OK, "0 % ceiling allows 0");
    CHECK_EQ(hal_motor_set_pwm(4, 1), HAL_ERR_OUT_OF_RANGE, "0 % ceiling rejects 1");
    c = CFG; c.pwm_resolution_bits = 4; c.max_duty_percent = 50;
    hal_motor_init(4, &c);
    CHECK_EQ(hal_motor_set_pwm(4, 7), HAL_OK, "4-bit 50 %: floor(15*50/100)=7 accepted");
    CHECK_EQ(hal_motor_set_pwm(4, 8), HAL_ERR_OUT_OF_RANGE, "4-bit 50 %: 8 rejected");
    CHECK_EQ(hal_motor_set_pwm(3, 242), HAL_OK, "limits are per channel (ch3 still 95 %/8-bit)");
    hal_motor_init(4, &CFG);
    hal_motor_stop(3, false);
}

static void test_invalid_channel(void) {
    printf("[T09] Invalid channel numbers\n");
    motor_status_t st;
    const uint8_t bad[2] = { 5, 255 };
    for (int i = 0; i < 2; i++) {
        uint8_t ch = bad[i];
        CHECK_EQ(hal_motor_init(ch, &CFG), HAL_ERR_INVALID_ARG, "init");
        CHECK_EQ(hal_motor_set_direction(ch, MOTOR_DIR_FORWARD), HAL_ERR_INVALID_ARG, "set_direction");
        CHECK_EQ(hal_motor_set_pwm(ch, 10), HAL_ERR_INVALID_ARG, "set_pwm");
        CHECK_EQ(hal_motor_set_speed(ch, MOTOR_DIR_FORWARD, 10), HAL_ERR_INVALID_ARG, "set_speed");
        CHECK_EQ(hal_motor_stop(ch, true), HAL_ERR_INVALID_ARG, "stop");
        CHECK_EQ(hal_motor_get_status(ch, &st), HAL_ERR_INVALID_ARG, "get_status");
        CHECK_EQ(hal_motor_deinit(ch), HAL_ERR_INVALID_ARG, "deinit");
    }
    CHECK_EQ(hal_motor_get_status(0, NULL), HAL_ERR_INVALID_ARG, "get_status NULL pointer");
}

static void test_invalid_direction(void) {
    printf("[T10] Invalid direction values\n");
    hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 100);
    CHECK_EQ(hal_motor_set_direction(0, (motor_direction_t)4), HAL_ERR_INVALID_ARG, "direction 4");
    CHECK_EQ(hal_motor_set_direction(0, (motor_direction_t)-1), HAL_ERR_INVALID_ARG, "direction -1");
    CHECK_EQ(hal_motor_set_speed(0, (motor_direction_t)99, 50), HAL_ERR_INVALID_ARG, "set_speed direction 99");
    CHECK(state_of(0).direction == MOTOR_DIR_FORWARD && state_of(0).duty_cycle == 100,
          "rejected direction left channel unchanged");
    hal_motor_stop(0, false);
}

/*
 * Includes a REGRESSION TEST for the same mock defect: before the fix,
 * clearing an injected stall set status RUNNING but left speed at 0 RPM and
 * current at 950 mA. Against the old mock this group failed 2 checks
 * ("speed restored ...", "current restored ..."). Do not remove.
 */
static void test_stall(void) {
    printf("[T11] Stall injection and recovery\n");
    motor_status_t st;
    hal_motor_set_speed(1, MOTOR_DIR_FORWARD, 150);
    CHECK_EQ(mock_motor_inject_stall(1, true), HAL_OK, "inject stall");
    hal_motor_get_status(1, &st);
    CHECK_EQ(st, MOTOR_STATUS_STALL, "STALL status");
    CHECK(state_of(1).current_draw_ma == 950.0f && state_of(1).virtual_speed_rpm == 0.0f, "stall: 950 mA, 0 RPM");
    CHECK_EQ(mock_motor_inject_stall(1, false), HAL_OK, "clear stall");
    hal_motor_get_status(1, &st);
    CHECK_EQ(st, MOTOR_STATUS_RUNNING, "RUNNING after stall cleared");
    CHECK(NEAR(state_of(1).virtual_speed_rpm, 150.0f / 255.0f * 120.0f), "speed restored after stall cleared");
    CHECK(NEAR(state_of(1).current_draw_ma, 30.0f + 0.5f * 150.0f), "current restored after stall cleared");
    hal_motor_stop(1, true);
    CHECK_EQ(mock_motor_inject_stall(1, true), HAL_OK, "stall flag while stopped");
    hal_motor_get_status(1, &st);
    CHECK_EQ(st, MOTOR_STATUS_IDLE, "stopped motor cannot stall");
    mock_motor_inject_stall(1, false);
    CHECK_EQ(mock_motor_inject_stall(5, true), HAL_ERR_INVALID_ARG, "stall injection channel 5");
}

static void test_kinematics(void) {
    printf("[T12] Mock kinematic stepping\n");
    hal_motor_init(2, &CFG);
    hal_motor_set_speed(2, MOTOR_DIR_FORWARD, 204);             /* 96 RPM */
    mock_motor_step_physics(0.5f);                              /* 96/60*360*0.5 */
    CHECK(NEAR(state_of(2).virtual_position_degrees, 288.0f), "96 RPM for 0.5 s = 288 deg");
    hal_motor_set_speed(2, MOTOR_DIR_REVERSE, 204);
    mock_motor_step_physics(0.25f);
    CHECK(NEAR(state_of(2).virtual_position_degrees, 144.0f), "reverse 0.25 s returns 144 deg");
    hal_motor_stop(2, true);
    mock_motor_step_physics(1.0f);
    CHECK(NEAR(state_of(2).virtual_position_degrees, 144.0f), "stopped motor does not move");
}

static void test_shutdown(void) {
    printf("[T13] Safe shutdown and re-initialisation\n");
    hal_motor_set_speed(3, MOTOR_DIR_FORWARD, 100);
    CHECK_EQ(hal_motor_deinit(3), HAL_OK, "deinit running channel");
    CHECK(state_of(3).duty_cycle == 0 && state_of(3).direction == MOTOR_DIR_COAST, "deinit coasts the motor");
    CHECK_EQ(hal_motor_set_pwm(3, 10), HAL_ERR_NOT_INITIALIZED, "command after deinit");
    CHECK_EQ(hal_motor_deinit(3), HAL_ERR_NOT_INITIALIZED, "double deinit");
    CHECK_EQ(hal_motor_init(3, &CFG), HAL_OK, "re-init");
    int ok = 1;
    for (uint8_t ch = 0; ch < 5; ch++) if (hal_motor_deinit(ch) != HAL_OK) ok = 0;
    CHECK(ok, "deinit all five channels");
}

int main(void) {
    printf("MOTOR CONTROL MODULE TESTS (real HAL + mock driver)\n");
    test_registration();          /* must be first */
    test_init_validation();
    test_five_independent_channels();
    test_forward_reverse();
    test_direction_change_updates_speed();
    test_stop();
    test_pwm_changes();
    test_duty_limit();
    test_invalid_channel();
    test_invalid_direction();
    test_stall();
    test_kinematics();
    test_shutdown();
    printf("CHECKS: %d  PASSED: %d  FAILED: %d\n", s_pass + s_fail, s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
