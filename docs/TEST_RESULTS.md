# Test Results

[Back to the main guide](../README.md)

Real terminal output, recorded on 2026-12-31 on a Windows 11 PC with Python 3.14.3 and Zig 0.17.1.

## Summary

| Check | Input data | Passed | Rate |
|---|---|:---:|:---:|
| All interfaces and configuration | synthetic | 429 / 429 | 100 % |
| Motor control | synthetic | 124 / 124 | 100 % |
| EMG processing | synthetic | 311 / 311 | 100 % |
| **All C checks** | | **864 / 864** | **100 %** |
| Demo outputs equal to the saved files | synthetic | 13 / 13 | 100 % |
| C files compiled for ESP32-C6 and ESP32-CAM | - | 24 / 24 each | 100 % |
| Hardware test sketches compiled | - | 9 / 9 | 100 % |
| **Tests on real hardware** | - | **0 run** | **no result yet** |

**What this proves:** the written code behaves as designed on a PC, with simulated sensors and motors, and it compiles for both boards.

**What it does not prove:** that the circuits work, that real muscle signals are detected, or that the finished hand works. Those need [hardware tests](../diagnostics/README.md) and code that is [not written yet](../README.md#what-is-left-to-build).

## Repeat it yourself

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1
```

## Terminal output: C tests

```text
[PASS] python - python -> Python 3.14.3
[PASS] zig - Zig 0.17.1 (python -m ziglang)
[PASS] build test_c_hal_suite - native x86_64-windows-gnu, -Werror, UBSan trap
[PASS] run test_c_hal_suite - TOTAL C ASSERTIONS EVALUATED: 429; ASSERTIONS FAILED:            0
[PASS] build test_motor_control - native x86_64-windows-gnu, -Werror, UBSan trap
[PASS] run test_motor_control - CHECKS: 124  PASSED: 124  FAILED: 0
[PASS] build test_emg_processing - native x86_64-windows-gnu, -Werror, UBSan trap
[PASS] run test_emg_processing - CHECKS: 311  PASSED: 311  FAILED: 0
RESULT: PASS (part 'Tests' only, not the full check)
```

Output of the main test program:

```text
======================================================================
RUNNING C IMPLEMENTATION VERIFICATION SUITE (MOD-01 & MOD-02)
======================================================================
[TEST] Unregistered / uninitialised HAL behaviour...
[TEST] Central Hardware Configuration System (MOD-02)...
[TEST] EMG Interface & Mock Adapter (MOD-01 Subsystem A)...
[TEST] ADS1115 Interface & Mock Adapter (MOD-01 Subsystem B)...
[TEST] Direct ADC Interface & Mock Adapter (MOD-01 Subsystem C)...
[TEST] 5-Channel Motor Interface & Mock Adapter (MOD-01 Subsystem D)...
[TEST] 5-Channel Encoder Interface & Mock Adapter (MOD-01 Subsystem E)...
[TEST] MG90S Auxiliary Servo Interface (MOD-01 Subsystem F)...
[TEST] ESP32-CAM Camera Interface (MOD-01 Subsystem G)...
[TEST] Inter-Board Communication Interface (MOD-01 Subsystem H)...
[TEST] Safety & Fault Supervision Interface (MOD-01 Subsystem I)...
[TEST] Configuration: NULL, boundaries, NaN/Inf...
[TEST] EMG: NULLs, status, mode, custom waveform, lifecycle...
[TEST] ADS1115: raw path, bus states, bounds...
[TEST] Direct ADC: clamping, raw path, NULLs...
[TEST] Motor: duty limits, direction enum, bounds, lifecycle...
[TEST] Encoder: extremes, state, velocity, motor link, lifecycle...
[TEST] Servo: config validation, NaN/Inf, boundaries, pulse envelope...
[TEST] Camera: frame ownership, duplicate/invalid/after-shutdown release, patterns...
[TEST] Comm: TX path, NULLs, errors, FIFO wrap/overflow...
[TEST] Safety: fail-safe, escalation, E-stop priority, interlock...
======================================================================
TOTAL C ASSERTIONS EVALUATED: 429
ASSERTIONS PASSED:            429
ASSERTIONS FAILED:            0
======================================================================
```

## Terminal output: demos on synthetic data

```text
[PASS] run motor_demo [stdout] - identical to modules\motor_control\expected_output\motor_demo.txt (93 lines)
[PASS] run finger_close_open_sim [stdout] - identical to modules\motor_control\expected_output\finger_close_open_sim.txt (17 lines)
[PASS] run basic_usage [stdout] - identical to modules\motor_control\expected_output\basic_usage.txt (9 lines)
[PASS] run emg_demo [stdout] - identical to modules\emg_processing\expected_output\emg_demo.txt (54 lines)
[PASS] run emg_demo [emg_demo_rest.csv] - identical to modules\emg_processing\expected_output\emg_demo_rest.csv (1001 lines)
[PASS] run emg_demo [emg_demo_activity.csv] - identical to modules\emg_processing\expected_output\emg_demo_activity.csv (3001 lines)
[PASS] run basic_emg_usage [stdout] - identical to modules\emg_processing\expected_output\basic_emg_usage.txt (14 lines)
[PASS] run fsr_demo [stdout] - identical to modules\fsr_sensing\expected_output\fsr_demo.txt (31 lines)
[PASS] run encoder_demo [stdout] - identical to modules\encoder_feedback\expected_output\encoder_demo.txt (21 lines)
[PASS] run servo_demo [stdout] - identical to modules\servo_control\expected_output\servo_demo.txt (19 lines)
[PASS] run camera_demo [stdout] - identical to modules\camera_capture\expected_output\camera_demo.txt (26 lines)
[PASS] run comm_demo [stdout] - identical to modules\board_communication\expected_output\comm_demo.txt (18 lines)
[PASS] run estop_demo [stdout] - identical to modules\emergency_stop\expected_output\estop_demo.txt (22 lines)
RESULT: PASS (part 'Demos' only, not the full check)
```

## Terminal output: compiling for the ESP32 boards

```text
[PASS] python - python -> Python 3.14.3
[PASS] zig - Zig 0.17.1 (python -m ziglang)
[PASS] compile ESP32-C6 (RISC-V) - 24/24 objects, 0 warnings (-Werror); objects only, no firmware image
[PASS] compile ESP32-CAM (Xtensa) - 24/24 objects, 0 warnings (-Werror); objects only, no firmware image
RESULT: PASS (part 'Cross' only, not the full check)
```

The hardware sketches were compiled separately with arduino-cli 1.6.1 and ESP32 core 3.3.12, with all warnings on and none reported in the sketches.

## Synthetic data used

| Part | Data | Where |
|---|---|---|
| EMG | muscle bursts with 50/60 Hz hum, movement noise, clipping and gaps | [emg_synth.c](../modules/emg_processing/simulation/emg_synth.c), [rest CSV](../modules/emg_processing/expected_output/emg_demo_rest.csv), [activity CSV](../modules/emg_processing/expected_output/emg_demo_activity.csv) |
| Motors | simulated speed, current and stall | [mock_motor.c](../src/mock/mock_motor.c) |
| Force, encoder, servo, camera, link, E-stop | fixed test steps inside each demo | the `examples` folder of each part in [modules](../modules) |
