# Grip Selection, Holding and Motor Management

[Back to the complete hand](README.md) · [Main guide](../../README.md)

This page describes what the code does today, tested with the virtual hand only.

## 1. Choosing the grip

The ESP32-CAM classifies the picture up to five times per second and sends the result with its confidence. When the hand starts closing, it uses that result only if it is at most 2 s old and at least 70 % confident. Otherwise it uses the gentle default grip.

| Object | Fingers | How far closed | Stop force per finger | Speed (0-255) | Servo |
|---|---|:---:|:---:|:---:|:---:|
| default | all | 90 % | 3 N | 90 | 90° |
| cylinder | all | 100 % | 5 N | 110 | 90° |
| sphere | all | 80 % | 4 N | 100 | 60° |
| card | thumb, index | 90 % | 2 N | 80 | 120° |

The grip is chosen once per closing and does not change while holding. The table is `GRIP` in [hand_app.c](../../src/app/hand_app.c). All values are starting values.

## 2. Adapting to the object

Each finger moves on its own and stops at the **first** of these events:

1. its force sensor reaches the stop force,
2. it stops moving for 0.25 s, so something blocks it,
3. it reaches its target position,
4. its time limit runs out (3 s).

This is why the fingers settle at different positions around an uneven object.

## 3. Grasp retention: partly implemented

| Behaviour | State |
|---|---|
| Keeps holding after the muscle relaxes | Implemented |
| Keeps holding if the EMG or camera signal is lost | Implemented |
| Detects that an object slips | **Not available** |
| Tightens again if the grip gets weaker | **Not available** |
| Mechanical (bistable) lock | **Not available**, [proposed](../../docs/LIMITATIONS_AND_FUTURE_WORK.md) |

While holding, the motors are braked, not driven. Holding strength therefore depends on motor braking and gearbox friction, and must be measured on the real hand.

## 4. Motor management

| Situation | Motor |
|---|---|
| Moving | driven, starting softly; the encoder controls the position |
| Target reached or object held | drive stops, brake on |
| Open end stop found | off, turning freely |
| Fault or emergency stop | brake on |

So a motor is driven only while its finger moves. There is **no** sleep mode, no measured power saving and no automatic switch-off of the supply. The L293D itself still draws current while braking.

The start-up movement (HOMING) opens every finger slowly to its end stop and sets that point as zero. A finger without an encoder runs for a fixed time instead.

## Code

[hand_app.c](../../src/app/hand_app.c) · [finger_control.c](../../src/motion/finger_control.c) · [closed_loop_pid.c](../../src/motion/closed_loop_pid.c) · [grip_force.c](../../src/grip/grip_force.c) · [tinyml_vision.c](../../src/vision/tinyml_vision.c)

Tests: [test_hand_software.c](../../tests/test_hand_software.c). Example run: [hand_demo.txt](expected_output/hand_demo.txt).
