/**
 * @file    motor_demo.c
 * @module  Motor Control (MOD-07): guided software demonstration
 * @brief   Walks through 11 scenarios using SYNTHETIC commands sent to the REAL
 *          motor HAL (src/hal/hal_motor.c) bound to the REAL mock driver
 *          (src/mock/mock_motor.c). Prints what was commanded, what the HAL
 *          returned, and what the mock "hardware" recorded.
 *
 * No physical hardware is involved. Speeds and currents are SYNTHETIC values
 * from the mock model (src/mock/mock_motor.c), NOT N20 measurements.
 *
 * Build and run: tools/build_and_test.ps1 (or README §7 for the single command).
 * Expected output: modules/motor_control/expected_output/motor_demo.txt
 */

#include <stdio.h>
#include "hal/hal_motor.h"
#include "mock/mock_motor.h"

static const char *FINGER[HAL_MOTOR_CHANNEL_COUNT] = { "Thumb", "Index", "Middle", "Ring", "Pinky" };

static const char *status_name(hal_status_t s) {
    switch (s) {
        case HAL_OK:                  return "HAL_OK";
        case HAL_ERR_INVALID_ARG:     return "HAL_ERR_INVALID_ARG";
        case HAL_ERR_NOT_INITIALIZED: return "HAL_ERR_NOT_INITIALIZED";
        case HAL_ERR_OUT_OF_RANGE:    return "HAL_ERR_OUT_OF_RANGE";
        default:                      return "OTHER_ERROR";
    }
}

static const char *dir_name(motor_direction_t d) {
    switch (d) {
        case MOTOR_DIR_COAST:   return "COAST";
        case MOTOR_DIR_FORWARD: return "FORWARD";
        case MOTOR_DIR_REVERSE: return "REVERSE";
        case MOTOR_DIR_BRAKE:   return "BRAKE";
        default:                return "INVALID";
    }
}

static const char *motor_status_name(motor_status_t s) {
    switch (s) {
        case MOTOR_STATUS_IDLE:    return "IDLE";
        case MOTOR_STATUS_RUNNING: return "RUNNING";
        case MOTOR_STATUS_STALL:   return "STALL";
        default:                   return "FAULT";
    }
}

/* Print one channel's recorded mock state on a single line. */
static void show(uint8_t ch) {
    mock_motor_channel_state_t s;
    mock_motor_get_channel_state(ch, &s);
    printf("    ch%u %-6s dir=%-7s duty=%3u (%5.1f%%) status=%-7s speed=%7.2f rpm current=%6.1f mA\n",
           (unsigned)ch, FINGER[ch], dir_name(s.direction), (unsigned)s.duty_cycle,
           (double)s.duty_cycle * 100.0 / 255.0, motor_status_name(s.status),
           (double)s.virtual_speed_rpm, (double)s.current_draw_ma);
}

/* Print "call -> result" and return the result for further use. */
static hal_status_t report(const char *call, hal_status_t r) {
    printf("  %-48s -> %s\n", call, status_name(r));
    return r;
}

int main(void) {
    char call[96];
    const motor_channel_config_t cfg = { 20000, 8, 95 }; /* 20 kHz, 8-bit, 95 % ceiling */

    printf("=== MOTOR CONTROL DEMO (real HAL + mock driver, SYNTHETIC data) ===\n");

    printf("\n[1] Initialisation\n");
    report("hal_motor_register_driver(mock)", hal_motor_register_driver(mock_motor_get_interface()));
    for (uint8_t ch = 0; ch < HAL_MOTOR_CHANNEL_COUNT; ch++) {
        snprintf(call, sizeof call, "hal_motor_init(%u, {20000 Hz, 8 bit, 95 %%})", (unsigned)ch);
        report(call, hal_motor_init(ch, &cfg));
    }
    printf("  duty ceiling = floor(255 * 95 / 100) = 242 counts\n");

    printf("\n[2] Five independent channels (different command per finger)\n");
    {
        const motor_direction_t d[5] = { MOTOR_DIR_FORWARD, MOTOR_DIR_REVERSE, MOTOR_DIR_FORWARD,
                                         MOTOR_DIR_REVERSE, MOTOR_DIR_FORWARD };
        const uint8_t duty[5] = { 64, 96, 128, 160, 192 };
        for (uint8_t ch = 0; ch < 5; ch++) {
            snprintf(call, sizeof call, "hal_motor_set_speed(%u, %s, %u)", (unsigned)ch, dir_name(d[ch]), (unsigned)duty[ch]);
            report(call, hal_motor_set_speed(ch, d[ch], duty[ch]));
        }
        for (uint8_t ch = 0; ch < 5; ch++) show(ch);
        hal_motor_stop_all(false);
    }

    printf("\n[3] Forward direction (Index finger closes)\n");
    report("hal_motor_set_speed(1, FORWARD, 128)", hal_motor_set_speed(1, MOTOR_DIR_FORWARD, 128));
    show(1);

    printf("\n[4] Reverse direction (Index finger opens)\n");
    report("hal_motor_set_speed(1, REVERSE, 128)", hal_motor_set_speed(1, MOTOR_DIR_REVERSE, 128));
    show(1);

    printf("\n[5] Stop: coast (free-wheel) vs brake (short motor terminals)\n");
    report("hal_motor_stop(1, false)  /* coast */", hal_motor_stop(1, false));
    show(1);
    hal_motor_set_speed(1, MOTOR_DIR_FORWARD, 128);
    report("hal_motor_stop(1, true)   /* brake */", hal_motor_stop(1, true));
    show(1);

    printf("\n[6] PWM duty-cycle changes (Middle finger, forward ramp)\n");
    {
        const uint8_t ramp[] = { 0, 64, 128, 192, 242 };
        for (unsigned i = 0; i < sizeof ramp; i++) {
            snprintf(call, sizeof call, "hal_motor_set_speed(2, FORWARD, %u)", (unsigned)ramp[i]);
            report(call, hal_motor_set_speed(2, MOTOR_DIR_FORWARD, ramp[i]));
            show(2);
        }
    }

    printf("\n[7] Maximum duty-cycle enforcement (ceiling 242)\n");
    report("hal_motor_set_speed(2, FORWARD, 242)", hal_motor_set_speed(2, MOTOR_DIR_FORWARD, 242));
    report("hal_motor_set_speed(2, FORWARD, 243)", hal_motor_set_speed(2, MOTOR_DIR_FORWARD, 243));
    report("hal_motor_set_pwm(2, 255)", hal_motor_set_pwm(2, 255));
    printf("  channel state after the rejected commands (still 242):\n");
    show(2);
    hal_motor_stop(2, false);

    printf("\n[8] Invalid channel (only 0..4 exist)\n");
    report("hal_motor_set_speed(5, FORWARD, 100)", hal_motor_set_speed(5, MOTOR_DIR_FORWARD, 100));
    report("hal_motor_stop(255, true)", hal_motor_stop(255, true));
    report("hal_motor_init(7, &cfg)", hal_motor_init(7, &cfg));

    printf("\n[9] Invalid direction (enum value outside 0..3)\n");
    hal_motor_set_speed(3, MOTOR_DIR_FORWARD, 100);
    report("hal_motor_set_direction(3, (motor_direction_t)4)", hal_motor_set_direction(3, (motor_direction_t)4));
    report("hal_motor_set_speed(3, (motor_direction_t)9, 50)", hal_motor_set_speed(3, (motor_direction_t)9, 50));
    printf("  channel state after the rejected commands (unchanged):\n");
    show(3);
    hal_motor_stop(3, false);

    printf("\n[10] Error handling: stall, uninitialised channel, bad configuration\n");
    hal_motor_set_speed(4, MOTOR_DIR_FORWARD, 150);
    report("mock_motor_inject_stall(4, true)  /* SYNTHETIC fault */", mock_motor_inject_stall(4, true));
    {
        motor_status_t st;
        hal_motor_get_status(4, &st);
        printf("  hal_motor_get_status(4) reports %s\n", motor_status_name(st));
    }
    show(4);
    report("mock_motor_inject_stall(4, false)", mock_motor_inject_stall(4, false));
    show(4);
    report("hal_motor_deinit(0)", hal_motor_deinit(0));
    report("hal_motor_set_pwm(0, 50)   /* after deinit */", hal_motor_set_pwm(0, 50));
    {
        motor_channel_config_t bad = cfg; bad.max_duty_percent = 120;
        report("hal_motor_init(0, {.., max_duty_percent=120})", hal_motor_init(0, &bad));
    }
    report("hal_motor_init(0, &cfg)    /* recover */", hal_motor_init(0, &cfg));

    printf("\n[11] Safe shutdown\n");
    for (uint8_t ch = 0; ch < 5; ch++) hal_motor_set_speed(ch, MOTOR_DIR_FORWARD, 100);
    report("hal_motor_stop_all(true)   /* brake all */", hal_motor_stop_all(true));
    for (uint8_t ch = 0; ch < 5; ch++) show(ch);
    for (uint8_t ch = 0; ch < 5; ch++) {
        snprintf(call, sizeof call, "hal_motor_deinit(%u)", (unsigned)ch);
        report(call, hal_motor_deinit(ch));
    }
    report("hal_motor_set_speed(2, FORWARD, 10) /* after shutdown */", hal_motor_set_speed(2, MOTOR_DIR_FORWARD, 10));

    printf("\n=== DEMO COMPLETE ===\n");
    return 0;
}
