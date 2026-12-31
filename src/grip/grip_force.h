/**
 * @file  grip_force.h
 * @brief Contact, "gripped firmly enough" and over-grip decisions (MOD-06).
 */
#ifndef GRIP_FORCE_H
#define GRIP_FORCE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "grip/fsr_sensors.h"

typedef struct {
    float    contact_n;            /**< force that counts as touching                     */
    float    release_n;            /**< force below which contact is lost (< contact_n)   */
    float    overgrip_n;           /**< force that must never be exceeded                 */
    uint32_t overgrip_ticks;       /**< ticks in a row above it before the alarm          */
} grip_force_config_t;

typedef struct {
    grip_force_config_t cfg;
    float    target_n;             /**< finger stops closing at this force                */
    bool     contact[FINGER_COUNT];
    bool     target_reached[FINGER_COUNT];
    bool     overgrip;             /**< true while the alarm condition lasts              */
    float    max_force_n;
    uint32_t over_ticks;
    bool     initialized;
} grip_force_t;

hal_status_t grip_force_init(grip_force_t *g, const grip_force_config_t *cfg);
/** target_n must lie between contact_n and overgrip_n. */
hal_status_t grip_force_set_target(grip_force_t *g, float target_n);
hal_status_t grip_force_update(grip_force_t *g, const fsr_sensors_t *s);

#ifdef __cplusplus
}
#endif
#endif
