/** @file fsr_sensors.c - see fsr_sensors.h */
#include "grip/fsr_sensors.h"
#include <math.h>
#include <string.h>

static float conductance(float mv) {
    if (mv < 0.0f) mv = 0.0f;
    if (mv > 0.99f * FSR_SUPPLY_MV) mv = 0.99f * FSR_SUPPLY_MV; /* keep the divider equation finite */
    return mv / (FSR_SUPPLY_MV - mv);
}

float fsr_voltage_to_force(const fsr_calibration_record_t *cal, float mv) {
    float g0 = conductance(cal->min_voltage_mv), g1 = conductance(cal->max_voltage_mv);
    float f = cal->rated_force_n * (conductance(mv) - g0) / (g1 - g0);
    return f > 0.0f ? f : 0.0f;
}

hal_status_t fsr_sensors_init(fsr_sensors_t *s, const fsr_calibration_record_t cal[FINGER_COUNT], const bool enabled[FINGER_COUNT]) {
    if (!s || !cal || !enabled) return HAL_ERR_INVALID_ARG;
    memset(s, 0, sizeof *s);
    for (int f = 0; f < FINGER_COUNT; f++) {
        if (!(cal[f].max_voltage_mv > cal[f].min_voltage_mv) || !(cal[f].rated_force_n > 0.0f) ||
            !(cal[f].min_voltage_mv >= 0.0f) || !(cal[f].max_voltage_mv < FSR_SUPPLY_MV)) return HAL_ERR_OUT_OF_RANGE;
        s->cal[f] = cal[f];
        s->reading[f].enabled = enabled[f];
    }
    s->initialized = true;
    return HAL_OK;
}

static void store(fsr_sensors_t *s, uint8_t f, hal_status_t res, float mv) {
    fsr_reading_t *r = &s->reading[f];
    if (res != HAL_OK || !isfinite(mv)) {
        if (r->errors < FSR_MAX_READ_ERRORS) r->errors++;
        if (r->errors >= FSR_MAX_READ_ERRORS) r->valid = false;
        return;                                  /* a single glitch keeps the last value */
    }
    r->errors = 0;
    r->valid = true;
    r->voltage_mv = mv;
    r->force_n = fsr_voltage_to_force(&s->cal[f], mv);
}

hal_status_t fsr_sensors_update(fsr_sensors_t *s) {
    float mv = 0.0f;
    if (!s) return HAL_ERR_INVALID_ARG;
    if (!s->initialized) return HAL_ERR_NOT_INITIALIZED;
    for (int i = 0; i < ADS1115_CHANNEL_COUNT; i++) {
        uint8_t ch = s->next_ads;
        s->next_ads = (uint8_t)((ch + 1u) % ADS1115_CHANNEL_COUNT);
        if (!s->reading[ch].enabled) continue;
        hal_status_t res = hal_ads1115_read_channel_mv(ch, &mv);
        store(s, ch, res, mv);
        break;
    }
    if (s->reading[FINGER_PINKY].enabled) {
        hal_status_t res = hal_adc_direct_read_voltage_mv(&mv);
        store(s, FINGER_PINKY, res, mv);
    }
    return HAL_OK;
}

bool fsr_sensors_any_lost(const fsr_sensors_t *s) {
    if (!s || !s->initialized) return true;
    for (int f = 0; f < FINGER_COUNT; f++)
        if (s->reading[f].enabled && s->reading[f].errors >= FSR_MAX_READ_ERRORS) return true;
    return false;
}
