/**
 * @file  hand_demo.c
 * @brief Runs the COMPLETE hand program against the virtual hand for 24 simulated seconds.
 * Everything is SYNTHETIC. The same scenario runs on the ESP32 in simulation mode.
 * Exit code 0 = the hand went through the expected states.
 */
#include <stdio.h>
#include <string.h>
#include "sim/virtual_hand.h"

int main(void) {
    static hand_app_t app;
    static virtual_hand_t hand;
    static const hand_state_t EXPECTED[] = { HAND_CALIBRATING, HAND_HOMING, HAND_READY, HAND_CLOSING, HAND_HOLDING,
        HAND_OPENING, HAND_READY, HAND_CLOSING, HAND_HOLDING, HAND_OPENING, HAND_FAULT, HAND_HOMING, HAND_READY };
    const size_t steps = sizeof EXPECTED / sizeof EXPECTED[0];
    hand_app_config_t cfg;
    size_t next = 0;
    int last = -1;

    hand_app_default_config(&cfg);
    virtual_hand_init(&hand, &cfg);
    if (hand_app_init(&app, &cfg) != HAL_OK) { printf("init failed: %s\n", app.failed_part); return 1; }

    printf("COMPLETE HAND, SYNTHETIC RUN (position in %% closed, force in newton)\n");
    printf("t[s]   state        EMG[mV]  thumb       index       middle      ring        pinky\n");
    for (uint32_t t = 0; t < 24000; t += HAND_APP_TICK_MS) {
        const char *event = virtual_hand_scenario(&hand, &app, t);
        if (event) printf("       >> %s\n", event);
        hand_app_step(&app, t);
        virtual_hand_step(&hand, HAND_APP_TICK_MS / 1000.0f);
        bool changed = (int)app.state != last;
        if (changed) {
            if (next >= steps || EXPECTED[next] != app.state) { printf("UNEXPECTED state %s\n", hand_state_name(app.state)); return 1; }
            next++;
            last = (int)app.state;
        }
        if (changed || t % 2000 == 0) {
            printf("%5.2f  %-11s %8.1f", t / 1000.0, hand_state_name(app.state), (double)app.envelope);
            for (int f = 0; f < FINGER_COUNT; f++)
                printf("  %3.0f%% %4.1fN", (double)(100.0f * hand.position[f] / hand.travel), (double)hand.force_n[f]);
            if (app.state == HAND_FAULT) printf("  [%s]", hand_fault_name(app.safety.fault));
            if (app.state == HAND_CLOSING) printf("  [grip: %s]", vision_class_name(app.grip_used));
            printf("\n");
        }
    }
    if (next != steps) { printf("UNEXPECTED end after %u states\n", (unsigned)next); return 1; }
    printf("DEMO RESULT: OK\n");
    return 0;
}
