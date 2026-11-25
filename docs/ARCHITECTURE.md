# Adaptive Prosthetic Hand - Software Architecture Specification

**Document Version:** 1.1.0  
**Status:** Pre-Implementation Baseline  
**Date:** 2026-11-25  

---

## 1. Architectural Scope & Assumptions

### 1.1. Confirmed Hardware vs. Proposed Architecture
- **Confirmed Subsystem Requirements:**
  - 1x ESP32-CAM vision node with camera sensor.
  - 5x Independent DC motor actuation channels.
  - 5x Tactile Force Sensing Resistors (FSRs) at fingertips.
  - 5x Position/speed encoders coupled to motor drive shafts.
  - 1x Myoelectric sensor input channel (EMG) for user intent detection.
  - 1x Auxiliary servo interface (for thumb opposition or wrist adjustment).
  - 1x Inter-board communication link.
  - 1x Emergency stop and fault handling mechanism.
- **Proposed (Unconfirmed) Architectural Allocations:**
  - **Main Controller Model:** Proposed as **ESP32-C6** based on wireless/RISC-V capabilities and directive references, but treated as an unconfirmed hardware allocation. The software is architected to run on any ESP32 variant (e.g. ESP32-S3 or standard ESP32) without core logic changes.
  - **Physical Pinout & Timers:** Completely unconfirmed. Handled entirely via `config/hardware_config_template.h`.
  - **Motor Driver Architecture:** Proposed as dual H-bridge (IN1/IN2 directional inputs + PWM speed enable).
  - **Inter-Board Bus:** Proposed as high-speed asynchronous serial UART.

---

## 2. Hardware Abstraction Layer (HAL) Architecture

To guarantee complete independence from physical circuits while enabling rigorous testing, every peripheral interface adheres to a dual-adapter pattern:

```text
                        +---------------------------------------------+
                        |           CORE ALGORITHM MODULE             |
                        | (EMG Filter, Closed-Loop PID, FSR Monitor)  |
                        +---------------------------------------------+
                                               |
                                               v
                        +---------------------------------------------+
                        |          HARDWARE ABSTRACTION API           |
                        |      (Function Pointer Interface Table)     |
                        +----------------------+----------------------+
                                               |
                     +-------------------------+-------------------------+
                     |                                                   |
                     v                                                   v
+------------------------------------------+    +------------------------------------------+
|          REAL HARDWARE ADAPTER           |    |          SIMULATED / MOCK ADAPTER        |
|  - ESP-IDF / Arduino Peripheral Calls    |    |  - Host-native software execution        |
|  - Configured via hardware_config.h      |    |  - Synthetic signal trace injection      |
|  - Real ADC channels, GPIOs, PCNT, PWM   |    |  - Physics-based dynamic models          |
|  - Executed on Physical Target Boards    |    |  - Call tracking and assertion testing   |
+------------------------------------------+    +------------------------------------------+
```

### Detailed Subsystem Adapters

1. **EMG Interface (`hal_emg_interface_t`):**
   - *Real Adapter:* ESP32 ADC peripheral continuous sampling.
   - *Simulated Adapter:* Injects synthetic EMG waveforms (baseline resting noise, 50 Hz powerline hum, burst contraction envelopes).
2. **FSR Interface (`hal_fsr_interface_t`):**
   - *Real Adapter:* 5-channel ADC reads mapped to physical pins.
   - *Simulated Adapter:* Generates force ramp profiles, contact impacts, and over-grip test cases.
3. **Motor Driver Interface (`hal_motor_interface_t`):**
   - *Real Adapter:* Directional GPIO control (IN1, IN2) + LEDC PWM timer output.
   - *Simulated Adapter:* Virtual motor load model computing virtual velocity, angular displacement, and stall conditions.
4. **Encoder Interface (`hal_encoder_interface_t`):**
   - *Real Adapter:* Hardware pulse counters / GPIO edge interrupts.
   - *Simulated Adapter:* Generates quadrature pulses driven by simulated motor shaft velocity.
5. **Servo Interface (`hal_servo_interface_t`):**
   - *Real Adapter:* 50 Hz PWM pulse generation (500 µs – 2500 µs).
   - *Simulated Adapter:* Virtual servo angle follower.
6. **Camera Interface (`hal_camera_interface_t`):**
   - *Real Adapter:* ESP32-CAM OV2640 frame buffer capture.
   - *Simulated Adapter:* Provides static or synthesized image frames for TinyML evaluation.
7. **Inter-Board Communication Interface (`hal_comm_interface_t`):**
   - *Real Adapter:* Hardware UART ring-buffered stream.
   - *Simulated Adapter:* In-memory loopback FIFO queue for deterministic protocol unit tests.

---

## 3. Layered Software Architecture

```
+-----------------------------------------------------------------------------------------+
| LAYER 4: INTEGRATED APPLICATION & SAFETY SUPERVISOR                                     |
| - Master Grasp Finite State Machine (IDLE, SENSING, POSITIONING, GRIPPING, HOLD, FAULT) |
| - Grasp Coordination Matrix (Vision Category -> Target Finger Angles)                   |
| - Emergency Stop Controller & Hardware Fault Monitor                                    |
+-----------------------------------------------------------------------------------------+
| LAYER 3: CORE ALGORITHMIC MODULES (Hardware Independent)                                |
| - EMG DSP Filter & Envelope Extractor                                                   |
| - EMG Muscle Activation & Threshold Detector                                            |
| - 5-Channel FSR Calibration & Force Threshold Monitor                                  |
| - Multi-Axis Closed-Loop PID Position / Velocity Controller                             |
| - TinyML Object Recognition / Grasp Classifier Engine                                   |
| - Inter-Board Communication Protocol Engine                                             |
+-----------------------------------------------------------------------------------------+
| LAYER 2: HARDWARE ABSTRACTION LAYER (HAL)                                               |
| - Function pointer dispatch tables for all peripherals                                  |
| - Clear configuration templates (hardware_config_template.h)                            |
+-----------------------------------------------------------------------------------------+
| LAYER 1: EXECUTION ADAPTERS                                                             |
| - Real Adapters (ESP32-C6 / ESP32-CAM target drivers)                                   |
| - Mock / Simulated Adapters (Host-native testing & dynamic simulation)                   |
+-----------------------------------------------------------------------------------------+
```

---

## 4. Separation of Testing Environments

```
+---------------------------------------------------------------------------------------+
|                               SOFTWARE VERIFICATION SCOPE                             |
|                                                                                       |
|  [Environment A: Software Unit Tests]                                                 |
|  - Host-native unit test suites                                                       |
|  - Tests pure algorithm logic, boundaries, state transitions                          |
|  - Uses mock HAL adapters; 100% deterministic                                         |
|                                                                                       |
|  [Environment B: Simulation Tests]                                                    |
|  - Host-native dynamic simulation harness                                             |
|  - Simulates physical hand dynamics (EMG bursts, FSR contact, motor stall)            |
|  - Validates closed-loop feedback stability and timing                                |
|                                                                                       |
|  [Environment C: Target Compilation Tests]                                            |
|  - Cross-compiles code against target compilers (riscv32-esp-elf-gcc, xtensa-gcc)     |
|  - Verifies zero compilation errors, memory layout, and compiler compatibility        |
+---------------------------------------------------------------------------------------+
                                           |
                                           | Firmware & Test Procedures Delivered
                                           v
+---------------------------------------------------------------------------------------+
|                            ELECTRONICS TEAM VALIDATION SCOPE                          |
|                                                                                       |
|  [Environment D: Physical Hardware Diagnostics]                                       |
|  - 8 Standalone diagnostic programs (diag_*) flashed to physical ESP32 boards         |
|  - Electronics team executes bench tests on actual circuits & sensors                 |
|  - Results recorded by electronics team on physical test benches                      |
+---------------------------------------------------------------------------------------+
```

---

## 5. Technical Enhancements vs. Mandatory Scope

To preserve strict requirements traceability:
- **Mandatory Requirements:** The 20 items defined in the project specification and checklist.
- **Proposed Enhancements:**
  1. *FSR Slip Detection:* Proposed extension using differential pressure analysis ($dF/dt$). Implemented as an optional algorithmic layer on top of mandatory grip-force thresholding.
  2. *Motor Trajectory Profiling:* Proposed smooth S-curve velocity limiter. Implemented as a pluggable pre-filter to mandatory PID position control.
  3. *Inter-Board CRC16 Verification:* Proposed frame error checking. If hardware UART is noisy, ensures corrupt packets are rejected.
  4. *Multi-Stage Biquad Filter:* Proposed digital filter implementation for 50/60 Hz notch and 20-450 Hz bandpass filtering.
