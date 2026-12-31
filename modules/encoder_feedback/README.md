# Motor Encoder Feedback

[Back to the main guide](../../README.md)

Counts the pulses from the encoder on each finger motor, giving position (ticks), speed (ticks per second) and direction.

| Written | Tested on PC | Compiles for ESP32 | Tested on real hardware |
|:---:|:---:|:---:|:---:|
| Interface, simulated driver and real driver | Yes | Yes | **Not yet** |

## 1. Circuit

```mermaid
flowchart LR
    subgraph N20["N20 motor connector, encoder wires"]
        V["VCC"]
        G["GND"]
        A["EN1 = encoder output A"]
        B["EN2 = encoder output B"]
    end
    P["Encoder supply<br/>3.3 V or 5 V: TODO, EQ-8"] --> V
    G --- GND["Common GND"]
    A --> LA["Level shifter<br/>only if output is above 3.3 V"] --> PA["NPG Lite GPIO (TODO)"]
    B --> LB["Level shifter<br/>only if output is above 3.3 V"] --> PB["NPG Lite GPIO (TODO)"]
```

| N20 wire | To | GPIO |
|---|---|---|
| `VCC` | encoder supply | - |
| `GND` | common GND | - |
| `EN1` | input pin A | TODO |
| `EN2` | input pin B | TODO |

**The N20 wires `EN1`/`EN2` are encoder outputs. Do not connect them to the L293D enable pins**, even though the names look alike.

*Conceptual wiring, not yet checked on a bench. TODO = the electronics team must confirm the pin.*

**Parts:** N20 motor with encoder (5 in the full hand, 1 for the test), NPG Lite ESP32-C6, level shifter if the encoder runs at 5 V

**Arduino libraries to install:** None

## 2. Code files

| Purpose | File |
|---|---|
| Interface | [hal_encoder.h](../../src/hal/hal_encoder.h), [hal_encoder.c](../../src/hal/hal_encoder.c) |
| Simulated driver | [mock_encoder.c](../../src/mock/mock_encoder.c) |
| Real driver | [esp32_io.c](../../src/drivers/esp32_io.c) |
| PC demo | [encoder_demo.c](examples/encoder_demo.c) |
| Hardware test | [diag_encoder_tracking.ino](../../diagnostics/diag_encoder_tracking/diag_encoder_tracking.ino) |
| PC tests | [test_c_hal_suite.c](../../tests/test_c_hal_suite.c) |

## 3. Test it on your PC (no hardware)

**Synthetic data used:** One index-finger close, hold and open cycle, a counter reset, and requests for wrong or unused channels.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\encoder_demo.exe
```

Real captured output ([encoder_demo.txt](expected_output/encoder_demo.txt)). Negative numbers are error codes that the test expects:

```text
system_config_get_default(&cfg)                      -> 0 (expected)
hal_encoder_register_driver(mock_encoder_get_interface()) -> 0 (expected)
hal_encoder_init(FINGER_INDEX, &cfg.encoders[FINGER_INDEX]) -> 0 (expected)

SYNTHETIC index-finger movement, 200 ms per step
phase       ticks    ticks/s  direction
rest            0        0.0  STOPPED
closing       120      600.0  FORWARD
closing       240      600.0  FORWARD
holding       240        0.0  STOPPED
opening       120     -600.0  REVERSE
opening         0     -600.0  REVERSE

Reset and fault cases
hal_encoder_reset_count(FINGER_INDEX)                -> 0 (expected)
hal_encoder_get_ticks(FINGER_INDEX, &ticks)          -> 0 (expected)
ticks after reset = 0
hal_encoder_get_ticks(FINGER_THUMB, &ticks)          -> -3 (expected)
hal_encoder_get_ticks(5, &ticks)                     -> -2 (expected)
hal_encoder_deinit(FINGER_INDEX)                     -> 0 (expected)
DEMO RESULT: OK
```

## 4. Test it on the real hardware

1. Wire the circuit above with the power off.
2. Open the hardware test sketch, replace each `-1` pin with your confirmed pin, and upload it. Full steps: [diagnostics/README.md](../../diagnostics/README.md).
3. Open the Serial Monitor at 115200 baud.

**What you should see:** Turning the shaft one way counts up, the other way counts down. One full turn of the output shaft shows the real ticks per turn of your motor. If the direction is backwards, swap the A and B pins. `missed steps` should stay at 0.

*This is the designed behaviour. No hardware run has been recorded yet.*

## 5. In the complete hand

[finger_control.c](../../src/motion/finger_control.c) uses the encoders for closed-loop movement. The real driver counts with interrupts, so all five encoders work the same way.

**Left for the hardware team:** Confirm the pins and the encoder voltage, measure `CONF_FINGER_TRAVEL_TICKS`, and check that no counts are lost at full speed. See the [handover guide](../../docs/HANDOVER_GUIDE.md).
