# Adaptive Prosthetic Hand - Software Task Tracker & Verification Register

**Document Version:** 1.0.0  
**Updated:** 2026-11-25  
**Governing Rule:** All modules must be systematically developed, compiled, software-tested, and simulation-tested. Physical testing is strictly reserved for the electronics team.

---

## 1. Module Development & Completion Matrix

Status Definitions:
- **IMPLEMENTED**: Code and headers written and reviewed.
- **COMPILED**: Successfully compiled for a declared target (Target must be specified: e.g. Host-Native / ESP32-C6 / ESP32-CAM).
- **SOFTWARE TESTED**: Automated unit and functional tests executed with recorded test counts and pass rates.
- **SIMULATION TESTED**: Tested under dynamic simulation environment with recorded input scenarios.

| ID | Module Name | Scope & Deliverable | IMPLEMENTED | COMPILED | SOFTWARE TESTED | SIMULATION TESTED | Next Action |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :--- |
| **MOD-01** | **Hardware Abstraction Layer (HAL) & Mock Suite** | Abstract interfaces for GPIO, ADC, PWM, Encoder, UART, Camera + full mock test harness | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Define HAL headers and mock suite |
| **MOD-02** | **Hardware Configuration Templates** | Editable configuration header with pinout, timer, and parameter templates for electronics team | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Draft `hardware_config_template.h` |
| **MOD-03** | **EMG Acquisition & Filtering** | 50/60Hz notch, 20-450Hz bandpass, rectification, RMS envelope extractor | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement DSP biquad filter pipeline |
| **MOD-04** | **EMG Calibration & Activation** | Baseline calibration, dynamic thresholding, activation detection, fatigue estimation | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement calibration & threshold logic |
| **MOD-05** | **5-Channel FSR Sensor Interface** | 5-channel ADC force acquisition, calibration curves, and voltage-to-force conversion | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement FSR calibration & reading module |
| **MOD-06** | **Grip-Force Threshold & Over-Grip** | Slip detection, force maintenance, over-grip limit detection, and cutoff triggers | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement force supervisor & threshold detector |
| **MOD-07** | **5-Motor Direction & PWM Speed Control** | 5-channel H-Bridge direction logic, PWM generation, smooth acceleration/deceleration | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement motor driver control interface |
| **MOD-08** | **Encoder Position & Speed Measurement** | 5-channel quadrature/pulse encoder reading, tick accumulation, velocity calculation | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement encoder tracking algorithms |
| **MOD-09** | **Closed-Loop Motor Control** | Multi-channel PID trajectory follower, position holding, stall detection, anti-windup | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement PID closed-loop motor controller |
| **MOD-10** | **Servo Functionality & Integration** | Auxiliary servo position control interface, pulse-width timing, smooth motion profiling | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement servo timing and angle mapping |
| **MOD-11** | **ESP32-CAM Image Capture** | Camera frame acquisition abstraction, downsampling, and buffer management | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement camera capture interface |
| **MOD-12** | **TinyML Object Recognition** | Quantized neural network classifier for target object recognition & grasp type mapping | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement TinyML inference pipeline |
| **MOD-13** | **ESP32-CAM <-> ESP32-C6 Inter-Board Protocol**| Serial packet protocol, sync word, payload framing, CRC16 verification, timeout handling | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement packet protocol & serial parser |
| **MOD-14** | **Emergency Motor Stop & Fault Handler** | Critical safety monitor, emergency stop trigger, fault state latching, safe recovery | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Implement safety supervisor and E-Stop |
| **MOD-15** | **Independent Hardware Diagnostics Suite** | 8 standalone bench diagnostic programs for electronics team physical verification | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Create bench diagnostic programs |
| **MOD-16** | **Integrated Application Firmware** | Central Master FSM, multi-module coordination, grasp execution, real-time scheduler | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Coordinate all modules in main firmware |
| **MOD-17** | **Documentation, Integration & Recovery** | Hardware integration guide, troubleshooting manual, backup firmware, completion report | `PENDING` | `PENDING` | `PENDING` | `PENDING` | Compile full technical documentation |

---

## 2. Hardware Diagnostics & Integration Preparation (For Electronics Team)

These utilities are prepared by software and handed over to the electronics team. Physical execution is marked **PENDING ELECTRONICS TEAM**.

| Diagnostic Utility | Purpose | Target Board | Software Status | Physical Execution |
| :--- | :--- | :--- | :---: | :---: |
| `diag_emg_benchmark` | Raw ADC stream, noise floor, baseline stability check | ESP32-C6 | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_fsr_5channel` | 5-channel force reading, ADC linearity, contact response | ESP32-C6 | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_motor_directional`| Individual motor forward/reverse/brake step test | ESP32-C6 | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_encoder_tracking` | Encoder tick accumulation, direction check, velocity readout | ESP32-C6 | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_servo_sweep` | Servo PWM pulse sweep (0 to 180 degrees) | ESP32-C6 | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_camera_capture` | ESP32-CAM frame capture, test pattern, serial output | ESP32-CAM | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_interboard_comm` | Echo packet ping-pong, packet loss counter, CRC test | Both | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_emergency_stop` | Fault injection, software E-Stop, hardware kill-switch check | ESP32-C6 | `PENDING` | `PENDING ELECTRONICS TEAM` |

---

## 3. Verification Log & Audit Trail

| Date | Module | Action Taken | Target | Test Cases Passed | Simulation Scenarios Passed | Notes |
| :--- | :--- | :--- | :--- | :---: | :---: | :--- |
| 2026-11-25 | Foundation | Repository initialized with updated architecture, specification, and tracker | N/A | N/A | N/A | Clarified directive applied |
