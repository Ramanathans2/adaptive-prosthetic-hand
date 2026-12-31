/**
 * @file  test_hand_software.c
 * @brief Native C tests of the hand logic: EMG activation, force, PID, fingers,
 *        packets, object recognition, safety, and the complete hand with faults.
 * All data is SYNTHETIC. Run from the repository root (reads tests/data/).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "mock/mock_adc_direct.h"
#include "mock/mock_ads1115.h"
#include "mock/mock_comm.h"
#include "mock/mock_emg.h"
#include "mock/mock_encoder.h"
#include "mock/mock_motor.h"
#include "mock/mock_safety.h"
#include "sim/virtual_hand.h"

static int s_pass, s_fail;
#define CHECK(cond, msg) do { if (cond) s_pass++; else { s_fail++; printf("[FAIL] line %d: %s\n", __LINE__, msg); } } while (0)

/* ---------------------------------------------------------------- EMG activation */
static void test_activation(void) {
    printf("[TEST] EMG calibration and activation\n");
    emg_activation_config_t c;
    emg_activation_t a;
    emg_activation_output_t o;
    memset(&o, 0, sizeof o);
    emg_activation_default_config(&c);
    CHECK(emg_activation_init(NULL, &c) == HAL_ERR_INVALID_ARG, "NULL instance");
    c.off_ratio = 1.0f; CHECK(emg_activation_init(&a, &c) == HAL_ERR_INVALID_ARG, "off_ratio 1 refused");
    emg_activation_default_config(&c);
    c.min_delta = NAN; CHECK(emg_activation_init(&a, &c) == HAL_ERR_INVALID_ARG, "NaN refused");
    emg_activation_default_config(&c);
    CHECK(emg_activation_init(&a, &c) == HAL_OK, "init");

    /* moving during calibration: repeated, not accepted */
    for (int i = 0; i < 250; i++) emg_activation_update(&a, i % 2 ? 200.0f : 5.0f, true, &o);
    CHECK(!o.calibrated && o.calibration_retries == 1, "restless calibration repeated");
    for (int i = 0; i < 200; i++) emg_activation_update(&a, 5.0f + (float)(i % 3), true, &o);
    CHECK(o.calibrated, "calibrated at rest");
    CHECK(fabsf(o.rest_level - 6.0f) < 0.1f, "rest level is the mean");
    CHECK(o.on_level > o.off_level && o.off_level > o.rest_level, "threshold order");
    CHECK(fabsf(o.on_level - o.rest_level - 20.0f) < 0.01f, "minimum rise used for a quiet signal");

    for (int i = 0; i < 7; i++) emg_activation_update(&a, 100.0f, true, &o);
    CHECK(!o.active, "7 ticks are not enough");
    emg_activation_update(&a, 5.0f, true, &o);
    for (int i = 0; i < 7; i++) emg_activation_update(&a, 100.0f, true, &o);
    CHECK(!o.active, "short spikes do not add up");
    emg_activation_update(&a, 100.0f, true, &o);
    CHECK(o.active && o.onset, "8th tick activates");
    int onsets = 0;
    for (int i = 0; i < 500; i++) { emg_activation_update(&a, 100.0f, true, &o); onsets += o.onset; }
    CHECK(o.active && onsets == 0, "a held contraction gives no further onset");
    for (int i = 0; i < 100; i++) emg_activation_update(&a, 0.5f * (o.on_level + o.off_level), true, &o);
    CHECK(o.active, "between the thresholds nothing changes");
    for (int i = 0; i < 8; i++) emg_activation_update(&a, 5.0f, true, &o);
    CHECK(!o.active, "relaxed again");
    for (int i = 0; i < 8; i++) emg_activation_update(&a, 100.0f, true, &o);
    for (int i = 0; i < 49; i++) emg_activation_update(&a, 0.0f, false, &o);
    CHECK(o.active && !o.signal_lost, "49 invalid ticks tolerated");
    emg_activation_update(&a, NAN, true, &o);
    CHECK(!o.active && o.signal_lost, "50 invalid ticks: signal lost");
    emg_activation_update(&a, 5.0f, true, &o);
    CHECK(!o.signal_lost, "signal back");
}

/* ---------------------------------------------------------------- force */
static void test_force(void) {
    printf("[TEST] Force conversion, contact, over-grip\n");
    system_config_t sys;
    fsr_sensors_t s;
    grip_force_t g;
    bool on[FINGER_COUNT] = { true, true, true, true, true };
    system_config_get_default(&sys);
    const fsr_calibration_record_t *c = &sys.fsr_calibration[0];
    CHECK(fsr_voltage_to_force(c, 50.0f) == 0.0f, "no load = 0 N");
    CHECK(fsr_voltage_to_force(c, 0.0f) == 0.0f, "below no load stays 0 N");
    CHECK(fabsf(fsr_voltage_to_force(c, 3100.0f) - 30.0f) < 0.01f, "rated point");
    CHECK(isfinite(fsr_voltage_to_force(c, 3300.0f)) && isfinite(fsr_voltage_to_force(c, 9999.0f)), "supply voltage stays finite");
    float last = -1.0f; bool rising = true;
    for (float mv = 60.0f; mv < 3200.0f; mv += 20.0f) { float n = fsr_voltage_to_force(c, mv); if (n <= last) rising = false; last = n; }
    CHECK(rising, "force rises with voltage");

    mock_ads1115_reset(); mock_adc_direct_reset();
    hal_ads1115_register_driver(mock_ads1115_get_interface()); hal_adc_direct_register_driver(mock_adc_direct_get_interface());
    hal_ads1115_init(&sys.ads1115); hal_adc_direct_init(&sys.direct_adc);
    mock_ads1115_set_channel_mv(0, 3100.0f);
    float mv = 0.0f;
    hal_ads1115_read_channel_mv(0, &mv);
    CHECK(mv == 3100.0f, "default ADS1115 range covers the full divider voltage");
    sys.fsr_calibration[2].max_voltage_mv = 10.0f;
    CHECK(fsr_sensors_init(&s, sys.fsr_calibration, on) == HAL_ERR_OUT_OF_RANGE, "bad calibration refused");
    system_config_get_default(&sys);
    CHECK(fsr_sensors_init(&s, sys.fsr_calibration, on) == HAL_OK, "init");
    for (uint8_t f = 0; f < 4; f++) mock_ads1115_set_channel_mv(f, 500.0f * (float)(f + 1));
    mock_adc_direct_set_voltage_mv(2500.0f);
    for (int i = 0; i < 4; i++) fsr_sensors_update(&s);
    bool all = true;
    for (int f = 0; f < 5; f++) if (!s.reading[f].valid || fabsf(s.reading[f].voltage_mv - 500.0f * (float)(f + 1)) > 0.5f) all = false;
    CHECK(all, "all five fingers read after four updates");

    grip_force_config_t gc = { 0.8f, 0.4f, 20.0f, 3 };
    CHECK(grip_force_init(&g, &gc) == HAL_OK, "grip init");
    CHECK(grip_force_set_target(&g, 20.0f) == HAL_ERR_OUT_OF_RANGE, "target at the limit refused");
    CHECK(grip_force_set_target(&g, 5.0f) == HAL_OK, "target 5 N");
    for (int f = 0; f < 5; f++) s.reading[f].force_n = 0.0f;
    s.reading[0].force_n = 0.9f; grip_force_update(&g, &s); CHECK(g.contact[0] && !g.contact[1], "contact at 0.9 N");
    s.reading[0].force_n = 0.5f; grip_force_update(&g, &s); CHECK(g.contact[0], "contact kept at 0.5 N");
    s.reading[0].force_n = 0.3f; grip_force_update(&g, &s); CHECK(!g.contact[0], "released at 0.3 N");
    s.reading[4].force_n = 21.0f;
    grip_force_update(&g, &s); grip_force_update(&g, &s); CHECK(!g.overgrip, "two ticks above the limit: not yet");
    grip_force_update(&g, &s); CHECK(g.overgrip, "third tick: over-grip");
    s.reading[4].valid = false; grip_force_update(&g, &s); CHECK(!g.overgrip, "invalid sensor not used");

    mock_ads1115_simulate_i2c_nack(true);
    for (int i = 0; i < 16; i++) fsr_sensors_update(&s);
    CHECK(!fsr_sensors_any_lost(&s) && s.reading[0].valid, "four failed reads per finger tolerated");
    for (int i = 0; i < 4; i++) fsr_sensors_update(&s);
    CHECK(fsr_sensors_any_lost(&s) && !s.reading[0].valid, "broken I2C: sensors lost");
    mock_ads1115_simulate_i2c_nack(false);
    for (int i = 0; i < 4; i++) fsr_sensors_update(&s);
    CHECK(!fsr_sensors_any_lost(&s), "sensors recovered");
}

/* ---------------------------------------------------------------- PID */
static void test_pid(void) {
    printf("[TEST] PID\n");
    pid_controller_t p;
    CHECK(pid_init(&p, -1.0f, 0.0f, 0.0f, 10.0f) == HAL_ERR_INVALID_ARG, "negative gain refused");
    CHECK(pid_init(&p, 2.0f, 0.0f, 0.0f, 100.0f) == HAL_OK, "init");
    CHECK(pid_update(&p, 10.0f, 0.0f, 0.01f) == 20.0f, "proportional");
    CHECK(pid_update(&p, 1000.0f, 0.0f, 0.01f) == 100.0f, "limited high");
    CHECK(pid_update(&p, -1000.0f, 0.0f, 0.01f) == -100.0f, "limited low");
    CHECK(pid_update(&p, 1.0f, 0.0f, 0.0f) == 0.0f && pid_update(&p, NAN, 0.0f, 0.01f) == 0.0f, "bad input gives 0");
    pid_init(&p, 0.0f, 10.0f, 0.0f, 5.0f);
    for (int i = 0; i < 10000; i++) pid_update(&p, 100.0f, 0.0f, 0.01f);
    CHECK(p.integral <= 5.0f, "no wind-up");
    pid_init(&p, 1.0f, 2.0f, 0.0f, 50.0f);
    float x = 0.0f;
    for (int i = 0; i < 2000; i++) x += (pid_update(&p, 10.0f, x, 0.01f) - 3.0f) * 0.01f;
    CHECK(fabsf(x - 10.0f) < 0.05f, "reaches the target despite a constant load");
}

/* ---------------------------------------------------------------- packets */
static void test_packets(void) {
    printf("[TEST] Packets\n");
    comm_parser_t c;
    comm_packet_t in = { COMM_MSG_VISION, 0, 2, { 1, 95 } }, out;
    uint8_t raw[COMM_MAX_PACKET];
    size_t n = 0;
    CHECK(comm_encode(&in, raw, 5, &n) == HAL_ERR_OUT_OF_RANGE, "buffer too small");
    in.length = 17; CHECK(comm_encode(&in, raw, sizeof raw, &n) == HAL_ERR_INVALID_ARG, "payload too long");
    in.length = 2;  CHECK(comm_encode(&in, raw, sizeof raw, &n) == HAL_OK && n == 9, "9-byte packet");
    comm_parser_init(&c);
    int got = 0;
    for (size_t i = 0; i < n; i++) got += comm_parser_push(&c, raw[i], &out);
    CHECK(got == 1 && out.type == COMM_MSG_VISION && out.payload[0] == 1 && out.payload[1] == 95, "round trip");

    int wrong = 0;                              /* every single-bit error must be caught */
    for (size_t bit = 0; bit < n * 8; bit++) {
        comm_parser_init(&c);
        for (size_t i = 0; i < n; i++) wrong += comm_parser_push(&c, i == bit / 8 ? raw[i] ^ (uint8_t)(1u << (bit % 8)) : raw[i], &out);
    }
    CHECK(wrong == 0, "72 single-bit errors rejected");

    comm_parser_init(&c);                       /* 1000 packets between noise, every 10th damaged */
    uint32_t noise = 1; int good = 0, order_ok = 1, expected = 0;
    for (int k = 0; k < 1000; k++) {
        for (int i = 0; i < k % 7; i++) { noise = noise * 1103515245u + 12345u; comm_parser_push(&c, (uint8_t)(noise >> 16), &out); }
        in.sequence = (uint8_t)k; in.payload[0] = (uint8_t)(k % 4);
        comm_encode(&in, raw, sizeof raw, &n);
        if (k % 10 == 9) raw[6] ^= 0x40; else expected++;
        for (size_t i = 0; i < n; i++) if (comm_parser_push(&c, raw[i], &out)) { good++; if (out.sequence != (uint8_t)k) order_ok = 0; }
    }
    CHECK(good >= expected - 20 && good <= expected, "at least 880 of 900 undamaged packets survive the noise");
    CHECK(order_ok, "never a wrong packet");
    CHECK(c.lost > 0, "lost packets counted");
}

/* ---------------------------------------------------------------- vision */
static void test_vision(void) {
    printf("[TEST] Object recognition\n");
    static uint8_t img[VISION_IMAGE_SIZE * VISION_IMAGE_SIZE];
    vision_result_t r;
    CHECK(vision_classify(NULL, sizeof img, &r) == HAL_ERR_INVALID_ARG, "NULL picture");
    CHECK(vision_classify(img, 100, &r) == HAL_ERR_INVALID_ARG, "wrong size");
    memset(img, 128, sizeof img);
    CHECK(vision_classify(img, sizeof img, &r) == HAL_OK && r.object == VISION_NONE, "blank picture = none");
    for (int k = 0; k < VISION_CLASS_COUNT; k++) {
        virtual_camera_draw(img, (vision_class_t)k);
        vision_classify(img, sizeof img, &r);
        CHECK(r.object == (vision_class_t)k && r.confidence_percent >= 70, vision_class_name((vision_class_t)k));
    }
    FILE *f = fopen("tests/data/vision_testset.bin", "rb");
    CHECK(f != NULL, "test pictures found (run from the repository root)");
    if (!f) return;
    int total = 0, same = 0, right = 0, label;
    while ((label = fgetc(f)) != EOF) {
        int python = fgetc(f);
        if (fread(img, 1, sizeof img, f) != sizeof img) break;
        vision_classify(img, sizeof img, &r);
        total++; same += (int)r.object == python; right += (int)r.object == label;
    }
    fclose(f);
    printf("       unseen generated pictures: %d of %d correct, %d of %d equal to Python\n", right, total, same, total);
    CHECK(total == 48 && same == total, "C and Python agree on every picture");
    CHECK(right >= 46, "at least 46 of 48 correct");
}

/* ---------------------------------------------------------------- safety */
static void test_safety(void) {
    printf("[TEST] Safety supervisor\n");
    safety_supervisor_t s;
    safety_inputs_t in;
    motor_channel_config_t mc = { 20000, 8, 95 };
    mock_safety_reset(); mock_motor_reset();
    hal_safety_register_driver(mock_safety_get_interface()); hal_motor_register_driver(mock_motor_get_interface());
    hal_safety_init(); hal_motor_init(0, &mc);
    memset(&in, 0, sizeof in);
    CHECK(safety_supervisor_init(&s, NAN, 3) == HAL_ERR_INVALID_ARG, "NaN cut-off refused");
    CHECK(safety_supervisor_init(&s, 9600.0f, 3) == HAL_OK, "init");
    safety_supervisor_update(&s, &in); CHECK(s.motion_allowed && s.warnings == 0, "normal");
    in.camera_lost = in.emg_lost = true;
    safety_supervisor_update(&s, &in);
    CHECK(s.motion_allowed && s.warnings == (SAFETY_WARN_CAMERA_LOST | SAFETY_WARN_EMG_LOST), "lost links only warn");
    in.camera_lost = in.emg_lost = false;
    static const struct { size_t field; fault_code_t code; } CASE[] = {
        { offsetof(safety_inputs_t, overgrip), FAULT_OVERGRIP_LIMIT },
        { offsetof(safety_inputs_t, finger_fault), FAULT_MOTOR_STALL },
        { offsetof(safety_inputs_t, force_sensor_lost), FAULT_SENSOR_LOST } };
    for (int i = 0; i < 3; i++) {
        bool *flag = (bool *)((char *)&in + CASE[i].field);
        motor_status_t m;
        hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 100);
        *flag = true; safety_supervisor_update(&s, &in);
        hal_motor_get_status(0, &m);
        CHECK(!s.motion_allowed && s.fault == CASE[i].code && m == MOTOR_STATUS_IDLE, "fault stops the motors");
        *flag = false; safety_supervisor_update(&s, &in);
        CHECK(!s.motion_allowed, "stays stopped after the cause is gone");
        CHECK(safety_supervisor_reset(&s, &in) == HAL_OK, "reset");
        safety_supervisor_update(&s, &in); CHECK(s.motion_allowed, "moves again after reset");
    }
    in.battery_known = true; in.battery_mv = 9000.0f;
    safety_supervisor_update(&s, &in); safety_supervisor_update(&s, &in);
    CHECK(s.motion_allowed, "a short battery dip is tolerated");
    safety_supervisor_update(&s, &in); CHECK(s.fault == FAULT_BATTERY_LOW, "low battery stops");
    CHECK(safety_supervisor_reset(&s, &in) == HAL_ERR_SAFETY_INTERLOCK, "no reset while the battery is low");
    in.battery_mv = 11000.0f; CHECK(safety_supervisor_reset(&s, &in) == HAL_OK, "reset with a good battery");
    hal_safety_trigger_estop(FAULT_HARDWARE_ESTOP); in.overgrip = true;
    safety_supervisor_update(&s, &in); CHECK(s.fault == FAULT_HARDWARE_ESTOP, "first cause is kept");
}

/* ---------------------------------------------------------------- complete hand */
static hand_app_t app;
static virtual_hand_t hand;
static hand_app_config_t cfg;
static uint32_t now;

static void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += HAND_APP_TICK_MS) {
        hand_app_step(&app, now);
        virtual_hand_step(&hand, HAND_APP_TICK_MS / 1000.0f);
        now += HAND_APP_TICK_MS;
    }
}
static hal_status_t start(void) { virtual_hand_init(&hand, &cfg); return hand_app_init(&app, &cfg); }
static void begin(uint32_t t0) {           /* fresh hand, brought to READY */
    now = t0;
    CHECK(start() == HAL_OK, "hand starts");
    run(4000);
    CHECK(app.state == HAND_READY, "hand ready after calibration and homing");
}
static void contract(void) { virtual_hand_contract(true); run(400); virtual_hand_contract(false); run(800); }
static hal_status_t cmd(hand_command_t c) { return hand_app_command(&app, c, now); }
static bool motors_off(void) {
    for (uint8_t f = 0; f < FINGER_COUNT; f++) { mock_motor_channel_state_t m; mock_motor_get_channel_state(f, &m); if (m.duty_cycle) return false; }
    return true;
}

static void test_hand(void) {
    printf("[TEST] Complete hand with the virtual hand\n");
    hand_app_default_config(&cfg);
    CHECK(hand_app_step(&app, 0) == HAL_ERR_NOT_INITIALIZED, "step before init refused");

    begin(0);
    bool open = true;
    for (int f = 0; f < 5; f++) if (hand.position[f] > 1.0f || app.finger[f].position > 1 || app.finger[f].position < -1) open = false;
    CHECK(open, "homing found the open end stop from an unknown position");
    virtual_hand_set_object(&hand, 0.5f, 0.08f);
    contract();
    CHECK(app.state == HAND_HOLDING && app.grip_used == VISION_NONE, "one contraction closes; no camera = default grip");
    bool held = true;
    for (int f = 0; f < 5; f++) if (hand.force_n[f] < 2.5f || hand.force_n[f] > 15.0f) held = false;
    CHECK(held, "all fingers hold with a safe force");
    run(5000); CHECK(app.state == HAND_HOLDING && motors_off(), "keeps holding, motors not driven");
    virtual_hand_contract(true); run(5000);
    CHECK(app.state == HAND_READY, "a long second contraction opens once and does not close again");
    virtual_hand_contract(false); run(500);

    for (int k = 0; k < VISION_CLASS_COUNT; k++) {
        virtual_hand_send_vision(&hand, (vision_class_t)k, 90); run(20);
        cmd(HAND_CMD_CLOSE);
        CHECK(app.grip_used == (vision_class_t)k, "camera selects the grip"); run(1500);
        CHECK(app.state == HAND_HOLDING, "grip finished"); cmd(HAND_CMD_OPEN); run(1500);
    }
    CHECK(hand.position[4] < 0.05f * hand.travel, "open again");
    virtual_hand_send_vision(&hand, VISION_CARD, 50); run(20); cmd(HAND_CMD_CLOSE);
    CHECK(app.grip_used == VISION_NONE, "uncertain camera result ignored"); run(1500); cmd(HAND_CMD_OPEN); run(1500);
    virtual_hand_send_vision(&hand, VISION_CARD, 90); run(2500); cmd(HAND_CMD_CLOSE);
    CHECK(app.grip_used == VISION_NONE, "old camera result ignored");
    CHECK(app.safety.warnings & SAFETY_WARN_CAMERA_LOST, "silent camera reported");
    run(50); cmd(HAND_CMD_OPEN); run(1500); CHECK(app.state == HAND_READY, "opening during closing");

    virtual_hand_set_object(&hand, -1.0f, 0.0f); cmd(HAND_CMD_CLOSE); run(2500);
    CHECK(app.state == HAND_HOLDING && hand.position[1] > 0.85f * hand.travel, "empty hand closes to the target position");
    cmd(HAND_CMD_OPEN); run(1500);
}

static void test_hand_faults(void) {
    printf("[TEST] Complete hand: injected faults\n");
    hand_app_default_config(&cfg);

    begin(0); cmd(HAND_CMD_CLOSE); run(150);
    CHECK(!motors_off(), "motors running"); cmd(HAND_CMD_STOP);
    CHECK(motors_off(), "stop command brakes at once"); run(20);
    CHECK(app.state == HAND_FAULT && app.safety.fault == FAULT_HARDWARE_ESTOP, "emergency stop latched");
    CHECK(cmd(HAND_CMD_CLOSE) == HAL_ERR_BUSY, "no movement in fault"); contract();
    CHECK(app.state == HAND_FAULT && motors_off(), "EMG cannot override the stop");
    CHECK(cmd(HAND_CMD_RESET) == HAL_OK, "reset"); run(2000); CHECK(app.state == HAND_READY, "homes and is ready again");

    begin(0); virtual_hand_set_object(&hand, 0.5f, 2.0f); cmd(HAND_CMD_CLOSE); run(1500);
    CHECK(app.safety.fault == FAULT_OVERGRIP_LIMIT && motors_off(), "very stiff object: over-grip stops the hand");

    begin(0); hand.encoder_reversed[2] = true; cmd(HAND_CMD_CLOSE); run(500);
    CHECK(app.finger[2].state == FINGER_STATE_FAULT_DIRECTION && app.state == HAND_FAULT, "swapped encoder wires found");
    CHECK(motors_off(), "all motors stopped");

    begin(0); cmd(HAND_CMD_CLOSE); run(2500); hand.jammed[1] = true; cmd(HAND_CMD_OPEN); run(1500);
    CHECK(app.finger[1].state == FINGER_STATE_FAULT_STALL && app.safety.fault == FAULT_MOTOR_STALL, "jammed finger while opening");
    hand.jammed[1] = false; CHECK(cmd(HAND_CMD_RESET) == HAL_OK, "reset after repair"); run(2000);
    CHECK(app.state == HAND_READY, "works again after repair");

    begin(0); hand.jammed[0] = true; cmd(HAND_CMD_CLOSE); run(2500);
    CHECK(app.state == HAND_HOLDING && motors_off(), "finger blocked while closing: its motor is switched off");

    begin(0); cmd(HAND_CMD_CLOSE); run(100); mock_ads1115_simulate_i2c_nack(true); run(400);
    CHECK(app.safety.fault == FAULT_SENSOR_LOST && motors_off(), "force sensors lost: stop");
    CHECK(cmd(HAND_CMD_RESET) == HAL_ERR_SAFETY_INTERLOCK, "no reset without force sensors");
    mock_ads1115_simulate_i2c_nack(false); run(100); CHECK(cmd(HAND_CMD_RESET) == HAL_OK, "reset once they are back");

    begin(0); virtual_hand_set_object(&hand, 0.5f, 0.08f); cmd(HAND_CMD_CLOSE); run(1500);
    mock_emg_set_scenario(MOCK_EMG_SCENARIO_INTERRUPTED); run(2000);
    CHECK(app.state == HAND_HOLDING && (app.safety.warnings & SAFETY_WARN_EMG_LOST), "electrode falls off: object is not dropped");
    CHECK(cmd(HAND_CMD_OPEN) == HAL_OK, "manual open still works");

    begin(0xFFFFFFFFu - 6000u); cmd(HAND_CMD_CLOSE); run(2500); cmd(HAND_CMD_OPEN); run(3000);
    CHECK(now < 6000u && app.state == HAND_READY, "millisecond counter overflow (49.7 days) is harmless");
}

static void test_hand_partial(void) {
    printf("[TEST] Partly built hands\n");
    hand_app_default_config(&cfg);
    for (int f = 0; f < 5; f++) { cfg.finger[f].has_encoder = false; cfg.finger[f].timeout_ms = 800; }
    begin(0); virtual_hand_set_object(&hand, 0.5f, 0.08f); cmd(HAND_CMD_CLOSE); run(1500);
    CHECK(app.state == HAND_HOLDING && hand.force_n[1] > 2.5f && hand.force_n[1] < 15.0f, "no encoders: force sensors stop the fingers");
    cmd(HAND_CMD_OPEN); run(1500); CHECK(app.state == HAND_READY && hand.position[1] == 0.0f, "no encoders: opens by time");

    hand_app_default_config(&cfg);
    for (int f = 1; f < 5; f++) cfg.finger_enabled[f] = false;
    for (int f = 0; f < 5; f++) cfg.fsr_enabled[f] = false;
    cfg.emg_enabled = cfg.servo_enabled = cfg.camera_enabled = false;
    now = 0; CHECK(start() == HAL_OK, "one motor and nothing else starts"); run(1500);
    CHECK(app.state == HAND_READY, "ready without EMG"); cmd(HAND_CMD_CLOSE); run(2500);
    CHECK(app.state == HAND_HOLDING && hand.position[0] > 700.0f && hand.position[1] == 0.3f * hand.travel, "only the connected finger moves");
    CHECK(cmd(HAND_CMD_CALIBRATE) == HAL_ERR_BUSY, "no EMG calibration without EMG");

    hand_app_default_config(&cfg);
    cfg.sys.servo.min_pulse_us = 3000;
    CHECK(start() != HAL_OK && strcmp(app.failed_part, "configuration") == 0, "bad settings refused and named");
    hand_app_default_config(&cfg); cfg.finger[3].travel_ticks = 0;
    CHECK(start() == HAL_ERR_OUT_OF_RANGE && strcmp(app.failed_part, "finger settings") == 0, "bad finger settings refused");
}

int main(void) {
    test_activation(); test_force(); test_pid(); test_packets(); test_vision(); test_safety();
    test_hand(); test_hand_faults(); test_hand_partial();
    printf("CHECKS: %d  PASSED: %d  FAILED: %d\n", s_pass + s_fail, s_pass, s_fail);
    return s_fail != 0;
}
