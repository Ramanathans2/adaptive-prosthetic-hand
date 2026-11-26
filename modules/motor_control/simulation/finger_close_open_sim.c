/**
 * @file    finger_close_open_sim.c
 * @module  Motor Control (MOD-07): time-stepped kinematic run
 * @brief   Drives the Index channel through a close -> hold -> open -> rest
 *          command profile in 100 ms steps, using the REAL HAL and REAL mock
 *          driver, and integrates the mock's SYNTHETIC shaft angle with
 *          mock_motor_step_physics().
 *
 * LIMITS OF THIS RUN: the mock is a kinematic model. Speed is proportional to
 * duty and changes instantly; there is no inertia, back-EMF, load or gearbox.
 * The angle is MOTOR SHAFT degrees from the mock (120 RPM at full duty is an
 * assumption), not finger joint angle. It demonstrates command sequencing and
 * stall handling. It is NOT a validated dynamic simulation.
 *
 * Expected output: modules/motor_control/expected_output/finger_close_open_sim.txt
 */

#include <stdio.h>
#include "hal/hal_motor.h"
#include "mock/mock_motor.h"

#define CH      1u      /* Index finger */
#define DT_S    0.1f    /* simulation step: 100 ms */

typedef struct {
    const char *phase;
    motor_direction_t dir;
    uint8_t duty;
    int steps;            /* number of 100 ms steps */
    int stall_at_step;    /* -1 = none; otherwise inject a SYNTHETIC stall at this step */
} segment_t;

static void print_row(float t, const char *phase) {
    mock_motor_channel_state_t s;
    motor_status_t st;
    mock_motor_get_channel_state(CH, &s);
    hal_motor_get_status(CH, &st);
    /* Print float round-off such as -0.00001 as 0.0 rather than "-0.0". */
    if (s.virtual_position_degrees > -0.05f && s.virtual_position_degrees < 0.05f) s.virtual_position_degrees = 0.0f;
    printf("%5.1f  %-6s %-7s %3u  %7.2f  %8.1f  %6.1f\n", (double)t, phase,
           st == MOTOR_STATUS_RUNNING ? "RUNNING" : st == MOTOR_STATUS_STALL ? "STALL" : "IDLE",
           (unsigned)s.duty_cycle, (double)s.virtual_speed_rpm,
           (double)s.virtual_position_degrees, (double)s.current_draw_ma);
}

int main(void) {
    const motor_channel_config_t cfg = { 20000, 8, 95 };
    const segment_t profile[] = {
        { "close", MOTOR_DIR_FORWARD, 153, 5, 3  },  /* 60 % duty; object contact -> stall at step 3 */
        { "hold",  MOTOR_DIR_BRAKE,     0, 3, -1 },  /* brake once stall is seen */
        { "open",  MOTOR_DIR_REVERSE, 153, 3, -1 },  /* 3 steps back = same travel as the close phase */
        { "rest",  MOTOR_DIR_COAST,     0, 2, -1 },
    };
    float t = 0.0f;

    hal_motor_register_driver(mock_motor_get_interface());
    hal_motor_init(CH, &cfg);
    printf("SYNTHETIC kinematic run, Index channel, dt = 100 ms\n");
    printf("t[s]   phase  status  duty  speed[rpm] shaft[deg] I[mA]\n");
    print_row(t, "start");

    for (unsigned seg = 0; seg < sizeof profile / sizeof profile[0]; seg++) {
        const segment_t *p = &profile[seg];
        if (hal_motor_set_speed(CH, p->dir, p->duty) != HAL_OK) {
            printf("command rejected in phase %s\n", p->phase);
            return 1;
        }
        for (int k = 0; k < p->steps; k++) {
            if (k == p->stall_at_step) mock_motor_inject_stall(CH, true);
            mock_motor_step_physics(DT_S);
            t += DT_S;
            print_row(t, p->phase);
            /* Supervisory reaction a future safety module would perform: */
            motor_status_t st;
            hal_motor_get_status(CH, &st);
            if (st == MOTOR_STATUS_STALL) {
                printf("       -> STALL detected: hal_motor_stop(%u, brake)\n", (unsigned)CH);
                hal_motor_stop(CH, true);
                mock_motor_inject_stall(CH, false);
                break;
            }
        }
    }
    hal_motor_deinit(CH);
    printf("end: channel deinitialised\n");
    return 0;
}
