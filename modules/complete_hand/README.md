# Complete Hand Program

[Back to the main guide](../../README.md)

Joins all parts: muscle signal, camera, force sensors, encoders, motors, servo and safety.

| Written | Tested on PC | Compiles for ESP32 | Runs in ESP32 emulator | Tested on real hardware |
|:---:|:---:|:---:|:---:|:---:|
| Yes | Yes, with a virtual hand | Yes, complete firmware | Yes, simulation mode | **Not yet** |

## 1. How it works

```mermaid
flowchart LR
    EMG["Muscle signal"] --> APP["hand_app<br/>100 times per second"]
    CAM["ESP32-CAM<br/>object recognition"] -->|"UART packets"| APP
    FSR["5 force sensors"] --> APP
    ENC["5 encoders"] --> APP
    SAFE["Emergency switch,<br/>battery"] --> APP
    APP --> MOT["5 finger motors"]
    APP --> SERVO["Servo"]
```

```mermaid
stateDiagram-v2
    [*] --> CALIBRATING
    CALIBRATING --> HOMING: resting level learned
    HOMING --> READY: open end stop found
    READY --> CLOSING: contract
    CLOSING --> HOLDING: contact or closed
    CLOSING --> OPENING: contract
    HOLDING --> OPENING: contract
    OPENING --> READY: open
    HOLDING --> FAULT: danger, from any state
    FAULT --> HOMING: operator reset
```

One contraction closes the hand and the next one opens it, so the user can relax while holding.

| Camera sees | Fingers used | Each finger stops at |
|---|---|:---:|
| cylinder | all, fully | 5 N |
| sphere | all, wide | 4 N |
| card | thumb and index | 2 N |
| nothing, unsure or no camera | all, gentle | 3 N |

These are starting values, not measured ones. Details: [grip selection, holding and motor management](GRIP_CONTROL.md).

**The hand stops and stays stopped** on: emergency switch, too much force, a blocked or wrongly wired finger, lost force sensor, or low battery. Losing the camera or the EMG signal is only a warning, because opening the hand could drop the object. Details and limits: [safety functions](SAFETY.md).

## 2. Code files

| Purpose | File |
|---|---|
| Main program | [hand_app.c](../../src/app/hand_app.c) |
| Muscle activation | [emg_activation.c](../../src/emg/emg_activation.c) |
| Force and over-grip | [fsr_sensors.c](../../src/grip/fsr_sensors.c), [grip_force.c](../../src/grip/grip_force.c) |
| Finger movement | [finger_control.c](../../src/motion/finger_control.c), [closed_loop_pid.c](../../src/motion/closed_loop_pid.c) |
| Packets from the camera | [comm_protocol.c](../../src/comm/comm_protocol.c) |
| Safety | [safety_supervisor.c](../../src/safety/safety_supervisor.c) |
| Virtual hand | [virtual_hand.c](../../src/sim/virtual_hand.c) |
| Real ESP32 drivers | [src/drivers](../../src/drivers) |
| Arduino programs | [main_controller.ino](../../examples/main_controller/main_controller.ino), [camera_node.ino](../../examples/camera_node/camera_node.ino) |
| **Pins and settings** | [hardware_config.h](../../examples/main_controller/hardware_config.h) |
| PC demo and tests | [hand_demo.c](examples/hand_demo.c), [test_hand_software.c](../../tests/test_hand_software.c) |

**Arduino libraries to install:** none besides this repository itself.

## 3. Test it on your PC (no hardware)

**Synthetic data used:** a virtual hand with simulated motors, end stops, objects, force sensors, muscle signal and camera pictures.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\hand_demo.exe
```

Part of the real output ([full file](expected_output/hand_demo.txt)):

```text
       >> muscle contracts -> close
 5.07  CLOSING        215.4    0%  0.0N    0%  0.0N    0%  0.0N    0%  0.0N    0%  0.0N  [grip: cylinder]
       >> muscle relaxes (the hand must keep holding)
 5.52  HOLDING        253.0   62%  8.7N   58%  5.7N   59%  6.8N   61%  7.8N   58%  5.7N
```

The holding force is higher than the 5 N target because a moving finger needs a moment to stop. Expect this on the real hand too, and start with low force targets.

The same firmware file also ran in Espressif's ESP32 emulator: [recorded Serial Monitor output](expected_output/firmware_simulation_esp32_emulator.txt). The emulator is an ESP32, not the ESP32-C6, so speed on the real C6 is still unmeasured.

## 4. Use it on the real hardware

Follow the [handover guide](../../docs/HANDOVER_GUIDE.md).
