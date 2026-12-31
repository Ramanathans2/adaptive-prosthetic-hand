# Safety Functions and Their Limits

[Back to the complete hand](README.md) · [Main guide](../../README.md)

This page describes what the code does today. It is tested with simulated faults, never on real hardware. **This is not a certified medical device and nobody should wear it yet.**

## What stops the hand

The program checks these 100 times per second. A stop brakes all motors and stays active until an operator sends `r`.

| Cause | Reacts when |
|---|---|
| Emergency switch, or a broken wire to it | at once (interrupt), motors stop in the next step |
| Too much force | any finger above 20 N in 3 checks in a row |
| Finger fault | blocked while opening, turning the wrong way, or driver not answering |
| Force sensor lost | 5 failed reads in a row |
| Low battery | below 9.6 V for 1 s, if a battery pin is set |

The reset is refused while the switch is open, the force is too high, a force sensor is lost or the battery is low. After a reset the hand moves again, because it first looks for its open end stop.

## What only gives a warning

| Cause | Reason |
|---|---|
| Camera silent for 0.5 s | the default grip still works |
| No EMG for 0.5 s | opening the hand could drop the object |

## Other protections

- A pin set to `-1` is never driven.
- Motor power is limited to 95 % in the motor interface and to about 63 % (160 of 255) by the finger controller.
- Motor direction changes only after the drive is switched off (direct L293D wiring).
- The loop watchdog is enabled to restart the board if the program hangs. This was not tested.

## Limits you must know

- **No motor current is measured.** Stalls are found from missing encoder movement. The settings `motor_stall_current_ma` and `motor_stall_timeout_ms` exist but are not used by the control program.
- **The L293D is not protected by software** against high current. A fuse and a current check on the bench are needed.
- **Force values are approximate.** The code assumes a straight line between two calibration points, while real FSRs are curved. Each ADS1115 finger is read every 40 ms.
- **The final force overshoots the target**, because a moving finger needs time to stop. In the virtual hand, a 5 N target ended at up to 8.7 N.
- **Without force sensors there is no force limit.** Without an encoder there is no stall detection.
- **Software is not an emergency stop.** The switch must also cut the motor supply.

## Code and tests

[safety_supervisor.c](../../src/safety/safety_supervisor.c) · [grip_force.c](../../src/grip/grip_force.c) · [fsr_sensors.c](../../src/grip/fsr_sensors.c) · [esp32_io.c](../../src/drivers/esp32_io.c) · [test_hand_software.c](../../tests/test_hand_software.c) · [emergency stop circuit](../emergency_stop/README.md)
