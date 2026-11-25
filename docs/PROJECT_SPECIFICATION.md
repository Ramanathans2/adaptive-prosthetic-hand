# Adaptive Prosthetic Hand - Software Project Specification

**Document Version:** 1.0.0  
**Status:** Approved Foundation / Active Development Directive  
**Date:** 2026-11-25  
**Target Platform:** ESP32-C6 (Main Controller) & ESP32-CAM (Vision/TinyML Subsystem)  

---

## 1. Executive Summary & Objective

This specification establishes the software engineering baseline for the **Adaptive Prosthetic Hand** project. The primary objective is to complete the entire programming and software development independently, without requiring physical access to the electronic circuits or assembled mechanical hardware during software development.

The software deliverable is an independent, modular, compiled, software-tested, simulation-tested, and integration-ready software repository. Physical circuit integration, physical upload, electrical verification, and physical hardware testing are explicitly assigned to the electronics team.

---

## 2. Scope of Software Development

The software implementation covers every required subsystem:

1. **EMG Acquisition & Filtering:** Multi-stage digital filtering (notch filter for 50/60 Hz mains, bandpass for 20-450 Hz muscle activation band, rectified envelope extraction).
2. **EMG Calibration & Muscle Activation Detection:** Baseline noise calibration, dynamic threshold calculation, fatigue estimation, and activation event detection.
3. **5-Channel FSR Sensor Acquisition & Calibration:** Individual thumb, index, middle, ring, and pinky force sensing resistor ADC acquisition, piecewise linear calibration, and pressure mapping.
4. **Grip-Force Threshold & Over-Grip Detection:** Normal force monitoring, slip/contact detection, emergency over-grip cutoff, and force stabilization.
5. **5-Motor Direction Control:** H-bridge direction logic (forward/reverse/brake/coast) for all five finger actuator channels.
6. **Motor PWM Speed Control:** Configurable frequency/resolution PWM generation with ramp-up/ramp-down rate limiting.
7. **Encoder Position & Speed Measurement:** Quadrature/pulse encoder interrupt counting, position tracking, velocity filtering, and limit detection.
8. **Closed-Loop Motor Control:** Multi-channel PID / feed-forward trajectory tracking with anti-windup, position hold, and current/force limit integration.
9. **Existing Servo Functionality & Integration Interface:** Compatibility wrapper and pulse-timing control for existing servo-driven mechanical linkages (e.g., wrist rotation or thumb opposability).
10. **ESP32-CAM Image Capture:** Camera driver abstraction, frame buffer management, sensor configuration, and capture trigger coordination.
11. **TinyML Object Recognition:** Edge neural network inference pipeline running on ESP32-CAM for target grasp object categorization (e.g., cylindrical, spherical, precision pinch, lateral key grasp).
12. **ESP32-CAM and ESP32-C6 Inter-Board Communication:** Robust serial/UART packetized protocol with frame sync, CRC16 error detection, timeout recovery, and heartbeat verification.
13. **Complete Integrated Application Firmware:** Central finite state machine (FSM) coordinating vision context, EMG muscle triggers, automated grip selection, closed-loop multi-finger actuation, and FSR feedback.
14. **Emergency Motor Stop & Fault Handling:** Deterministic, high-priority safety supervisor reacting to over-grip, stall detection, communication loss, sensor disconnect, and manual override.
15. **Independent Hardware Diagnostics Suite:** Standalone test utilities designed for the electronics team to verify physical hardware subsystems.
16. **Simulation & Automated Testing:** Comprehensive host-native test runners, synthetic signal injection, mock hardware interfaces, and end-to-end simulated scenarios.
17. **Documentation & Recovery:** Hardware integration guides, configuration manuals, stable firmware recovery instructions, and verification evidence.

---

## 3. Hardware Access Limitations & Abstraction Principles

To ensure software development proceeds rapidly and robustly without physical circuit access:

1. **No Assumed Physical Connections:** No hardcoded GPIO pin numbers, timers, or ADC channels in core algorithmic code.
2. **Hardware Abstraction Layer (HAL):** All peripheral access (ADC, GPIO, PWM, Timers, UART, Camera) is mediated through strict C/C++ abstract interfaces and function pointer structures.
3. **Editable Configuration Templates:** All physical hardware parameters (pin mappings, reference voltages, ADC resolutions, encoder ticks per revolution, motor PWM frequencies) reside in centralized, clearly commented configuration headers (`config/hardware_config_template.h`).
4. **Deterministic Mock Implementations:** Every HAL interface has a corresponding mock/simulation implementation allowing pure host-native software compilation and automated verification.
5. **No False Hardware Claims:** Software verification is strictly segregated from physical verification. No claims of physical circuit integration or physical verification will be made by software artifacts.

---

## 4. Software Completion Status Criteria

Every software module is tracked against four official completion statuses:

| Status | Exact Meaning | Required Evidence |
| :--- | :--- | :--- |
| **1. IMPLEMENTED** | Source code and headers are fully written, adhering to modular interfaces and MISRA/clean-code standards. | Source files in `src/`, headers in `include/`, configuration templates in `config/`. |
| **2. COMPILED** | Code successfully builds under a designated, documented compiler target. Host-native test binaries and ESP-IDF/Arduino target builds are explicitly distinguished. | Clean build log with zero errors; identified compiler (e.g., host-native GCC/Clang, or target xtensa/riscv32 GCC). |
| **3. SOFTWARE TESTED** | Unit and functional test suites executed against mock interfaces, testing boundary conditions, nominal operations, and error handling. | Test execution logs, automated assertion passes, test case definitions in `tests/`. |
| **4. SIMULATION TESTED** | Module evaluated in an end-to-end simulated environment using synthetic sensor traces, dynamic load models, and fault injections. | Simulation scripts, input trace datasets, timing/response logs, and state transition recordings in `sim/`. |

---

## 5. Responsibility Boundary

```
+-------------------------------------------------------------------------+
|                  SOFTWARE RESPONSIBILITY (THIS REPOSITORY)              |
| - Complete algorithmic source code & modular headers                    |
| - Hardware Abstraction Layer (HAL) & Mock Harnesses                     |
| - Configurable Hardware Templates (pinouts, timers, calibration gains)  |
| - Standalone Diagnostic & Test Utilities for Hardware Teams             |
| - Automated Unit Tests, Software Tests & Verification Evidence          |
| - Dynamic Simulation Models (EMG traces, FSR pressure, motor physics)   |
| - Integrated Application Firmware (FSM & Closed-Loop Control)           |
| - Build, Deployment, Recovery & Hardware Integration Documentation      |
+-------------------------------------------------------------------------+
                                    | Hand-off & Test Procedures
                                    v
+-------------------------------------------------------------------------+
|                    ELECTRONICS & HARDWARE RESPONSIBILITY                |
| - Confirmation of circuit schematics, wiring, and pinouts               |
| - Verification of power supply rails, level shifters, and motor drivers |
| - Filling out `hardware_config.h` from template                         |
| - Flashing compiled firmware onto physical ESP32-C6 & ESP32-CAM boards  |
| - Running Hardware Diagnostic Utilities on actual bench setup           |
| - Physical calibration with mechanical hand prosthesis                  |
| - Physical system integration and safety acceptance testing             |
+-------------------------------------------------------------------------+
```
