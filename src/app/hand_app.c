/** @file hand_app.c - see hand_app.h */
#include "app/hand_app.h"
#include <string.h>

hal_status_t hand_app_default_config(hand_app_config_t *cfg) {
    /* Closure per finger (thumb..pinky), force, speed, servo. Tune on the real hand. */
    static const hand_grip_t GRIP[VISION_CLASS_COUNT] = {
        { { 0.9f, 0.9f, 0.9f, 0.9f, 0.9f }, 3.0f, 90,  90.0f },   /* default: gentle full grip    */
        { { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }, 5.0f, 110, 90.0f },   /* cylinder: power grip         */
        { { 0.8f, 0.8f, 0.8f, 0.8f, 0.8f }, 4.0f, 100, 60.0f },   /* sphere: wide grip            */
        { { 0.9f, 0.9f, 0.0f, 0.0f, 0.0f }, 2.0f, 80,  120.0f }   /* card: thumb and index pinch  */
    };
    if (!cfg) return HAL_ERR_INVALID_ARG;
    memset(cfg, 0, sizeof *cfg);
    system_config_get_default(&cfg->sys);
    emg_activation_default_config(&cfg->activation);
    for (int f = 0; f < FINGER_COUNT; f++) {
        finger_default_config(&cfg->finger[f]);
        cfg->finger_enabled[f] = cfg->fsr_enabled[f] = true;
    }
    cfg->emg_enabled = cfg->servo_enabled = cfg->camera_enabled = true;
    cfg->mains_hz = 50.0;
    cfg->min_confidence = 70;
    cfg->vision_max_age_ms = 2000;
    memcpy(cfg->grip, GRIP, sizeof GRIP);
    return HAL_OK;
}

static bool any_ads(const hand_app_config_t *c) {
    return c->fsr_enabled[0] || c->fsr_enabled[1] || c->fsr_enabled[2] || c->fsr_enabled[3];
}

#define START(part, call) do { res = (call); if (res != HAL_OK) { a->failed_part = (part); return res; } } while (0)

static hal_status_t start_emg(hand_app_t *a) {
    hal_status_t res;
    emg_acq_config_t ac;
    emg_pipeline_config_t pc;
    double fs = (double)a->cfg.sys.emg.sampling_rate_hz;
    memset(&ac, 0, sizeof ac);
    ac.hal_config = a->cfg.sys.emg;
    ac.channel_count = 1;
    ac.timing_tolerance = 0.5f;
    ac.resync_samples = 3;
    ac.buffer = a->acq_buffer;
    ac.buffer_capacity = HAND_APP_EMG_BUFFER;
    START("EMG input", emg_acq_init(&a->acq, &ac));
    memset(&pc, 0, sizeof pc);
    pc.channel_count = 1;
    pc.fs_hz = fs;
    if (a->cfg.sys.emg.mode == EMG_MODE_CONDITIONED_ENVELOPE) {
        pc.mode = EMG_PROCESS_PRECONDITIONED;
    } else {
        pc.mode = EMG_PROCESS_RAW;
        pc.highpass_hz = 20.0; pc.highpass_q = 0.7071;
        pc.lowpass_hz = 0.35 * fs; pc.lowpass_q = 0.7071;
        pc.notch_enabled = a->cfg.mains_hz > 0.0;
        if (pc.notch_enabled) { pc.notch_hz = a->cfg.mains_hz; pc.notch_q = 10.0; }
        pc.prime_on_first_sample = true;
        pc.envelope_method = EMG_ENVELOPE_RMS;
        pc.window_len = HAND_APP_EMG_WINDOW;
        pc.resync_interval = 1000;
        pc.window_storage = a->emg_window;
        pc.window_storage_len = HAND_APP_EMG_WINDOW;
    }
    START("EMG filter", emg_pipeline_init(&a->pipeline, &pc));
    START("EMG activation", emg_activation_init(&a->activation, &a->cfg.activation));
    return HAL_OK;
}

hal_status_t hand_app_init(hand_app_t *a, const hand_app_config_t *cfg) {
    hal_status_t res;
    if (!a || !cfg) return HAL_ERR_INVALID_ARG;
    memset(a, 0, sizeof *a);
    a->cfg = *cfg;
    const system_config_t *sys = &a->cfg.sys;
    START("configuration", system_config_validate(sys));
    START("safety", hal_safety_init());
    for (uint8_t f = 0; f < FINGER_COUNT; f++) {
        if (!cfg->finger_enabled[f]) continue;
        START("motor", hal_motor_init(f, &sys->motors[f]));
        if (cfg->finger[f].has_encoder) START("encoder", hal_encoder_init(f, &sys->encoders[f]));
        START("finger settings", finger_init(&a->finger[f], f, &cfg->finger[f]));
    }
    START("safety settings", safety_supervisor_init(&a->safety, sys->safety.battery_low_voltage_cutoff_mv, 100));
    if (any_ads(cfg)) START("ADS1115", hal_ads1115_init(&sys->ads1115));
    if (cfg->fsr_enabled[FINGER_PINKY]) START("pinky ADC", hal_adc_direct_init(&sys->direct_adc));
    START("force calibration", fsr_sensors_init(&a->fsr, sys->fsr_calibration, cfg->fsr_enabled));
    grip_force_config_t gc = { 0.8f, 0.4f, sys->safety.max_safe_grip_force_n, 3 };
    for (int f = 0; f < FINGER_COUNT; f++)          /* the strictest limit wins */
        if (cfg->fsr_enabled[f] && sys->fsr_calibration[f].max_safe_force_n < gc.overgrip_n) gc.overgrip_n = sys->fsr_calibration[f].max_safe_force_n;
    START("force limits", grip_force_init(&a->force, &gc));
    for (int i = 0; i < VISION_CLASS_COUNT; i++) START("grip table", grip_force_set_target(&a->force, cfg->grip[i].force_n));
    if (cfg->servo_enabled) START("servo", hal_servo_init(&sys->servo));
    if (cfg->camera_enabled) START("camera link", hal_comm_init(&sys->comm));
    comm_parser_init(&a->parser);
    if (cfg->emg_enabled && (res = start_emg(a)) != HAL_OK) return res;
    a->state = HAND_CALIBRATING;
    a->initialized = true;
    return HAL_OK;
}

static void read_emg(hand_app_t *a, uint32_t elapsed_ms) {
    if (!a->cfg.emg_enabled) return;
    uint32_t due = a->cfg.sys.emg.sampling_rate_hz * elapsed_ms / 1000u, got = 0;
    if (a->cfg.emg_queued || due > HAND_APP_EMG_BUFFER) due = HAND_APP_EMG_BUFFER;  /* also catches up after a pause */
    emg_acq_poll(&a->acq, due, &got);        /* TIMEOUT only means "no more samples yet" */
    emg_acq_record_t rec;
    emg_pipeline_output_t out;
    bool valid = false;
    while (emg_acq_pop(&a->acq, &rec) == HAL_OK) {
        if (emg_pipeline_process(&a->pipeline, 0, rec.sample.voltage_mv, emg_acq_record_is_usable(&rec), &out) == HAL_OK && out.valid) {
            a->envelope = out.envelope;
            valid = true;
        }
    }
    emg_activation_update(&a->activation, a->envelope, valid, &a->muscle);
}

static void read_camera(hand_app_t *a, uint32_t now_ms) {
    if (!a->cfg.camera_enabled) return;
    uint8_t buf[64];
    size_t n = 0;
    comm_packet_t p;
    if (hal_comm_available(&n) != HAL_OK || n == 0 || hal_comm_read_bytes(buf, sizeof buf, &n, 0) != HAL_OK) n = 0;
    for (size_t i = 0; i < n; i++) {
        if (!comm_parser_push(&a->parser, buf[i], &p)) continue;
        a->link_ms = now_ms;
        a->link_seen = true;
        if (p.type == COMM_MSG_VISION && p.length == 2 && p.payload[0] < VISION_CLASS_COUNT && p.payload[1] <= 100) {
            a->vision.object = (vision_class_t)p.payload[0];
            a->vision.confidence_percent = p.payload[1];
            a->vision_ms = now_ms;
            a->vision_seen = true;
        }
    }
}

static void check_safety(hand_app_t *a, uint32_t now_ms) {
    safety_inputs_t *in = &a->safety_in;
    in->overgrip = a->force.overgrip;
    in->finger_fault = false;
    for (int f = 0; f < FINGER_COUNT; f++) if (finger_has_fault(&a->finger[f])) in->finger_fault = true;
    in->force_sensor_lost = fsr_sensors_any_lost(&a->fsr);
    in->camera_lost = a->cfg.camera_enabled && (!a->link_seen || now_ms - a->link_ms > a->cfg.sys.safety.comm_heartbeat_timeout_ms);
    in->emg_lost = a->cfg.emg_enabled && a->muscle.signal_lost;
    in->battery_known = a->cfg.read_battery_mv != NULL;
    in->battery_mv = in->battery_known ? a->cfg.read_battery_mv() : 0.0f;
    safety_supervisor_update(&a->safety, in);
}

static bool fingers_busy(const hand_app_t *a) {
    for (int f = 0; f < FINGER_COUNT; f++) if (finger_is_busy(&a->finger[f])) return true;
    return false;
}

static void start_homing(hand_app_t *a, uint32_t now_ms) {
    for (int f = 0; f < FINGER_COUNT; f++) if (a->cfg.finger_enabled[f]) finger_home(&a->finger[f], now_ms);
    a->state = HAND_HOMING;
}

static void start_closing(hand_app_t *a, uint32_t now_ms) {
    bool trusted = a->vision_seen && now_ms - a->vision_ms <= a->cfg.vision_max_age_ms &&
                   a->vision.confidence_percent >= a->cfg.min_confidence;
    a->grip_used = trusted ? a->vision.object : VISION_NONE;
    const hand_grip_t *g = &a->cfg.grip[a->grip_used];
    grip_force_set_target(&a->force, g->force_n);
    if (a->cfg.servo_enabled) hal_servo_set_angle(g->servo_deg);
    for (int f = 0; f < FINGER_COUNT; f++)
        if (a->cfg.finger_enabled[f]) finger_move(&a->finger[f], g->closure[f], g->duty, now_ms);
    a->state = HAND_CLOSING;
}

static void start_opening(hand_app_t *a, uint32_t now_ms) {
    for (int f = 0; f < FINGER_COUNT; f++)
        if (a->cfg.finger_enabled[f]) finger_move(&a->finger[f], 0.0f, a->cfg.finger[f].max_duty, now_ms);
    a->state = HAND_OPENING;
}

hal_status_t hand_app_step(hand_app_t *a, uint32_t now_ms) {
    if (!a) return HAL_ERR_INVALID_ARG;
    if (!a->initialized) return HAL_ERR_NOT_INITIALIZED;
    uint32_t elapsed = a->started ? now_ms - a->last_ms : HAND_APP_TICK_MS;
    a->last_ms = now_ms;
    a->started = true;

    read_emg(a, elapsed);
    fsr_sensors_update(&a->fsr);
    grip_force_update(&a->force, &a->fsr);
    read_camera(a, now_ms);
    check_safety(a, now_ms);

    if (!a->safety.motion_allowed) {
        for (int f = 0; f < FINGER_COUNT; f++) if (finger_is_busy(&a->finger[f])) finger_stop(&a->finger[f], true);
        a->state = HAND_FAULT;
        return HAL_OK;
    }
    for (int f = 0; f < FINGER_COUNT; f++)
        if (a->cfg.finger_enabled[f]) finger_update(&a->finger[f], a->fsr.reading[f].valid && a->force.target_reached[f], now_ms);

    bool toggle = a->cfg.emg_enabled && a->muscle.onset;
    switch (a->state) {
        case HAND_CALIBRATING: if (!a->cfg.emg_enabled || a->muscle.calibrated) start_homing(a, now_ms); break;
        case HAND_HOMING:      if (!fingers_busy(a)) a->state = HAND_READY; break;
        case HAND_READY:       if (toggle) start_closing(a, now_ms); break;
        case HAND_CLOSING:     if (toggle) start_opening(a, now_ms); else if (!fingers_busy(a)) a->state = HAND_HOLDING; break;
        case HAND_HOLDING:     if (toggle) start_opening(a, now_ms); break;
        case HAND_OPENING:     if (!fingers_busy(a)) a->state = HAND_READY; break;
        case HAND_FAULT:       break;   /* left only through HAND_CMD_RESET */
    }
    return HAL_OK;
}

hal_status_t hand_app_command(hand_app_t *a, hand_command_t cmd, uint32_t now_ms) {
    if (!a) return HAL_ERR_INVALID_ARG;
    if (!a->initialized) return HAL_ERR_NOT_INITIALIZED;
    switch (cmd) {
        case HAND_CMD_STOP: {
            hal_status_t res = hal_safety_trigger_estop(FAULT_HARDWARE_ESTOP);
            hal_motor_stop_all(true);            /* do not wait for the next tick */
            return res;
        }
        case HAND_CMD_RESET: {
            if (a->state != HAND_FAULT) return HAL_ERR_BUSY;
            hal_status_t res = safety_supervisor_reset(&a->safety, &a->safety_in);
            if (res != HAL_OK) return res;
            if (a->cfg.emg_enabled && !a->muscle.calibrated) a->state = HAND_CALIBRATING;
            else start_homing(a, now_ms);
            return HAL_OK;
        }
        case HAND_CMD_CLOSE:
            if (a->state != HAND_READY) return HAL_ERR_BUSY;
            start_closing(a, now_ms);
            return HAL_OK;
        case HAND_CMD_OPEN:
            if (a->state != HAND_CLOSING && a->state != HAND_HOLDING) return HAL_ERR_BUSY;
            start_opening(a, now_ms);
            return HAL_OK;
        case HAND_CMD_CALIBRATE:
            if (a->state != HAND_READY || !a->cfg.emg_enabled) return HAL_ERR_BUSY;
            a->state = HAND_CALIBRATING;
            memset(&a->muscle, 0, sizeof a->muscle);
            return emg_activation_init(&a->activation, &a->cfg.activation);
    }
    return HAL_ERR_INVALID_ARG;
}

const char *hand_state_name(hand_state_t s) {
    static const char *const N[] = { "CALIBRATING", "HOMING", "READY", "CLOSING", "HOLDING", "OPENING", "FAULT" };
    return (unsigned)s < sizeof N / sizeof N[0] ? N[s] : "?";
}

const char *hand_fault_name(fault_code_t f) {
    static const char *const N[] = { "none", "over-grip", "finger fault", "communication", "force sensor lost", "battery low", "emergency stop", "software" };
    return (unsigned)f < sizeof N / sizeof N[0] ? N[f] : "?";
}
