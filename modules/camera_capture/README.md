# Camera Capture (ESP32-CAM)

[Back to the main guide](../../README.md)

Takes 96x96 grayscale pictures on the ESP32-CAM. They are the input for object recognition.

| Written | Tested on PC | Compiles for ESP32 | Tested on real hardware |
|:---:|:---:|:---:|:---:|
| Interface, simulated driver and real driver | Yes | Yes | **Not yet** |

## 1. Circuit

```mermaid
flowchart LR
    V5["5 V buck converter"] --> C5["ESP32-CAM 5V"]
    GND["Common GND"] --- CG["ESP32-CAM GND"]
    OV["OV2640 sensor"] ---|"ribbon cable"| CAM["ESP32-CAM board"]
    USB["USB-serial programmer<br/>(only while uploading/testing)"] -->|"TX to U0R, RX to U0T, GND"| CAM
```

| ESP32-CAM pin | To | When |
|---|---|---|
| `5V`, `GND` | 5 V rail, common GND | always |
| `U0R` (GPIO3) | programmer TX | uploading and Serial Monitor |
| `U0T` (GPIO1) | programmer RX | uploading and Serial Monitor |
| `IO0` | GND | **only while uploading**; remove it and press reset to run |

The camera pins inside the board are fixed. The sketch uses the AI-Thinker map; confirm that this is your board variant.

*Conceptual wiring, not yet checked on a bench. TODO = the electronics team must confirm the pin.*

**Parts:** 1x ESP32-CAM with OV2640, USB-serial programmer (3.3 V logic), 5 V supply

**Arduino libraries to install:** `esp_camera` (included in the ESP32 board package)

## 2. Code files

| Purpose | File |
|---|---|
| Interface | [hal_camera.h](../../src/hal/hal_camera.h), [hal_camera.c](../../src/hal/hal_camera.c) |
| Simulated driver | [mock_camera.c](../../src/mock/mock_camera.c) |
| Real driver | [esp32_camera.c](../../src/drivers/esp32_camera.c) |
| PC demo | [camera_demo.c](examples/camera_demo.c) |
| Hardware test | [diag_camera_capture.ino](../../diagnostics/diag_camera_capture/diag_camera_capture.ino) |
| PC tests | [test_c_hal_suite.c](../../tests/test_c_hal_suite.c) |

## 3. Test it on your PC (no hardware)

**Synthetic data used:** A computer-made checkerboard picture, then a double release and a dropped frame.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\camera_demo.exe
```

Real captured output ([camera_demo.txt](expected_output/camera_demo.txt)). Negative numbers are error codes that the test expects:

```text
system_config_get_default(&cfg)                      -> 0 (expected)
hal_camera_register_driver(mock_camera_get_interface()) -> 0 (expected)
hal_camera_init(&cfg.camera)                         -> 0 (expected)
hal_camera_capture_frame(&frame)                     -> 0 (expected)

frame: 96 x 96, 9216 bytes, grayscale (SYNTHETIC checkerboard)
..##..##..##..##..##..##
##..##..##..##..##..##..
..##..##..##..##..##..##
##..##..##..##..##..##..
..##..##..##..##..##..##
##..##..##..##..##..##..
..##..##..##..##..##..##
##..##..##..##..##..##..
..##..##..##..##..##..##
##..##..##..##..##..##..
..##..##..##..##..##..##
##..##..##..##..##..##..

Frame ownership and fault cases
hal_camera_capture_frame(&second)                    -> -6 (expected)
hal_camera_release_frame(frame)                      -> 0 (expected)
hal_camera_release_frame(frame)                      -> -2 (expected)
hal_camera_capture_frame(&second)                    -> -5 (expected)
hal_camera_deinit()                                  -> 0 (expected)
DEMO RESULT: OK
```

## 4. Test it on the real hardware

1. Wire the circuit above with the power off.
2. Open the hardware test sketch, replace each `-1` pin with your confirmed pin, and upload it. Full steps: [diagnostics/README.md](../../diagnostics/README.md).
3. Open the Serial Monitor at 115200 baud.

**What you should see:** A new picture drawn with text characters about every 2 seconds. Covering the lens makes the mean brightness drop. `esp_camera_init failed` usually means the ribbon cable, the supply or the board variant.

*This is the designed behaviour. No hardware run has been recorded yet.*

## 5. In the complete hand

[Object recognition](../object_recognition/README.md) uses these pictures.

**Left for the hardware team:** Check the picture from the real camera, then take training photos. See the [handover guide](../../docs/HANDOVER_GUIDE.md).
