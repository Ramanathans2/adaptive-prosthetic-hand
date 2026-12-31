/** @file grip_force.c - see grip_force.h */
#include "grip/grip_force.h"
#include <string.h>

hal_status_t grip_force_init(grip_force_t *g, const grip_force_config_t *cfg) {
    if (!g || !cfg || cfg->overgrip_ticks == 0) return HAL_ERR_INVALID_ARG;
    if (!(cfg->release_n > 0.0f) || !(cfg->contact_n > cfg->release_n) || !(cfg->overgrip_n > cfg->contact_n)) return HAL_ERR_OUT_OF_RANGE;
    memset(g, 0, sizeof *g);
    g->cfg = *cfg;
    g->target_n = cfg->contact_n;
    g->initialized = true;
    return HAL_OK;
}

hal_status_t grip_force_set_target(grip_force_t *g, float target_n) {
    if (!g) return HAL_ERR_INVALID_ARG;
    if (!g->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!(target_n >= g->cfg.contact_n && target_n < g->cfg.overgrip_n)) return HAL_ERR_OUT_OF_RANGE;
    g->target_n = target_n;
    return HAL_OK;
}

hal_status_t grip_force_update(grip_force_t *g, const fsr_sensors_t *s) {
    if (!g || !s) return HAL_ERR_INVALID_ARG;
    if (!g->initialized || !s->initialized) return HAL_ERR_NOT_INITIALIZED;
    g->max_force_n = 0.0f;
    for (int f = 0; f < FINGER_COUNT; f++) {
        const fsr_reading_t *r = &s->reading[f];
        float n = (r->enabled && r->valid) ? r->force_n : 0.0f;
        g->contact[f] = n >= (g->contact[f] ? g->cfg.release_n : g->cfg.contact_n);
        g->target_reached[f] = n >= g->target_n;
        if (n > g->max_force_n) g->max_force_n = n;
    }
    g->over_ticks = g->max_force_n > g->cfg.overgrip_n ? g->over_ticks + 1u : 0u;
    g->overgrip = g->over_ticks >= g->cfg.overgrip_ticks;
    return HAL_OK;
}
