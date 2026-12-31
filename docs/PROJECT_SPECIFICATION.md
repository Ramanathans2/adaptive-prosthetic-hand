# Adaptive Prosthetic Hand - Software Project Specification

**Document Version:** 1.3.0  
**Status:** Software written; hardware validation pending  
**Date:** 2026-11-25, requirement status updated 2026-12-31  
**Primary Hardware Reference:** `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx`  

---

## 1. Executive Summary & Objective

This specification establishes the software engineering baseline for the **Adaptive Prosthetic Hand** project. The primary objective is to complete the entire programming and software development independently, without requiring physical access to the electronic circuits or assembled mechanical hardware during software development.

The software deliverable is an independent, modular, compiled, software-tested, simulation-tested, and integration-ready software repository. Physical circuit integration, physical upload, electrical verification, and physical hardware testing are explicitly assigned to the electronics team.

---

## 2. Hardware Inventory & Component Traceability

Every hardware-dependent software module corresponds directly to a verified component from the engineering report:

| Hardware Component | Reported Spec & Topology | Corresponding Software Module | Scope & Responsibility |
| :--- | :--- | :--- | :--- |
| **NPG Lite ESP32-C6** | Main controller board; RISC-V MCU; onboard EMG frontend | `MOD-01`, `MOD-02`, `MOD-15`, `MOD-16` | System coordination, HAL dispatch, master FSM, diagnostics |
| **EMG Electrode Interface** | 6 electrode inputs + 1 reference input on NPG Lite | `MOD-03`, `MOD-04` | EMG acquisition, digital filtering, baseline calibration, activation detection |
| **5x FSR Sensors & 10k Resistors** | 5 fingertip force dividers ($3.3\text{V} \rightarrow \text{FSR} \rightarrow \text{V}_{sig} \rightarrow 10\text{k}\Omega \rightarrow \text{GND}$) | `MOD-05`, `MOD-06` | Unified 5-channel FSR acquisition, calibration, grip-force & over-grip monitoring |
| **ADS1115 ADC Module** | 4-channel 16-bit I2C ADC (channels A0–A3) | `MOD-05` (Sub-driver A) | I2C acquisition for 4 FSR channels (Thumb, Index, Middle, Ring) |
| **NPG Lite Direct ADC** | 1 verified free analog input on ESP32-C6 | `MOD-05` (Sub-driver B) | Direct ADC acquisition for 5th FSR channel (Pinky) |
| **3x L293D Motor Drivers** | 3 dual H-bridge ICs (5 channels used, 1 unused); $V_S = 12\text{V}$, $V_{SS} = 5\text{V}$ | `MOD-07` | Direction logic (IN1/IN2) and PWM speed control across 5 motors |
| **5x N20 Geared DC Motors** | Actuators for 5 fingers; terminals M+ and M- | `MOD-07`, `MOD-09` | Direction control, PWM speed regulation, closed-loop PID positioning |
| **5x Quadrature Encoders** | 10 digital feedback lines (EN1 & EN2 per motor) | `MOD-08`, `MOD-09` | Tick accumulation, velocity calculation, position feedback |
| **MG90S Servo** | 5V analog servo (50 Hz PWM); existing angle control completed | `MOD-10` | Integration interface preserving completed angle control functionality |
| **ESP32-CAM (OV2640)** | Vision node; image sensor; onboard flash/RAM | `MOD-11`, `MOD-12` | Frame capture, buffer management, TinyML grasp classification |
| **Inter-Board UART** | Asynchronous serial link between ESP32-CAM and NPG Lite | `MOD-13` | Packetized protocol, frame sync, checksum validation, timeout handling |
| **Power & Battery System** | 6x 18650 cells, 2 buck converters (5V and 3.3V rails) | `MOD-14` | Battery voltage monitoring, brownout safety, emergency motor cutoff |

---

## 3. Requirements Traceability Matrix

The original project checklist is the **authoritative source of mandatory requirements**. The requirements and strategies are unchanged; the last column shows the status on 2026-12-31, with evidence in [TASK_TRACKER.md](TASK_TRACKER.md) and [TEST_RESULTS.md](TEST_RESULTS.md):

| Req ID | Original Checklist Requirement | Target Module | Source Deliverable | Testing & Simulation Strategy | Status |
| :---: | :--- | :---: | :--- | :--- | :---: |
| **REQ-01** | EMG acquisition and filtering | `MOD-03` | `src/emg/emg_acquisition.c`, `emg_biquad.c`, `emg_pipeline.c` | Unit tests with synthetic raw EMG; simulation with 50Hz hum injection | Software tested; hardware not tested |
| **REQ-02** | EMG calibration & activation detection | `MOD-04` | `src/emg/emg_activation.c` | Unit tests for baseline learning; simulated contraction event sequence | Software tested; hardware not tested |
| **REQ-03** | Five FSR sensor acquisition & calibration | `MOD-05` | `src/grip/fsr_sensors.c` | Unit tests for ADS1115 (4ch) + Direct ADC (1ch); simulated load ramps | Software tested; hardware not tested |
| **REQ-04** | Grip-force threshold & over-grip detection | `MOD-06` | `src/grip/grip_force.c` | Unit tests for contact threshold & excessive force cutoff | Software tested; hardware not tested |
| **REQ-05** | Five motor direction control | `MOD-07` | `src/hal/hal_motor.c`, `src/drivers/esp32_motor.c` | Unit tests for L293D H-bridge states (FWD/REV/BRAKE/COAST) | Interface tested with mock; driver not run on hardware |
| **REQ-06** | Motor PWM speed control | `MOD-07` | `src/hal/hal_motor.c`, `src/drivers/esp32_motor.c` | Unit tests for PWM duty cycle ramps & frequency limits | Interface tested with mock; driver not run on hardware |
| **REQ-07** | Encoder position and speed measurement | `MOD-08` | `src/hal/hal_encoder.c`, `src/drivers/esp32_io.c` | Unit tests for 10-line quadrature pulse tracking & velocity derivation | Interface tested with mock; driver not run on hardware |
| **REQ-08** | Closed-loop motor control | `MOD-09` | `src/motion/closed_loop_pid.c`, `finger_control.c` | Unit tests for PID error response, anti-windup; simulated motor load physics | Software tested; hardware not tested |
| **REQ-09** | Existing servo functionality & interface | `MOD-10` | `src/hal/hal_servo.c`, `src/drivers/esp32_motor.c` | Unit tests for pulse timing & angle bounds; preserves completed servo logic | Interface tested with mock; driver not run on hardware |
| **REQ-10** | ESP32-CAM image capture | `MOD-11` | `src/hal/hal_camera.c`, `src/drivers/esp32_camera.c` | Unit tests for frame buffer acquisition; synthetic frame injection | Interface tested with mock; driver not run on hardware |
| **REQ-11** | TinyML object recognition | `MOD-12` | `src/vision/tinyml_vision.c` | Unit tests for quantized neural inference; test image evaluation | Tested on drawn shapes only; needs real photos |
| **REQ-12** | ESP32-CAM & main board communication | `MOD-13` | `src/comm/comm_protocol.c` | Unit tests for framing, checksums, timeout handling; packet loss simulation | Software tested; hardware not tested |
| **REQ-13** | Complete integrated application firmware | `MOD-15` | `src/app/hand_app.c`, `examples/` | Master state machine coordination tests; simulated end-to-end grasp lifecycle | Tested with the virtual hand; hardware not tested |
| **REQ-14** | Emergency motor stop & fault handling | `MOD-14` | `src/safety/safety_supervisor.c` | Unit tests for high-priority E-Stop latching; fault injection simulations | Software tested; hardware not tested |
| **REQ-15** | Independent module test programs | `MOD-16` | `diagnostics/diag_*` | Standalone test firmware for electronics team physical validation | Compiled; not run on hardware |
| **REQ-16** | Software simulation | `INFRA` | `src/sim/virtual_hand.c` | Hardware-independent dynamic hand simulation environment | Done; not calibrated against a real hand |
| **REQ-17** | Automated testing | `INFRA` | `tools/build_and_test.ps1`, `tests/` | Automated test runner with recorded assertion pass rates | Done |
| **REQ-18** | Integration testing at software level | `INFRA` | `tests/test_hand_software.c` | Simulated closed-loop grasp coordination linking vision, EMG, motors, FSRs | Done |
| **REQ-19** | Complete technical documentation | `DOCS` | `docs/`, `modules/` | Architecture, specification, hardware reference, integration guide | Done; hardware results to be added |
| **REQ-20** | Backups & recovery instructions | `DOCS/REPO` | not written | Tagged stable baselines, backup binaries, recovery flashing manual | Open: no recovery guide, tags or backup binaries |

---

## 4. Hardware Constraints & Status Classification

### 4.1. Core Architectural Constraints
1. **ADS1115 4-Channel Limit:** The ADS1115 cannot read five analog sensors. The architecture requires a unified 5-channel software interface that merges:
   - 4 Channels read from ADS1115 over I2C (Thumb, Index, Middle, Ring).
   - 1 Channel read from NPG Lite direct on-chip ADC (Pinky).
2. **Quadrature Encoder Pin Demand:** 5 motors $\times$ 2 channels (`EN1`, `EN2`) = 10 digital inputs. HAL must support hardware pulse counters, interrupt-driven counting, and simulated feedback.
3. **L293D Channel Allocation & Stall Limits:** 3 ICs provide 6 channels; channel 6 is disabled. L293D continuous rating (~600 mA) requires strict software stall detection to prevent driver burnout under heavy finger grip loads.
4. **GPIO Resource Constraints:** Total required GPIOs (26–32 pins) exceeds standard ESP32-C6 pin capacity. The configuration template isolates all pin assignments so pin multiplexers (e.g. PCA9685 or external encoder counters) can be introduced without modifying core algorithms.
5. **Servo Signal Placement:** MG90S signal routing remains unresolved (NPG Lite vs ESP32-CAM). The software interface supports hosting on either board.

### 4.2. Status Categories
- **Category A (Reported Completed):** Basic servo angle code, physical wiring of 6 cells, buck converters, L293D power rails, EMG electrodes, FSR dividers, and camera mounting.
- **Category B (Confirmed by Docs):** 5 motors, 5 FSRs, 10 encoder lines, ADS1115 4-channel limit, dual-MCU architecture.
- **Category C (Provisional Decisions):** GPIO16/17 for UART, GPIO22/23 for I2C, 5th FSR on NPG Lite ADC pin.
- **Category D (Unresolved):** NPG Lite board schematic/pinout, EMG signal conditioning mode, motor stall current, battery pack topology (3S2P), and servo pin assignment.

---

## 5. Revised 11-Phase Implementation Roadmap

Development proceeds strictly through the following sequence:

```text
Phase 0: Hardware-Aware Repository Documentation & Hardware Reference
Phase 1: Hardware Abstraction Layer (HAL) & Simulation Infrastructure
Phase 2: EMG Acquisition, Filtering, Calibration & Muscle Activation Detection
Phase 3: Five FSR Acquisition (ADS1115 + Direct ADC), Calibration, Grip Threshold & Over-Grip Detection
Phase 4: Five Motor Direction Control, PWM, Encoder Feedback & Closed-Loop Control
Phase 5: MG90S Servo Integration Interface (Preserving Completed Functionality)
Phase 6: ESP32-CAM OV2640 Image Capture & TinyML Recognition Pipeline
Phase 7: ESP32-CAM and NPG Lite Inter-Board Communication Protocol
Phase 8: Emergency Motor Stop, Fault Handling & Safety Supervision
Phase 9: Complete Integrated Application Firmware
Phase 10: Software Testing, Simulation Verification, Diagnostics Deliverables & Final Release
```

---

## 6. Four Official Software Completion Statuses

Progress across every module is tracked against four distinct statuses:
1. **IMPLEMENTED:** Source code and headers written, reviewed, and adhering to modular HAL interfaces.
2. **COMPILED:** Code compiles cleanly for a declared compiler target (Host-Native, RISC-V `riscv32-esp-elf-gcc`, or Xtensa `xtensa-esp32-elf-gcc`).
3. **SOFTWARE TESTED:** Automated test cases executed with recorded pass counts and assertions.
4. **SIMULATION TESTED:** Module validated in dynamic simulation against synthetic sensor and load physics.

*Physical bench tests are designated strictly as `PENDING ELECTRONICS TEAM`.*
