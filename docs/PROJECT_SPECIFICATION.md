# Adaptive Prosthetic Hand - Software Project Specification

**Document Version:** 1.1.0  
**Status:** Approved Foundation / Active Development Directive  
**Date:** 2026-11-25  

---

## 1. Executive Summary & Objective

This specification establishes the software engineering baseline for the **Adaptive Prosthetic Hand** project. The primary objective is to complete the entire programming and software development independently, without requiring physical access to the electronic circuits or assembled mechanical hardware during software development.

The software deliverable is an independent, modular, compiled, software-tested, simulation-tested, and integration-ready software repository. Physical circuit integration, physical upload, electrical verification, and physical hardware testing are explicitly assigned to the electronics team.

---

## 2. Traceability: Original Checklist Requirements vs Implementation

The original project checklist is the **authoritative source of mandatory requirements**. All software development maps directly to these requirements. Proposed technical enhancements (e.g. slip detection, trajectory profiling, CRC16 framing) are explicitly classified as proposed enhancements and are not assumed to be mandatory unless confirmed.

| Req ID | Original Checklist Requirement | Implementation Module | Source Deliverable | Testing & Simulation Strategy | Status |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **REQ-01** | **EMG acquisition and filtering** | `MOD-03` | `emg_filter.c/.h` | Unit tests with synthetic raw EMG; simulation with 50Hz mains + noise traces | Pending |
| **REQ-02** | **EMG calibration and muscle activation detection** | `MOD-04` | `emg_activation.c/.h` | Unit tests for baseline noise learning & thresholding; simulated contraction events | Pending |
| **REQ-03** | **Five FSR sensor acquisition and calibration** | `MOD-05` | `fsr_sensors.c/.h` | Unit tests for 5-channel ADC conversion; simulated contact force ramps | Pending |
| **REQ-04** | **Grip-force threshold and over-grip detection** | `MOD-06` | `grip_force.c/.h` | Unit tests for contact threshold & over-grip limit; simulated excessive force cutoff | Pending |
| **REQ-05** | **Five motor direction control** | `MOD-07` | `motor_driver.c/.h` | Unit tests for H-bridge direction states (FWD/REV/BRAKE/COAST); mock verification | Pending |
| **REQ-06** | **Motor PWM speed control** | `MOD-07` | `motor_driver.c/.h` | Unit tests for duty-cycle ramps, frequency limits; simulated speed transitions | Pending |
| **REQ-07** | **Encoder position and speed measurement** | `MOD-08` | `encoder.c/.h` | Unit tests for pulse/tick accumulation; simulated quadrature pulse generator | Pending |
| **REQ-08** | **Closed-loop motor control** | `MOD-09` | `closed_loop_pid.c/.h`| Unit tests for PID error response & anti-windup; simulated motor load physics | Pending |
| **REQ-09** | **Existing servo functionality and its integration interface** | `MOD-10` | `servo_interface.c/.h`| Unit tests for pulse-width timing & angle mapping; mock pulse verification | Pending |
| **REQ-10** | **ESP32-CAM image capture** | `MOD-11` | `camera_driver.c/.h` | Unit tests for buffer management; simulated synthetic frame feeder | Pending |
| **REQ-11** | **TinyML object recognition** | `MOD-12` | `tinyml_vision.c/.h` | Unit tests for inference tensor parsing; simulated test image evaluation | Pending |
| **REQ-12** | **ESP32-CAM and main board communication** | `MOD-13` | `comm_protocol.c/.h` | Unit tests for framing, checksum & parsing; simulated packet loss/corruption | Pending |
| **REQ-13** | **Complete integrated application firmware** | `MOD-15` | `main_app.c/.h` | Multi-module state machine integration tests; simulated end-to-end grasp lifecycle | Pending |
| **REQ-14** | **Emergency motor stop and fault handling** | `MOD-14` | `safety_supervisor.c/.h`| Unit tests for high-priority E-Stop latching; simulated fault injections | Pending |
| **REQ-15** | **Independent testing programs for all applicable modules** | `MOD-16` | `diagnostics/diag_*` | Standalone hardware test utilities prepared for electronics team bench validation | Pending |
| **REQ-16** | **Software simulation** | Infrastructure | `sim/` | Hardware-independent simulation environment with synthetic sensor traces & dynamics | Pending |
| **REQ-17** | **Automated testing** | Infrastructure | `tests/` | Automated host-native test suites with recorded assertion passes and test runners | Pending |
| **REQ-18** | **Integration testing at software level** | Infrastructure | `tests/test_integration`| Simulated closed-loop grasp coordination tests linking vision, EMG, motors, and FSRs | Pending |
| **REQ-19** | **Complete technical documentation** | Documentation | `docs/` | Architecture, specification, hardware integration guide, troubleshooting manual | Active |
| **REQ-20** | **Stable firmware backups and recovery instructions** | Documentation/Repo| `docs/RECOVERY.md` | Versioned baseline tags, recovery procedures, and flashing instructions | Pending |

### Proposed Technical Enhancements (Subject to Review / Not Mandatory)
- *Proposed Enhancement E-1 (Slip Detection):* Monitoring rate of change ($dF/dt$) on FSRs to detect impending object slip.
- *Proposed Enhancement E-2 (Smooth Trajectory Profiling):* S-curve acceleration limiter for motor closed-loop position transitions.
- *Proposed Enhancement E-3 (Biquad Notch Filter Topology):* Specific 2nd-order IIR biquad realization for 50/60 Hz powerline interference.
- *Proposed Enhancement E-4 (CRC16 Frame Checksum):* CCITT-CRC16 packet verification across inter-board serial link.

---

## 3. Hardware Architecture: Confirmed vs. Unconfirmed Decisions

### 3.1. Confirmed Hardware Decisions
1. **Vision Node:** ESP32-CAM board equipped with camera module (OV2640).
2. **Motor Actuation:** Five independent DC actuator channels representing five fingers.
3. **Tactile Feedback:** Five independent Force Sensing Resistors (FSRs) positioned at fingertips.
4. **Position Feedback:** Encoders paired with motor actuators for position and speed measurement.
5. **Myoelectric Input:** EMG sensor input channel(s) providing muscle activation signals.
6. **Auxiliary Actuator:** Auxiliary servo integration interface (for wrist or thumb opposability).
7. **Dual-Board Communication:** Inter-board communication link between the camera board and the main controller board.
8. **Emergency Stop:** Dedicated safety interlock / emergency stop functionality.

### 3.2. Unconfirmed Decisions & Assumptions (Proposed Architecture)
1. **Main Controller Board Selection:** The original directive references ESP32-C6 in the communication item ("ESP32-CAM and ESP32-C6 communication"). However, until circuit schematics and board procurement are finalized by the electronics team, this remains a **proposed allocation**. Alternate ESP32 variants (e.g. ESP32-S3 or ESP32 classic) must be accommodated transparently by the Hardware Abstraction Layer.
2. **Physical Pinout & GPIO Assignments:** Completely unconfirmed. Zero GPIOs are hardcoded in core software.
3. **Motor Driver IC Selection:** Specific driver IC (DRV8833, L298N, TB6612, etc.) is unconfirmed. The software models a standard directional H-bridge with PWM enable/inputs.
4. **FSR Interface Circuitry:** Voltage divider resistor value and op-amp buffer presence are unconfirmed. Piecewise calibration models will allow arbitrary voltage-to-force curves.
5. **Encoder Physical Signaling:** Single-phase pulse vs dual-phase quadrature is unconfirmed. HAL supports both modes.
6. **Electrical Operating Parameters:** Battery voltage, nominal motor current limits, and logic level voltages (3.3V vs 5V) are unconfirmed.

---

## 4. Hardware Abstraction Architecture (HAL)

The Hardware Abstraction Layer decouples core algorithms from physical hardware. As exemplified by the EMG subsystem:

```text
       Core Algorithm (e.g. EMG Filter & Activation)
                            |
                            v
       Subsystem Interface (e.g. hal_emg_interface_t)
                            |
       +--------------------+--------------------+
       |                                         |
       v                                         v
Real ESP32 Hardware Adapter            Simulated / Mock Adapter
(ESP-IDF ADC / Driver)                 (Host-Native / Synthetic Traces)
```

This exact abstraction pattern applies to all subsystems:
- **EMG:** `emg_hw_interface_t` $\rightarrow$ Real ADC vs. Simulated ADC.
- **FSR:** `fsr_hw_interface_t` $\rightarrow$ Real 5-Ch ADC vs. Simulated Pressure Model.
- **Motors:** `motor_hw_interface_t` $\rightarrow$ Real PWM/GPIO vs. Simulated Motor Dynamic Model.
- **Encoders:** `encoder_hw_interface_t` $\rightarrow$ Real Interrupt/PCNT vs. Simulated Pulse Generator.
- **Servo:** `servo_hw_interface_t` $\rightarrow$ Real LEDC PWM vs. Simulated Angle Tracker.
- **Camera:** `camera_hw_interface_t` $\rightarrow$ Real OV2640 Driver vs. Simulated Frame Feeder.
- **Inter-Board Comm:** `comm_hw_interface_t` $\rightarrow$ Real UART Driver vs. Simulated Loopback Buffer.

---

## 5. Separation of Testing Environments

Testing is categorized into four distinct environments:

| Environment | Purpose | Execution Location | Verification Scope |
| :--- | :--- | :--- | :--- |
| **Env A: Host-Native Software Unit Tests** | Verify algorithm correctness, state transitions, boundary limits, and mathematical filters using mock HAL adapters. | Host Machine (Python / C test runners) | Software Verification Scope |
| **Env B: Hardware-Independent Simulation Tests** | Evaluate closed-loop dynamics, response times, and failure modes against synthetic physical models (EMG noise, motor inertia, FSR contact). | Host Machine (`sim/` framework) | Software Verification Scope |
| **Env C: Target Compilation Tests** | Validate syntax, headers, memory footprint, and target compatibility against the cross-compiler (`riscv32-esp-elf-gcc` and `xtensa-esp32-elf-gcc`). | Host Machine (using toolchains in `Arduino15` packages) | Software Verification Scope |
| **Env D: Independent Diagnostic Firmware** | Standalone test firmware prepared for the electronics team to flash onto real boards for physical circuit and wiring validation. | Physical Hardware (ESP32-C6 & ESP32-CAM) | Electronics Team Scope |

---

## 6. Official Software Completion Statuses

Progress is tracked against four official statuses:
1. **IMPLEMENTED:** Source code, header files, and interface definitions are written and reviewed.
2. **COMPILED:** Code compiles cleanly under a declared, documented target compiler (`Host-Native`, `ESP32-C6 RISC-V`, or `ESP32-CAM Xtensa`).
3. **SOFTWARE TESTED:** Automated test cases executed with recorded pass counts and test assertions.
4. **SIMULATION TESTED:** Module validated in the simulated environment with documented input scenarios and recorded outputs.
