# Handover Guide

[Back to the main guide](../README.md)

For the team members who connect, upload, test and assemble the hand. The software is written. You should only need to edit **one file**: `hardware_config.h`.

> **Nothing here has run on real hardware yet.** It passed on a PC and in an ESP32 emulator with synthetic data. All forces, speeds and timings are starting values that you must check.

## 1. Who does what

| Work | State |
|---|---|
| Control software, drivers, object recognition, simulation, tests | Done |
| Choose pins and wire the circuits | Electronics |
| Enter pins, upload, run the hardware tests | Electronics / testing |
| Measure and enter the calibration values (section 6) | Testing |
| Take photos and retrain object recognition (section 7) | Testing |
| Fingers, tendons, end stops, motor mounting | Mechanical |

## 2. Install

1. Install [Arduino IDE 2](https://www.arduino.cc/en/software).
2. In *Boards Manager*, install **esp32 by Espressif Systems**, version **3.3.12**.
3. On the GitHub page choose *Code > Download ZIP*.
4. In Arduino IDE choose *Sketch > Include Library > Add .ZIP Library* and pick that ZIP.

No other library is needed.

## 3. First upload: simulation (no wiring)

1. Open *File > Examples > Adaptive Prosthetic Hand > main_controller*.
2. Use *File > Save As* to keep your own copy. Edit only that copy.
3. Choose the board **ESP32C6 Dev Module**, and set *Tools > USB CDC On Boot > Enabled*.
4. Upload and open the Serial Monitor at **115200 baud**.

You should see `SIMULATION MODE`, then the virtual hand gripping a bottle and a card, and an emergency stop. Compare with the [recorded output](../modules/complete_hand/expected_output/firmware_simulation_esp32_emulator.txt). No pin is used in this mode.

## 4. Choose the pins

Every pin in `hardware_config.h` is `-1`, which means "not connected, switched off". Enter only pins that you checked against your board's schematic.

| Signals | L293D wired directly | L293D through a PCA9685 board |
|---|:---:|:---:|
| Motors | 15 | 0 |
| I2C (ADS1115, PCA9685) | 2 | 2 |
| Encoders | 10 | 10 |
| EMG, pinky force, battery (**must be ADC pins, GPIO0-6 on the ESP32-C6**) | 3 | 3 |
| Servo, emergency switch, camera RX | 3 | 3 |
| **Total** | **33** | **18** |

33 pins are more than the ESP32-C6 can comfortably provide. **Recommended: add one PCA9685 board** (it is not in the original components list) and set `CONF_MOTOR_USE_PCA9685` to 1. Its outputs 0, 1, 2 are IN1, IN2, EN of the thumb; 3, 4, 5 the index; and so on to 14. Power its logic from 3.3 V, and check that your L293D accepts 3.3 V signals.

A finger may also work without its encoder. It then runs until its force sensor feels contact or until the time limit, so test this carefully.

## 5. Connect one part at a time

Set `CONF_SIMULATION_MODE` to 0 only after the first steps pass.

| Step | Do | Go on when |
|:---:|---|---|
| 1 | Measure the 5 V and 3.3 V rails with no boards connected | both are correct |
| 2 | Wire the [emergency switch](../modules/emergency_stop/README.md), including the contact that cuts the motor supply | motors lose power when pressed |
| 3 | Run each [hardware test sketch](../diagnostics/README.md) in the listed order | every sketch passes |
| 4 | Enter the emergency, I2C and force sensor pins in `main_controller` | forces rise when pressed |
| 5 | Add **one** motor with its encoder, on a current-limited supply | it homes, then `c` closes and `o` opens |
| 6 | Add the other fingers one by one | all five move correctly |
| 7 | Upload `camera_node` to the ESP32-CAM, then connect its U0T to the main board's RX, plus GND | the status line shows `sees ...` |
| 8 | Add EMG last, on battery power only | `ACTIVE` appears when contracting |

**The motors move by themselves after start-up:** the hand first opens slowly to find its end stop (HOMING). Keep fingers clear. Without EMG pins, use the serial commands.

| Command | Action |
|:---:|---|
| `c` / `o` | close / open |
| `s` | stop now |
| `r` | reset after a stop (refused while the cause is still present) |
| `k` | calibrate the resting muscle again |

## 6. Measure and enter these values

| Setting | How to measure |
|---|---|
| `CONF_FINGER_TRAVEL_TICKS` | encoder count from fully open to fully closed, with `diag_encoder_tracking` |
| `CONF_FINGER_TIMEOUT_MS` | slowest full movement plus some margin |
| `CONF_FSR_NO_LOAD_MV` | voltage with nothing touching the sensor |
| `CONF_FSR_RATED_MV`, `CONF_FSR_RATED_FORCE_N` | voltage at a known weight (1 kg is 9.81 N) |
| `CONF_MAX_GRIP_FORCE_N` | agree a safe limit in the team; start low |
| `CONF_EMG_MIN_RISE_MV` | about a third of the rise you see when contracting |
| `CONF_EMG_SIGNAL_TYPE` | 0 for a raw signal, 1 if the board already outputs an envelope |
| `CONF_SERVO_MIN_PULSE_US`, `CONF_SERVO_MAX_PULSE_US` | widest pulses without buzzing |
| `CONF_BATTERY_DIVIDER_RATIO` | battery voltage divided by the pin voltage; the pin must stay below 3.3 V |

Grip strength, finger closure and speed per object are in the `GRIP` table at the top of [hand_app.c](../src/app/hand_app.c). Motor control gains are in [finger_control.c](../src/motion/finger_control.c).

## 7. Teach it real objects

The included model has only seen computer-drawn shapes, so expect wrong answers with a real camera. To retrain it:

```powershell
python -m pip install numpy pyserial
python tools/vision/capture_images.py COM5 cylinder 100
python tools/vision/train.py --data my_photos
```

Repeat the capture for `none`, `sphere` and `card`. Then replace `src/vision/vision_model.h` in the installed library (*Documents/Arduino/libraries*) with the new file, and upload `camera_node` again. More: [object recognition](../modules/object_recognition/README.md).

If the camera is missing or unsure, the hand uses a gentle default grip.

## 8. If something is wrong

| Message | Meaning and fix |
|---|---|
| `START FAILED: ADS1115` or `motor` | the part does not answer: check power, SDA/SCL and address |
| `START FAILED: pinky ADC` or `EMG input` | that pin is not an ADC pin |
| `finger N: swap encoder A/B or motor wires` | the finger turned the wrong way and was stopped |
| `finger N: blocked` | it stalled while opening: check the mechanics |
| `FAULT: over-grip` | force limit exceeded: check the calibration, then `r` |
| `FAULT: force sensor lost` | the ADS1115 stopped answering |
| `FAULT: battery low` | charge the battery, or check the divider ratio |
| `FAULT: emergency stop` | release the switch, then `r` |
| `NO EMG` / `no camera` | warning only: the hand keeps its grip |
| `WARNING: control step took ...` | the program is too slow; report it to the software team |

Fingers are numbered 0 = thumb to 4 = pinky.

## 9. Safety rules

- Software is **not** an emergency stop. The switch must cut the motor supply.
- Add pull-down resistors on the L293D enable lines so the motors stay off while the board starts.
- Use a current-limited supply for the first motor tests. A stalled N20 may exceed the L293D's 600 mA.
- With electrodes on a person: battery power only, and no charger connected to the laptop.
- Without force sensors there is no grip limit. Nobody wears the hand until all tests are passed and recorded.

## 10. Record your results

For each part write down the date, board, pins, measured values, Serial Monitor output and pass or fail. Until then, its hardware status stays "not tested".
