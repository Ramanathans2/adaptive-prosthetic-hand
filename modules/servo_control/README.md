# Servo Control (MG90S)

[Back to the main guide](../../README.md)

Moves the auxiliary MG90S servo to an angle, and refuses any angle or pulse outside the safe range.

| Written | Tested on PC | Compiles for ESP32 | Tested on real hardware |
|:---:|:---:|:---:|:---:|
| Interface, simulated driver and real driver | Yes | Yes | **Not yet** |

## 1. Circuit

```mermaid
flowchart LR
    V5["5 V buck converter"] --> SV["Servo red: 5 V"]
    GND["Common GND"] --- SG["Servo brown: GND"]
    GPIO["Signal GPIO (TODO, EQ-6)"] --> SS["Servo orange: signal<br/>50 Hz pulses"]
    GND --- MCU["NPG Lite GND"]
```

| Servo wire | To | GPIO |
|---|---|---|
| Red | 5 V rail (never a GPIO or the 3.3 V rail) | - |
| Brown | common GND | - |
| Orange | signal pin | TODO |

Wire colours are the usual ones for this servo. Check yours before powering it.

*Conceptual wiring, not yet checked on a bench. TODO = the electronics team must confirm the pin.*

**Parts:** 1x MG90S servo, 5 V buck converter, NPG Lite ESP32-C6

**Arduino libraries to install:** None (uses the PWM built into the ESP32 board package)

## 2. Code files

| Purpose | File |
|---|---|
| Interface | [hal_servo.h](../../src/hal/hal_servo.h), [hal_servo.c](../../src/hal/hal_servo.c) |
| Simulated driver | [mock_servo.c](../../src/mock/mock_servo.c) |
| Real driver | [esp32_motor.c](../../src/drivers/esp32_motor.c) |
| PC demo | [servo_demo.c](examples/servo_demo.c) |
| Hardware test | [diag_servo_sweep.ino](../../diagnostics/diag_servo_sweep/diag_servo_sweep.ino) |
| PC tests | [test_c_hal_suite.c](../../tests/test_c_hal_suite.c) |

## 3. Test it on your PC (no hardware)

**Synthetic data used:** A sweep from 15 to 165 degrees, then two unsafe angles and one unsafe pulse.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\servo_demo.exe
```

Real captured output ([servo_demo.txt](expected_output/servo_demo.txt)). Negative numbers are error codes that the test expects:

```text
system_config_get_default(&cfg)                      -> 0 (expected)
hal_servo_register_driver(mock_servo_get_interface()) -> 0 (expected)
hal_servo_init(&cfg.servo)                           -> 0 (expected)

SYNTHETIC sweep, allowed travel 15-165 deg
   angle  pulse[us]
    15.0        666
    45.0       1000
    90.0       1500
   135.0       2000
   165.0       2333
    90.0       1500

Unsafe commands are refused
hal_servo_set_angle(5.0f)                            -> -7 (expected)
hal_servo_set_angle(175.0f)                          -> -7 (expected)
hal_servo_set_pulse_us(3000)                         -> -7 (expected)
hal_servo_deinit()                                   -> 0 (expected)
DEMO RESULT: OK
```

## 4. Test it on the real hardware

1. Wire the circuit above with the power off.
2. Open the hardware test sketch, replace each `-1` pin with your confirmed pin, and upload it. Full steps: [diagnostics/README.md](../../diagnostics/README.md).
3. Open the Serial Monitor at 115200 baud.

**What you should see:** After you send `g`, the servo moves slowly between 60 and 120 degrees and returns to 90. Buzzing or binding means the range is too wide: stop and narrow it.

*This is the designed behaviour. No hardware run has been recorded yet.*

## 5. In the complete hand

The complete hand moves the servo to a set angle for each grip.

**Left for the hardware team:** Confirm the signal pin (EQ-6) and calibrate the pulse limits for the real servo. See the [handover guide](../../docs/HANDOVER_GUIDE.md).
