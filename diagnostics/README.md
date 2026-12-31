# Hardware Test Sketches

[Back to the main guide](../README.md)

One small Arduino program per part of the hand. Use them to prove the wiring one circuit at a time, before uploading the complete program.

> **Status:** all 9 sketches compile without warnings (Arduino ESP32 core 3.3.12, arduino-cli 1.6.1, 2026-12-31). **None has been run on real hardware yet.**

| Order | Sketch | Board to select | Circuit | Pass when |
|:---:|---|---|---|---|
| 1 | [diag_emergency_stop](diag_emergency_stop/diag_emergency_stop.ino) | ESP32C6 Dev Module | [emergency_stop](../modules/emergency_stop/README.md) | pressing or unplugging prints `STOP latched` |
| 2 | [diag_fsr_5channel](diag_fsr_5channel/diag_fsr_5channel.ino) | ESP32C6 Dev Module | [fsr_sensing](../modules/fsr_sensing/README.md) | each finger's voltage rises when pressed |
| 3 | [diag_encoder_tracking](diag_encoder_tracking/diag_encoder_tracking.ino) | ESP32C6 Dev Module | [encoder_feedback](../modules/encoder_feedback/README.md) | counts up one way, down the other |
| 4 | [diag_servo_sweep](diag_servo_sweep/diag_servo_sweep.ino) | ESP32C6 Dev Module | [servo_control](../modules/servo_control/README.md) | smooth 60-120 degree sweep, no buzzing |
| 5 | [diag_motor_directional](diag_motor_directional/diag_motor_directional.ino) | ESP32C6 Dev Module | [motor_control](../modules/motor_control/HARDWARE_CONNECTIONS.md) | forward, brake, reverse, coast; L293D stays cool |
| 6 | [diag_camera_capture](diag_camera_capture/diag_camera_capture.ino) | AI Thinker ESP32-CAM | [camera_capture](../modules/camera_capture/README.md) | recognisable picture in text |
| 7 | [diag_interboard_comm_cam](diag_interboard_comm_cam/diag_interboard_comm_cam.ino) then [diag_interboard_comm_main](diag_interboard_comm_main/diag_interboard_comm_main.ino) | AI Thinker ESP32-CAM, then ESP32C6 Dev Module | [board_communication](../modules/board_communication/README.md) | `good 1000 ... PASS` |
| 8 | [diag_emg_benchmark](diag_emg_benchmark/diag_emg_benchmark.ino) | ESP32C6 Dev Module | [emg_processing](../modules/emg_processing/HARDWARE_CONNECTIONS.md) | RMS at least 3x baseline when contracting |

## What to install

1. **Arduino IDE 2**: <https://www.arduino.cc/en/software>
2. **ESP32 board package**: in Arduino IDE open *Boards Manager*, search `esp32`, install **esp32 by Espressif Systems**, version 3.3.12.

That is all. `Wire` and `esp_camera` come with the board package, so there is nothing to add in the Library Manager.

## Upload a sketch, step by step

1. **Check the power first**, with a multimeter and no boards connected: 5.0 V and 3.3 V rails, common GND ([checklist](../docs/HARDWARE_INTEGRATION_GUIDE.md)).
2. Wire **only** the circuit for this sketch, with the power off.
3. Open the `.ino` file in Arduino IDE.
4. Replace every `-1` pin at the top with your confirmed GPIO number. Until you do, the sketch does nothing and prints a reminder.
5. Choose the board from the table (*Tools > Board > esp32*) and its port (*Tools > Port*).
6. Press **Upload**. For the ESP32-CAM, connect `IO0` to GND while uploading, then remove it and press reset.
7. Open the **Serial Monitor** at **115200 baud**. If an ESP32-C6 prints nothing, set *Tools > USB CDC On Boot > Enabled* and upload again.
8. Compare with the "Pass when" column and save the output as your test record.

## Safety

- **Motors:** use a current-limited bench supply. The L293D allows about 600 mA continuous, and a stalled N20 may draw more. The motor starts only after you send `g`; sending anything stops it.
- **EMG electrodes on a person:** battery power only. For the Serial Monitor use a laptop unplugged from its charger.
- **Never** put more than 3.3 V on an ESP32 pin.
- Do not test on a person wearing the hand. These sketches do not contain the safety supervisor of the complete program.

## Why Arduino here?

These are small bench tests that are easy to read and change. When they pass, continue with the complete program in the [handover guide](../docs/HANDOVER_GUIDE.md). Its drivers use native ESP-IDF functions ([ADR-002](../docs/decisions/ADR-002-arduino-library-packaging.md)).
