/**
 * @file  encoder_demo.c
 * @brief Tracks SYNTHETIC encoder ticks for one finger through the real HAL code.
 * Exit code 0 = every step behaved as expected.
 */
#include <stdio.h>
#include "config/system_config.h"
#include "mock/mock_encoder.h"

#define EXPECT(expr, want) do { int got_ = (int)(expr); \
    printf("%-52s -> %d %s\n", #expr, got_, got_ == (int)(want) ? "(expected)" : "(UNEXPECTED)"); \
    if (got_ != (int)(want)) return 1; } while (0)

int main(void) {
    static const struct { const char *phase; int32_t delta; float velocity; int32_t total; } STEP[] = {
        { "rest",      0,    0.0f,   0 },
        { "closing", 120,  600.0f, 120 },
        { "closing", 120,  600.0f, 240 },
        { "holding",   0,    0.0f, 240 },
        { "opening",-120, -600.0f, 120 },
        { "opening",-120, -600.0f,   0 }
    };
    system_config_t cfg;
    encoder_state_t st;
    int32_t ticks = 0;

    EXPECT(system_config_get_default(&cfg), HAL_OK);
    EXPECT(hal_encoder_register_driver(mock_encoder_get_interface()), HAL_OK);
    EXPECT(hal_encoder_init(FINGER_INDEX, &cfg.encoders[FINGER_INDEX]), HAL_OK);

    printf("\nSYNTHETIC index-finger movement, 200 ms per step\n");
    printf("%-9s %7s %10s  direction\n", "phase", "ticks", "ticks/s");
    for (size_t i = 0; i < sizeof STEP / sizeof STEP[0]; i++) {
        mock_encoder_add_ticks(FINGER_INDEX, STEP[i].delta);
        mock_encoder_set_velocity(FINGER_INDEX, STEP[i].velocity);
        if (hal_encoder_get_state(FINGER_INDEX, &st) != HAL_OK || st.total_ticks != STEP[i].total) {
            printf("UNEXPECTED reading\n");
            return 1;
        }
        printf("%-9s %7ld %10.1f  %s\n", STEP[i].phase, (long)st.total_ticks, (double)st.velocity_ticks_per_sec,
               st.direction == ENCODER_DIR_FORWARD ? "FORWARD" : st.direction == ENCODER_DIR_REVERSE ? "REVERSE" : "STOPPED");
    }

    printf("\nReset and fault cases\n");
    mock_encoder_set_ticks(FINGER_INDEX, 999);
    EXPECT(hal_encoder_reset_count(FINGER_INDEX), HAL_OK);
    EXPECT(hal_encoder_get_ticks(FINGER_INDEX, &ticks), HAL_OK);
    printf("ticks after reset = %ld\n", (long)ticks);
    if (ticks != 0) return 1;
    EXPECT(hal_encoder_get_ticks(FINGER_THUMB, &ticks), HAL_ERR_NOT_INITIALIZED);
    EXPECT(hal_encoder_get_ticks(5, &ticks), HAL_ERR_INVALID_ARG);
    EXPECT(hal_encoder_deinit(FINGER_INDEX), HAL_OK);
    printf("DEMO RESULT: OK\n");
    return 0;
}
