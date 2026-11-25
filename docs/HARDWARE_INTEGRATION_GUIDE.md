# Adaptive Prosthetic Hand - Hardware Integration & Diagnostic Guide

**Target Audience:** Electronics and Circuit Design Team  
**Document Version:** 1.0.0  
**Date:** 2026-11-25  

---

## 1. Overview & Purpose

The software repository for the **Adaptive Prosthetic Hand** has been built with complete hardware abstraction. The software team does not assume any fixed wiring, pin assignments, or electrical parameters.

This guide provides the electronics team with:
1. Instructions on how to configure physical hardware mappings.
2. The independent diagnostic programs available for bench testing each hardware component.
3. Test procedures, expected outcomes, and troubleshooting steps.

---

## 2. Configuration Procedure

1. Navigate to the `config/` directory.
2. Copy `hardware_config_template.h` to `hardware_config.h`:
   ```bash
   cp config/hardware_config_template.h config/hardware_config.h
   ```
3. Open `config/hardware_config.h` and edit the GPIO numbers, ADC channels, reference voltages, and baud rates to match your physical PCB or breadboard wiring.
4. **Do not modify algorithmic code in `src/` or `include/`.** All hardware adaptability is handled automatically by the configuration header.

---

## 3. Independent Diagnostic Programs

The `diagnostics/` folder contains standalone test firmware designed to be flashed directly to the target boards during bench testing.

### Test Matrix

| Diagnostic Program | Subsystem Tested | Target Board | Hardware Requirements |
| :--- | :--- | :--- | :--- |
| `diag_emg_benchmark` | EMG analog signal chain | ESP32-C6 | EMG electrodes, differential amplifier, reference ground |
| `diag_fsr_5channel` | 5 Force Resistors | ESP32-C6 | 5x FSRs connected with 10k pull-downs |
| `diag_motor_directional` | 5 DC Actuators | ESP32-C6 | Dual H-bridge drivers, 5x DC motors, motor power supply |
| `diag_encoder_tracking` | 5 Encoders | ESP32-C6 | Optical/magnetic encoders attached to finger joints |
| `diag_servo_sweep` | Auxiliary Servo | ESP32-C6 | 5V RC servo motor, shared ground |
| `diag_camera_capture` | Image Sensor | ESP32-CAM | ESP32-CAM board with OV2640 module |
| `diag_interboard_comm` | Inter-MCU Bus | ESP32-C6 & CAM | 2-wire serial connection (TX-RX crossed, GND) |
| `diag_emergency_stop` | Safety Interlock | ESP32-C6 | Physical E-stop switch, motor enable relay/FET |

---

## 4. Diagnostic Specifications & Procedures

### 4.1. EMG Benchmark (`diag_emg_benchmark`)
- **Purpose:** Verify ADC acquisition, measure electrode contact noise floor, and test 50/60 Hz mains notch rejection.
- **Procedure:**
  1. Flash firmware to ESP32-C6.
  2. Open Serial Monitor at 115200 baud.
  3. Keep electrodes disconnected (open circuit) -> Observe raw baseline noise.
  4. Place electrodes on forearm (muscle relaxed) -> Measure resting RMS.
  5. Contract forearm muscle -> Verify envelope increases > 3x resting level.
- **Expected Output:**
  ```text
  [EMG-DIAG] Raw ADC: 1845 | Bandpass: 12.4 uV | Envelope: 18.2 uV | State: RELAXED
  [EMG-DIAG] Raw ADC: 2950 | Bandpass: 310.1 uV | Envelope: 285.6 uV | State: ACTIVATED
  ```
- **Failure Conditions:** Constant 0 or 4095 (wiring short or disconnected); constant 50 Hz saturation (shielding/grounding failure).

### 4.2. 5-Channel FSR Benchmark (`diag_fsr_5channel`)
- **Purpose:** Verify voltage divider operation and responsiveness for each individual finger tip.
- **Procedure:**
  1. Flash firmware to ESP32-C6 and open Serial Monitor.
  2. Press each finger sensor one by one (Thumb -> Index -> Middle -> Ring -> Pinky).
  3. Observe channel values rise proportionally to applied finger force.
- **Expected Output:**
  ```text
  [FSR-DIAG] T:[  12 mV] I:[1850 mV] M:[  10 mV] R:[  15 mV] P:[  14 mV] -> CONTACT: Index
  ```

### 4.3. 5-Motor Directional Step Test (`diag_motor_directional`)
- **Purpose:** Verify H-bridge logic, direction polarity, and PWM speed ramps without mechanical binding.
- **Procedure:**
  1. Connect motor power supply (ensure current limit is set).
  2. The test steps each motor through: Forward (2 sec) -> Brake (1 sec) -> Reverse (2 sec) -> Coast.
- **Expected Output:** Motors actuate sequentially with smooth ramp up/down.
- **Failure Conditions:** Motor does not move, driver overheats, or direction inverted.

### 4.4. Closed-Loop Encoder Tracking (`diag_encoder_tracking`)
- **Purpose:** Verify encoder pulse counting and phase alignment with motor motion.
- **Procedure:**
  1. Manually rotate or motor-drive finger joint.
  2. Confirm tick counter increments smoothly in forward direction and decrements in reverse.
- **Failure Conditions:** No counts received (missed interrupts or level shifter issue), or count fluctuates randomly (noise on encoder lines).

### 4.5. ESP32-CAM Camera & TinyML Tester (`diag_camera_capture`)
- **Purpose:** Test OV2640 initialization, capture speed, and quantized neural inference.
- **Procedure:**
  1. Flash firmware to ESP32-CAM.
  2. Point camera at test objects (e.g., bottle, ball, key, card).
  3. Observe inference classification output and confidence scores.
- **Expected Output:**
  ```text
  [CAM-DIAG] Frame captured in 42 ms (96x96 grayscale)
  [TINYML-DIAG] Inferred Class: CYLINDRICAL (Confidence: 89.4%)
  ```

### 4.6. Inter-Board Communication Diagnostic (`diag_interboard_comm`)
- **Purpose:** Verify UART physical connection, packet parsing, and CRC integrity.
- **Procedure:**
  1. Flash `diag_interboard_comm` on both ESP32-C6 and ESP32-CAM.
  2. C6 sends ping packets; CAM replies with pong packets containing simulated vision tags.
  3. Monitor packet success rate over 1,000 packets.
- **Acceptance Criterion:** 0% packet loss and 0 CRC errors over 1,000 consecutive packets.

---

## 5. Troubleshooting Matrix

| Symptom | Probable Cause | Corrective Action |
| :--- | :--- | :--- |
| ESP32-C6 boots into download mode | Boot strap pin pulled low (e.g., GPIO 8 or 9) | Check pinout against Espressif strapping pin guidelines. |
| Motor moves in wrong direction | Motor phase polarity swapped | Swap motor leads or invert direction bit in `hardware_config.h`. |
| Encoders lose counts at high speed | Floating input or slow optocoupler | Enable internal pull-ups or use Schmitt-trigger buffer. |
| Camera init fails (`0x20001`) | I2C SCCB lines missing pull-ups | Verify 3.3V pull-ups on SIOD/SIOC lines. |
| Inter-board UART drops bytes | Mismatched baud rate or buffer overflow | Ensure both boards use identical baud in `hardware_config.h`. |
