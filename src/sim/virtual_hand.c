/** @file virtual_hand.c - see virtual_hand.h */
#include "sim/virtual_hand.h"
#include "mock/mock_adc_direct.h"
#include "mock/mock_ads1115.h"
#include "mock/mock_comm.h"
#include "mock/mock_emg.h"
#include "mock/mock_encoder.h"
#include "mock/mock_motor.h"
#include "mock/mock_safety.h"
#include "mock/mock_servo.h"
#include <string.h>

#define FULL_SPEED   3600.0f  /* ticks per second at full duty, no load */
#define STALL_FORCE  40.0f    /* newton at full duty                    */
#define LAG_S        0.04f

void virtual_hand_init(virtual_hand_t *v, const hand_app_config_t *cfg) {
    memset(v, 0, sizeof *v);
    mock_adc_direct_reset(); mock_ads1115_reset(); mock_comm_reset(); mock_emg_reset();
    mock_encoder_reset(); mock_motor_reset(); mock_safety_reset(); mock_servo_reset();
    hal_adc_direct_register_driver(mock_adc_direct_get_interface());
    hal_ads1115_register_driver(mock_ads1115_get_interface());
    hal_comm_register_driver(mock_comm_get_interface());
    hal_emg_register_driver(mock_emg_get_interface());
    hal_encoder_register_driver(mock_encoder_get_interface());
    hal_motor_register_driver(mock_motor_get_interface());
    hal_safety_register_driver(mock_safety_get_interface());
    hal_servo_register_driver(mock_servo_get_interface());
    v->travel = (float)cfg->finger[0].travel_ticks;
    for (int f = 0; f < FINGER_COUNT; f++) {
        v->position[f] = 0.3f * v->travel;
        v->cal[f] = cfg->sys.fsr_calibration[f];
    }
    virtual_hand_set_object(v, -1.0f, 0.0f);
}

void virtual_hand_set_object(virtual_hand_t *v, float closure, float stiffness) {
    for (int f = 0; f < FINGER_COUNT; f++) v->object_at[f] = closure < 0.0f ? -1.0f : closure * v->travel;
    v->stiffness = stiffness;
}

/* Inverse of the force model in fsr_sensors.c. */
static float force_to_mv(const fsr_calibration_record_t *c, float n) {
    float g0 = c->min_voltage_mv / (FSR_SUPPLY_MV - c->min_voltage_mv);
    float g1 = c->max_voltage_mv / (FSR_SUPPLY_MV - c->max_voltage_mv);
    float g = g0 + (g1 - g0) * n / c->rated_force_n;
    return FSR_SUPPLY_MV * g / (1.0f + g);
}

void virtual_hand_step(virtual_hand_t *v, float dt_s) {
    for (uint8_t f = 0; f < FINGER_COUNT; f++) {
        mock_motor_channel_state_t m;
        mock_motor_get_channel_state(f, &m);
        float power = (float)m.duty_cycle / 255.0f;
        float dir = m.direction == MOTOR_DIR_FORWARD ? 1.0f : m.direction == MOTOR_DIR_REVERSE ? -1.0f : 0.0f;
        float wanted = dir * power * FULL_SPEED;
        if (dir > 0.0f && v->force_n[f] > 0.0f) {           /* the object slows the motor down */
            float load = v->force_n[f] / (STALL_FORCE * power + 0.001f);
            wanted *= load < 1.0f ? 1.0f - load : 0.0f;
        }
        v->velocity[f] += (wanted - v->velocity[f]) * dt_s / (LAG_S + dt_s);
        if (dir == 0.0f && m.direction == MOTOR_DIR_BRAKE) v->velocity[f] = 0.0f;
        if (v->jammed[f]) v->velocity[f] = 0.0f;
        float old = v->position[f];
        v->position[f] += v->velocity[f] * dt_s;
        if (v->position[f] < 0.0f) { v->position[f] = 0.0f; v->velocity[f] = 0.0f; }
        if (v->position[f] > v->travel) { v->position[f] = v->travel; v->velocity[f] = 0.0f; }
        int32_t ticks = (int32_t)v->position[f] - (int32_t)old;
        mock_encoder_add_ticks(f, v->encoder_reversed[f] ? -ticks : ticks);

        float depth = v->object_at[f] >= 0.0f ? v->position[f] - v->object_at[f] : 0.0f;
        v->force_n[f] = depth > 0.0f ? depth * v->stiffness : 0.0f;
        float mv = force_to_mv(&v->cal[f], v->force_n[f]);
        if (f < ADS1115_CHANNEL_COUNT) mock_ads1115_set_channel_mv(f, mv);
        else mock_adc_direct_set_voltage_mv(mv);
    }
}

void virtual_hand_send_vision(virtual_hand_t *v, vision_class_t object, uint8_t confidence) {
    comm_packet_t p;
    uint8_t raw[COMM_MAX_PACKET];
    size_t n = 0;
    memset(&p, 0, sizeof p);
    p.type = COMM_MSG_VISION;
    p.sequence = v->link_sequence++;
    p.length = 2;
    p.payload[0] = (uint8_t)object;
    p.payload[1] = confidence;
    if (comm_encode(&p, raw, sizeof raw, &n) == HAL_OK) mock_comm_inject_rx_bytes(raw, n);
}

void virtual_hand_contract(bool on) {
    mock_emg_set_scenario(on ? MOCK_EMG_SCENARIO_CONTRACTION : MOCK_EMG_SCENARIO_RESTING);
}

void virtual_camera_draw(uint8_t *gray, vision_class_t object) {
    for (int y = 0; y < VISION_IMAGE_SIZE; y++)
        for (int x = 0; x < VISION_IMAGE_SIZE; x++) {
            float u = (float)(x - 48), w = (float)(y - 48), light = 0.0f;
            if (object == VISION_CYLINDER && u * u < 144.0f && w * w < 1296.0f) light = 1.0f - 0.5f * u * u / 144.0f;
            if (object == VISION_SPHERE && u * u + w * w < 576.0f) light = 1.0f - 0.5f * (u * u + w * w) / 576.0f;
            if (object == VISION_CARD && u * u < 1156.0f && w * w < 169.0f) light = 1.0f;
            gray[y * VISION_IMAGE_SIZE + x] = (uint8_t)(90.0f + 80.0f * light + (float)((x * 7 + y * 13) % 5));
        }
}

const char *virtual_hand_scenario(virtual_hand_t *v, hand_app_t *a, uint32_t now_ms) {
    uint32_t t = now_ms % 24000u;
    vision_class_t seen = t < 11000u ? VISION_CYLINDER : VISION_CARD;
    if (t % 200u == 0u) virtual_hand_send_vision(v, seen, 95);
    switch (t) {
        case 0:     virtual_hand_set_object(v, 0.5f, 0.08f); return "virtual bottle placed in the hand (camera: cylinder)";
        case 5000:  virtual_hand_contract(true);  return "muscle contracts -> close";
        case 5500:  virtual_hand_contract(false); return "muscle relaxes (the hand must keep holding)";
        case 9000:  virtual_hand_contract(true);  return "muscle contracts -> open";
        case 9500:  virtual_hand_contract(false); return NULL;
        case 11000: virtual_hand_set_object(v, 0.6f, 0.08f); return "virtual card placed in the hand (camera: card)";
        case 13000: virtual_hand_contract(true);  return "muscle contracts -> pinch";
        case 13500: virtual_hand_contract(false); return NULL;
        case 16000: virtual_hand_contract(true);  return "muscle contracts -> open";
        case 16080: hand_app_command(a, HAND_CMD_STOP, now_ms); return "EMERGENCY STOP pressed";
        case 16500: virtual_hand_contract(false); return NULL;
        case 19000: return hand_app_command(a, HAND_CMD_RESET, now_ms) == HAL_OK ? "operator resets the emergency stop" : "reset refused";
        default:    return NULL;
    }
}
