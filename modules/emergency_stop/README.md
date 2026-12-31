# Emergency Stop

[Back to the main guide](../../README.md)

Holds the emergency-stop state. Once triggered it stays latched until somebody resets it on purpose, and before start-up it reports STOP, which is the safe answer.

| Written | Tested on PC | Compiles for ESP32 | Tested on real hardware |
|:---:|:---:|:---:|:---:|
| Interface, simulated driver and real driver | Yes | Yes | **Not yet** |

## 1. Circuit

```mermaid
flowchart LR
    PIN["NPG Lite GPIO (TODO)<br/>internal pull-up on"] --- SW["Emergency switch, contact 1<br/>NORMALLY CLOSED"] --- GND["GND"]
    BAT["Fused battery rail"] --> SW2["Emergency switch, contact 2<br/>NORMALLY CLOSED"] --> VS["L293D pin 8<br/>motor supply"]
```

This is a **proposed** circuit for the electronics team to review. A normally closed contact makes a broken wire read as STOP. Contact 2 cuts the motor supply in hardware and must be rated for the motor current.

**Software alone is not an emergency stop.** If the processor freezes, only the hardware contact stops the motors.

*Conceptual wiring, not yet checked on a bench. TODO = the electronics team must confirm the pin.*

**Parts:** 1x emergency switch with two normally closed contacts, NPG Lite ESP32-C6

**Arduino libraries to install:** None

## 2. Code files

| Purpose | File |
|---|---|
| Interface | [hal_safety.h](../../src/hal/hal_safety.h), [hal_safety.c](../../src/hal/hal_safety.c) |
| Simulated driver | [mock_safety.c](../../src/mock/mock_safety.c) |
| Real driver | [esp32_io.c](../../src/drivers/esp32_io.c) |
| PC demo | [estop_demo.c](examples/estop_demo.c) |
| Hardware test | [diag_emergency_stop.ino](../../diagnostics/diag_emergency_stop/diag_emergency_stop.ino) |
| PC tests | [test_c_hal_suite.c](../../tests/test_c_hal_suite.c) |

## 3. Test it on your PC (no hardware)

**Synthetic data used:** Five simulated motors running, an E-stop press, an attempt to clear it the wrong way, then a proper reset.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\estop_demo.exe
```

Real captured output ([estop_demo.txt](expected_output/estop_demo.txt)). Negative numbers are error codes that the test expects:

```text
hal_safety_is_estop_active()                         -> 1 (expected)
system_config_get_default(&cfg)                      -> 0 (expected)
hal_safety_register_driver(mock_safety_get_interface()) -> 0 (expected)
hal_safety_init()                                    -> 0 (expected)
hal_safety_is_estop_active()                         -> 0 (expected)
hal_motor_register_driver(mock_motor_get_interface()) -> 0 (expected)
running_motors()                                     -> 5 (expected)

E-stop button pressed (SYNTHETIC)
hal_safety_trigger_estop(FAULT_HARDWARE_ESTOP)       -> 0 (expected)
hal_safety_is_estop_active()                         -> 1 (expected)
hal_motor_stop_all(true)                             -> 0 (expected)
running_motors()                                     -> 0 (expected)

The stop stays latched until it is reset on purpose
hal_safety_clear_fault(FAULT_HARDWARE_ESTOP)         -> -10 (expected)
hal_safety_is_estop_active()                         -> 1 (expected)
hal_safety_reset_estop()                             -> 0 (expected)
hal_safety_is_estop_active()                         -> 0 (expected)
running_motors()                                     -> 0 (expected)
hal_safety_deinit()                                  -> 0 (expected)
DEMO RESULT: OK
```

## 4. Test it on the real hardware

1. Wire the circuit above with the power off.
2. Open the hardware test sketch, replace each `-1` pin with your confirmed pin, and upload it. Full steps: [diagnostics/README.md](../../diagnostics/README.md).
3. Open the Serial Monitor at 115200 baud.

**What you should see:** It starts in `STOP latched`. Send `r` to get `READY`. Pressing the switch, or pulling its wire, must print `STOP latched` at once, and a reset must be refused while it is pressed.

*This is the designed behaviour. No hardware run has been recorded yet.*

## 5. In the complete hand

The [safety supervisor](../../src/safety/safety_supervisor.c) stops the motors by itself on too much force, a blocked finger, a lost force sensor or a low battery.

**Left for the hardware team:** Confirm the pin and the switch, and prove that contact 2 really cuts the motor supply. See the [handover guide](../../docs/HANDOVER_GUIDE.md).
