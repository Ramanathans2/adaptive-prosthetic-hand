# 5-Channel Motor Driver Interface (moved)

The motor documentation now lives in the self-contained module package:

**→ [modules/motor_control/README.md](../../modules/motor_control/README.md)**

Quick reference (checked against [include/hal/hal_motor.h](../../include/hal/hal_motor.h)):

- Channels `0..4` = Thumb, Index, Middle, Ring, Pinky (`HAL_MOTOR_CHANNEL_COUNT` = 5).
- Directions: `MOTOR_DIR_COAST` (0), `MOTOR_DIR_FORWARD` (1), `MOTOR_DIR_REVERSE` (2), `MOTOR_DIR_BRAKE` (3). Any other value → `HAL_ERR_INVALID_ARG`.
- Duty is a `uint8_t` count. The HAL rejects values above the per-channel ceiling `floor((2^bits - 1) * max_duty_percent / 100)` (242 at 8-bit / 95 %) with `HAL_ERR_OUT_OF_RANGE`.
- Functions: `hal_motor_register_driver`, `hal_motor_init`, `hal_motor_set_direction`, `hal_motor_set_pwm`, `hal_motor_set_speed`, `hal_motor_stop`, `hal_motor_stop_all`, `hal_motor_get_status`, `hal_motor_deinit`.

**Verification evidence:** the native C tests [modules/motor_control/tests/test_motor_control.c](../../modules/motor_control/tests/test_motor_control.c) and [tests/test_c_hal_suite.c](../../tests/test_c_hal_suite.c), run by [tools/build_and_test.ps1](../../tools/build_and_test.ps1).
`tests/test_hal_motor.py` is a Python **behavioural model**. It does not execute the C implementation and is not evidence that the C code works.
