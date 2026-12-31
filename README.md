# Smart Adaptive Prosthetic Hand

Embedded software for a five-finger prosthetic hand. Muscle signals (EMG) tell the hand when to close, fingertip sensors limit the grip, and a camera recognises the object.

This page is the guide: what to buy, how to wire it, what to install, what to run, and what result to expect.

**Connecting the real hand?** Go straight to the [handover guide](docs/HANDOVER_GUIDE.md).

## Project status

| | Status |
|---|---|
| Software | **Written**: control, drivers, object recognition, safety, simulation |
| Software checks on PC, with synthetic data | **1018 of 1018 pass (100 %)**, [see the terminal output](docs/TEST_RESULTS.md) |
| Complete firmware for ESP32-C6 and ESP32-CAM | Builds, no warnings in this code |
| Firmware in an ESP32 emulator, simulation mode | Runs |
| Object recognition | Trained on **drawn shapes only**, needs real photos |
| Tested on real hardware | **Not yet** |

The 100 % means every software check passes with synthetic data. It does not prove that the finished hand works; only hardware tests can.

## About the project

**Problem.** A simple prosthetic hand opens and closes the same way for every object. The user has to judge the force, and may have to keep the muscle tense to keep holding.

**Objectives**

- Control the hand with one muscle signal, and let the user relax while holding.
- Choose a suitable grip for the object.
- Limit the force of each finger.
- Stop safely when something fails.
- Develop and test the software before the hardware is finished.

**Solution.** An ESP32-C6 reads the muscle signal and five fingertip sensors, and controls five motors. An ESP32-CAM recognises the object and sends the result.

### System architecture

```mermaid
flowchart LR
    subgraph CAM["ESP32-CAM: camera_node"]
        P["Take picture"] --> N["Recognise object"]
    end
    subgraph C6["ESP32-C6: main_controller"]
        EMG["EMG control"] --> APP["Hand logic<br/>100 times per second"]
        FSR["Finger forces"] --> APP
        SAFE["Safety checks"] --> APP
        APP --> FING["Finger control"]
    end
    N -->|"UART packets"| APP
    FING --> M["5 motors with encoders"]
```

The same hand logic runs on a PC with simulated parts and on the boards with real drivers ([architecture](docs/ARCHITECTURE.md)).

### How it works

1. At start-up the hand learns the resting muscle level, then opens to find its zero position.
2. The camera looks at the object, and the hand picks a grip.
3. One contraction closes the hand. Each finger stops when it feels enough force.
4. The user relaxes and the hand keeps holding.
5. The next contraction opens the hand.

### Features

| Feature | State | Details |
|---|---|---|
| EMG control | Implemented, one channel | [muscle control](modules/emg_processing/MUSCLE_CONTROL.md) |
| Camera-based grip selection | Implemented, needs real photos | [grip control](modules/complete_hand/GRIP_CONTROL.md) |
| Force limits and motor control | Implemented | [grip control](modules/complete_hand/GRIP_CONTROL.md) |
| Safety stops | Implemented | [safety](modules/complete_hand/SAFETY.md) |
| Grasp retention | **Partly:** keeps holding, but no slip detection | [grip control](modules/complete_hand/GRIP_CONTROL.md#3-grasp-retention-partly-implemented) |
| Motor power management | **Partly:** motors are driven only while moving | [grip control](modules/complete_hand/GRIP_CONTROL.md#4-motor-management) |
| Bistable mechanical lock | **Proposed only** | [future work](docs/LIMITATIONS_AND_FUTURE_WORK.md) |
| Heart rate, SpO2, temperature | **Proposed only** | [future work](docs/LIMITATIONS_AND_FUTURE_WORK.md) |

"Implemented" means written and tested with synthetic data, not on real hardware.

### Technologies

C99 for all control code, native ESP-IDF drivers built with the Arduino ESP32 core, Python with NumPy for training the recognition model, Zig as the PC compiler, and PowerShell for the test script.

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
| 9 | Object recognition | [guide](modules/object_recognition/README.md) | [tinyml_vision.c](src/vision/tinyml_vision.c) | [test_hand_software.c](tests/test_hand_software.c) | [results](docs/TEST_RESULTS.md) | [camera_node](examples/camera_node/camera_node.ino) |
| 10 | **Complete hand** | [guide](modules/complete_hand/README.md) | [hand_app.c](src/app/hand_app.c) | [hand_demo.c](modules/complete_hand/examples/hand_demo.c) | [output](modules/complete_hand/expected_output/hand_demo.txt) | [main_controller](examples/main_controller/main_controller.ino) |

File names tell you what a file is: `hal_*` is the interface, `mock_*` the simulated driver, `esp32_*` the real driver, `*_demo` a PC demo, `test_*` a PC test, and `diag_*` a hardware test.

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
| PCA9685 PWM board | 1 | recommended addition, saves 15 pins, see [handover guide](docs/HANDOVER_GUIDE.md) |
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

**The GPIO numbers are not final.** The full hand needs about 33 signals, more than the main chip can comfortably provide. With a PCA9685 board it needs about 18, and the software supports both. The electronics team chooses the pins: [handover guide](docs/HANDOVER_GUIDE.md), [decision sheet](docs/ELECTRONICS_DECISION_SHEET.md).

## Step 3: Install the software

**For the PC tests (Windows):**

| Install | Version used | How |
|---|---|---|
| Python | 3.14.3 | <https://www.python.org/downloads/>, tick "Add to PATH" |
| Zig C compiler | 0.17.1 | `python -m pip install ziglang==0.17.1` |

**For the real boards:**

| Install | Version used | How |
|---|---|---|
| Arduino IDE 2 | current | <https://www.arduino.cc/en/software> |
| ESP32 board package | 3.3.12 | Boards Manager, "esp32 by Espressif Systems" |
| This repository | | *Code > Download ZIP*, then *Sketch > Include Library > Add .ZIP Library* |
| `Wire`, `esp_camera` | included | nothing to install |

Only for retraining object recognition: `python -m pip install numpy pyserial`.

## Step 4: Run the tests on your PC

```powershell
git clone https://github.com/Ramanathans2/adaptive-prosthetic-hand.git
cd adaptive-prosthetic-hand
python -m pip install ziglang==0.17.1
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1
```

The last line should be `RESULT: PASS`. Without the ESP32 board package, the two ESP32 compile steps show `SKIP`; that is fine.

To save time, run the parts in separate terminals by adding `-Part Tests`, `-Part Demos`, `-Part Cross` or `-Part Checks`.

Example result, the complete virtual hand gripping a bottle ([full file](modules/complete_hand/expected_output/hand_demo.txt)):

```text
       >> muscle contracts -> close
 5.07  CLOSING        215.4    0%  0.0N    0%  0.0N    0%  0.0N    0%  0.0N    0%  0.0N  [grip: cylinder]
       >> muscle relaxes (the hand must keep holding)
 5.52  HOLDING        253.0   62%  8.7N   58%  5.7N   59%  6.8N   61%  7.8N   58%  5.7N
```

A simulated finger closing until it touches an object, stopping, then opening ([full file](modules/motor_control/expected_output/finger_close_open_sim.txt)):

```text
  0.3  close  RUNNING 153    72.00     129.6   106.5
  0.4  close  STALL   153     0.00     129.6   950.0
       -> STALL detected: hal_motor_stop(1, brake)
  0.5  hold   IDLE      0     0.00     129.6     0.0
```

EMG filtering on synthetic muscle data, drawn from the C program's output:

![Synthetic EMG before and after filtering](modules/emg_processing/images/emg_demo_filtering.svg)

## Step 5: Use it on the real boards

1. Upload the example `main_controller` as it is. It starts in **simulation mode** and needs no wiring.
2. Test each circuit alone with the [hardware test sketches](diagnostics/README.md).
3. Enter your pins in **one file**, `hardware_config.h`, and switch simulation off.
4. Connect the parts one by one.

All steps, measurements and error messages are in the [handover guide](docs/HANDOVER_GUIDE.md).

**Safety:** use a current-limited supply for motors, use battery power only when electrodes are on a person, and do not let anyone wear the hand yet.

## What is left to do

| Task | Who |
|---|---|
| Confirm pins, build and check the circuits | Electronics |
| Run the hardware tests and record the results | Testing |
| Measure force, finger travel, servo and EMG settings | Testing |
| Take photos and retrain object recognition | Testing |
| Build and adjust the mechanics | Mechanical |

Tuning on the real hand may still show software problems that no simulation can find.

## Limitations and future work

The main limits: no hardware run yet, one EMG channel, recognition trained on drawn shapes, no slip detection and no motor current measurement. Full list and proposed enhancements: [limitations and future work](docs/LIMITATIONS_AND_FUTURE_WORK.md).

## Folder map

```text
examples/     the two programs to upload: main_controller (with hardware_config.h) and camera_node
modules/      one folder per part: guide, circuit, demo, captured output
diagnostics/  Arduino sketches that test one circuit each
src/          all C code: app, emg, grip, motion, vision, comm, safety, config,
              hal (interfaces), drivers (real ESP32), mock and sim (simulated)
tests/        PC tests in C (the *.py files are models only)
tools/        build_and_test.ps1 runs every check; vision/ trains object recognition
docs/         handover guide, test results, architecture, decisions
```

More reading: [development log](docs/DEVELOPMENT_LOG.md), [architecture](docs/ARCHITECTURE.md), [specification](docs/PROJECT_SPECIFICATION.md), [configuration](docs/CONFIGURATION_GUIDE.md), [hardware integration](docs/HARDWARE_INTEGRATION_GUIDE.md).

## Team and acknowledgements

| Role | Name |
|---|---|
| Embedded software | Ramanathan S |
| Project guide | *to be confirmed* |
| Department and institution | *to be confirmed* |

## License

Not decided yet. The college's ownership and licensing rules are being checked. Until then, no permission to reuse this code is granted.
