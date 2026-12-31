# Smart Adaptive Prosthetic Hand

Embedded software for a five-finger prosthetic hand. Muscle signals (EMG) will tell the hand when to close, fingertip sensors will limit the grip, and a camera will recognise the object.

This page is the guide: what to buy, how to wire it, what to install, what to run, and what result to expect.

## Project status

| | Status |
|---|---|
| Software checks on PC, with synthetic data | **864 of 864 pass (100 %)**, [see the terminal output](docs/TEST_RESULTS.md) |
| Code compiled for ESP32-C6 and ESP32-CAM | Yes, no warnings |
| Hardware test programs | 9 written, all compile |
| Tested on real hardware | **Not yet** |
| Complete hand firmware | **Not written yet**, see [what is left](#what-is-left-to-build) |

The 100 % means every software check written so far passes on a PC. It does not mean that the finished hand works.

## Find your part

Each part has its own folder with its circuit, code, libraries, test data and output.

| # | Part | Guide and circuit | Main code | Test on PC | Output | Test on hardware |
|:---:|---|---|---|---|---|---|
| 1 | Muscle signal (EMG) | [guide](modules/emg_processing/README.md), [circuit](modules/emg_processing/HARDWARE_CONNECTIONS.md) | [src/emg](src/emg) | [emg_demo.c](modules/emg_processing/simulation/emg_demo.c) | [output](modules/emg_processing/expected_output/emg_demo.txt) | [diag_emg_benchmark](diagnostics/diag_emg_benchmark/diag_emg_benchmark.ino) |
| 2 | Finger motors | [guide](modules/motor_control/README.md), [circuit](modules/motor_control/HARDWARE_CONNECTIONS.md) | [hal_motor.c](src/hal/hal_motor.c) | [motor_demo.c](modules/motor_control/simulation/motor_demo.c) | [output](modules/motor_control/expected_output/motor_demo.txt) | [diag_motor_directional](diagnostics/diag_motor_directional/diag_motor_directional.ino) |
| 3 | Fingertip force (FSR) | [guide and circuit](modules/fsr_sensing/README.md) | [hal_ads1115.c](src/hal/hal_ads1115.c), [hal_adc_direct.c](src/hal/hal_adc_direct.c) | [fsr_demo.c](modules/fsr_sensing/examples/fsr_demo.c) | [output](modules/fsr_sensing/expected_output/fsr_demo.txt) | [diag_fsr_5channel](diagnostics/diag_fsr_5channel/diag_fsr_5channel.ino) |
| 4 | Motor encoders | [guide and circuit](modules/encoder_feedback/README.md) | [hal_encoder.c](src/hal/hal_encoder.c) | [encoder_demo.c](modules/encoder_feedback/examples/encoder_demo.c) | [output](modules/encoder_feedback/expected_output/encoder_demo.txt) | [diag_encoder_tracking](diagnostics/diag_encoder_tracking/diag_encoder_tracking.ino) |
| 5 | Servo | [guide and circuit](modules/servo_control/README.md) | [hal_servo.c](src/hal/hal_servo.c) | [servo_demo.c](modules/servo_control/examples/servo_demo.c) | [output](modules/servo_control/expected_output/servo_demo.txt) | [diag_servo_sweep](diagnostics/diag_servo_sweep/diag_servo_sweep.ino) |
| 6 | Camera | [guide and circuit](modules/camera_capture/README.md) | [hal_camera.c](src/hal/hal_camera.c) | [camera_demo.c](modules/camera_capture/examples/camera_demo.c) | [output](modules/camera_capture/expected_output/camera_demo.txt) | [diag_camera_capture](diagnostics/diag_camera_capture/diag_camera_capture.ino) |
| 7 | Link between boards | [guide and circuit](modules/board_communication/README.md) | [hal_comm.c](src/hal/hal_comm.c) | [comm_demo.c](modules/board_communication/examples/comm_demo.c) | [output](modules/board_communication/expected_output/comm_demo.txt) | [main](diagnostics/diag_interboard_comm_main/diag_interboard_comm_main.ino), [camera](diagnostics/diag_interboard_comm_cam/diag_interboard_comm_cam.ino) |
| 8 | Emergency stop | [guide and circuit](modules/emergency_stop/README.md) | [hal_safety.c](src/hal/hal_safety.c) | [estop_demo.c](modules/emergency_stop/examples/estop_demo.c) | [output](modules/emergency_stop/expected_output/estop_demo.txt) | [diag_emergency_stop](diagnostics/diag_emergency_stop/diag_emergency_stop.ino) |

File names tell you what a file is: `hal_*` is the interface, `mock_*` the simulated driver, `*_demo` a PC demo, `test_*` a PC test, and `diag_*` a hardware test.

## Step 1: Components

| Component | Qty | Used for |
|---|:---:|---|
| NPG Lite ESP32-C6 board | 1 | main controller and EMG input |
| ESP32-CAM with OV2640 | 1 | camera |
| N20 geared DC motor with encoder | 5 | one per finger |
| L293D motor driver IC | 3 | driving the motors |
| MG90S servo | 1 | auxiliary movement |
| FSR force sensor | 5 | one per fingertip |
| ADS1115 ADC module | 1 | reading four FSRs |
| 10 kohm resistor | 5 | FSR voltage dividers |
| 18650 Li-ion cell | 6 | battery |
| Buck converter | 2 | 5 V and 3.3 V rails |
| 3S BMS, charger, fuse, main switch | 1 set | battery protection |
| EMG electrodes | 6 + 1 reference | muscle signal |
| Emergency switch, two normally closed contacts | 1 | proposed, see [emergency stop](modules/emergency_stop/README.md) |

Ratings and open questions: [HARDWARE_REFERENCE.md](docs/HARDWARE_REFERENCE.md).

## Step 2: Circuit

```mermaid
flowchart LR
    BAT["6x 18650 battery<br/>+ BMS + fuse + switch"] --> B5["Buck 5 V"]
    BAT --> B3["Buck 3.3 V"]
    BAT -->|"motor supply, pin 8"| L293["3x L293D"]
    B5 -->|"logic supply, pin 16"| L293
    B5 --> CAM["ESP32-CAM"]
    B5 --> SERVO["MG90S servo"]
    B3 --> ADS["ADS1115"]
    B3 --> FSR["5x FSR + 10 kohm"]
    B3 --> C6["NPG Lite ESP32-C6"]
    ELEC["EMG electrodes"] --> C6
    FSR -->|"4 fingers"| ADS -->|"I2C"| C6
    FSR -->|"pinky, ADC"| C6
    C6 -->|"direction + PWM"| L293 --> MOT["5x N20 motors"]
    MOT -->|"encoder A/B"| C6
    C6 -->|"PWM (board TODO)"| SERVO
    CAM <-->|"UART"| C6
    ESTOP["Emergency switch"] --> C6
```

All GND points are connected together. Detailed wiring for each part is linked in the table above.

**The GPIO numbers are not final.** The full hand needs about 27 to 33 signals, more than the main chip can comfortably provide, so the electronics team must first choose the pins and possibly an expander: [decision sheet](docs/ELECTRONICS_DECISION_SHEET.md). The hardware tests avoid this problem by testing one part at a time.

## Step 3: Install the software

**For the PC tests (Windows):**

| Install | Version used | How |
|---|---|---|
| Python | 3.14.3 | <https://www.python.org/downloads/>, tick "Add to PATH" |
| Zig C compiler | 0.17.1 | `python -m pip install ziglang==0.17.1` |

**For the hardware tests:**

| Install | Version used | How |
|---|---|---|
| Arduino IDE 2 | current | <https://www.arduino.cc/en/software> |
| ESP32 board package | 3.3.12 | Boards Manager, "esp32 by Espressif Systems" |
| `Wire`, `esp_camera` | included | nothing to install |

The C code itself uses only the standard C library.

## Step 4: Run the tests on your PC

```powershell
git clone https://github.com/Ramanathans2/adaptive-prosthetic-hand.git
cd adaptive-prosthetic-hand
python -m pip install ziglang==0.17.1
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1
```

The last line should be `RESULT: PASS`. Without the ESP32 board package, the two ESP32 compile steps show `SKIP`; that is fine.

To save time, run the parts in separate terminals by adding `-Part Tests`, `-Part Demos`, `-Part Cross` or `-Part Checks`.

Example result, a simulated finger closing until it touches an object, stopping, then opening ([full file](modules/motor_control/expected_output/finger_close_open_sim.txt)):

```text
  0.3  close  RUNNING 153    72.00     129.6   106.5
  0.4  close  STALL   153     0.00     129.6   950.0
       -> STALL detected: hal_motor_stop(1, brake)
  0.5  hold   IDLE      0     0.00     129.6     0.0
```

EMG filtering on synthetic muscle data, drawn from the C program's output:

![Synthetic EMG before and after filtering](modules/emg_processing/images/emg_demo_filtering.svg)

## Step 5: Test on the real hardware

1. Measure the 5 V and 3.3 V rails before connecting any board.
2. Follow [diagnostics/README.md](diagnostics/README.md), one circuit at a time, in the order given there.
3. In each sketch, replace the `-1` pins with your confirmed pins, upload, and open the Serial Monitor at 115200 baud.
4. Save the output. That will be the first real hardware evidence of this project.

**Safety:** use a current-limited supply for motors, use battery power only when electrodes are on a person, and do not let anyone wear the hand yet.

## What is left to build

- Real ESP32 drivers behind the `hal_*` interfaces
- EMG calibration, activation detection and grip commands
- Force conversion, contact detection and over-grip protection
- Closed-loop motor control
- Object recognition (TinyML) and its training images
- Packet protocol between the boards
- Automatic safety supervisor
- The complete firmware that joins everything

Details: [TASK_TRACKER.md](docs/TASK_TRACKER.md).

## Folder map

```text
modules/      one folder per part: guide, circuit, demo, captured output
diagnostics/  Arduino sketches for testing real hardware
src/          C source code (hal, emg, config, and mock = simulated drivers)
include/      header files
config/       pin and hardware settings template
tests/        PC tests (test_c_hal_suite.c tests the C code; the *.py files are models only)
tools/        build_and_test.ps1 runs every check
docs/         architecture, hardware reference, test results, decisions
```

More reading: [architecture](docs/ARCHITECTURE.md), [specification](docs/PROJECT_SPECIFICATION.md), [configuration](docs/CONFIGURATION_GUIDE.md), [hardware integration](docs/HARDWARE_INTEGRATION_GUIDE.md).
