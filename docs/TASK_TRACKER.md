# Adaptive Prosthetic Hand - Software Task Tracker & Verification Register

**Document Version:** 1.2.0  
**Updated:** 2026-11-25  
**Governing Reference:** `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx`  
**Rule:** All modules are tracked against the four official completion statuses: `IMPLEMENTED`, `COMPILED`, `SOFTWARE TESTED`, and `SIMULATION TESTED`. Physical hardware validation is strictly reserved for the electronics team.

---

## 1. Master Requirements & Hardware-Mapped Verification Matrix

| Req ID | Original Checklist Scope | Module ID | Hardware Component from Report | Source Deliverable | Testing Deliverable | Simulation Strategy | Status (Imp / Comp / SoftTest / SimTest) |
| :---: | :--- | :---: | :--- | :--- | :--- | :--- | :---: |
| **REQ-01** | EMG acquisition and filtering | `MOD-03` | NPG Lite EMG Interface (6 electrodes + 1 ref) | `src/emg_filter.c`, `include/emg_filter.h` | `tests/test_emg_filter.py` | Synthetic raw EMG + 50Hz hum injection | `PENDING` |
| **REQ-02** | EMG calibration & activation detection | `MOD-04` | NPG Lite EMG Interface | `src/emg_activation.c`, `include/emg_activation.h` | `tests/test_emg_activation.py` | Resting baseline vs contraction bursts | `PENDING` |
| **REQ-03** | 5 FSR sensor acquisition & calibration | `MOD-05` | 5x FSRs, 5x 10k dividers, ADS1115 (4ch) + Direct ADC (1ch) | `src/fsr_sensors.c`, `include/fsr_sensors.h` | `tests/test_fsr_sensors.py` | 5-channel simulated force load profiles | `PENDING` |
| **REQ-04** | Grip-force threshold & over-grip detection | `MOD-06` | 5x FSRs & Fingertip Contact Points | `src/grip_force.c`, `include/grip_force.h` | `tests/test_grip_force.py` | Simulated contact threshold & excessive force cutoff | `PENDING` |
| **REQ-05** | Five motor direction control | `MOD-07` | 3x L293D Drivers, 5x N20 Geared DC Motors | `src/motor_driver.c`, `include/motor_driver.h` | `tests/test_motor_driver.py` | L293D H-bridge states (FWD/REV/BRAKE/COAST) | `PENDING` |
| **REQ-06** | Motor PWM speed control | `MOD-07` | 3x L293D Drivers, 5x N20 Motors | `src/motor_driver.c`, `include/motor_driver.h` | `tests/test_motor_driver.py` | Simulated PWM duty cycle ramping & frequency check | `PENDING` |
| **REQ-07** | Encoder position and speed measurement | `MOD-08` | 5x Quadrature Encoders (10 lines: EN1 & EN2) | `src/encoder.c`, `include/encoder.h` | `tests/test_encoder.py` | Synthetic quadrature pulse generation & tick tracking | `PENDING` |
| **REQ-08** | Closed-loop motor control | `MOD-09` | 5x N20 Motors, Encoders, L293D Drivers | `src/closed_loop_pid.c`, `include/closed_loop_pid.h`| `tests/test_closed_loop_pid.py` | Virtual motor physics model (inertia, friction, stall) | `PENDING` |
| **REQ-09** | Existing servo functionality & interface | `MOD-10` | MG90S 5V Servo (completed angle logic) | `src/servo_interface.c`, `include/servo_interface.h`| `tests/test_servo_interface.py` | Pulse-width timing & calibrated angle limit checks | `PENDING` |
| **REQ-10** | ESP32-CAM image capture | `MOD-11` | ESP32-CAM Board with OV2640 Sensor | `src/camera_driver.c`, `include/camera_driver.h` | `tests/test_camera_driver.py` | Synthetic frame buffer injection | `PENDING` |
| **REQ-11** | TinyML object recognition | `MOD-12` | ESP32-CAM Neural Inference Engine | `src/tinyml_vision.c`, `include/tinyml_vision.h` | `tests/test_tinyml_vision.py` | Quantized neural inference on test image suite | `PENDING` |
| **REQ-12** | ESP32-CAM & NPG Lite communication | `MOD-13` | Inter-Board UART (provisional GPIO16/17) | `src/comm_protocol.c`, `include/comm_protocol.h` | `tests/test_comm_protocol.py` | Packet loss, bit corruption & timeout simulation | `PENDING` |
| **REQ-13** | Complete integrated application firmware | `MOD-15` | NPG Lite ESP32-C6 Master Controller | `src/main_app.c`, `include/main_app.h` | `tests/test_integration.py` | Simulated end-to-end grasp lifecycle | `PENDING` |
| **REQ-14** | Emergency motor stop & fault handling | `MOD-14` | E-Stop Switch, L293D Power, Battery Rail | `src/safety_supervisor.c`, `include/safety_supervisor.h`| `tests/test_safety_supervisor.py`| Fault injection simulation (over-grip, stall, comm loss)| `PENDING` |
| **REQ-15** | Independent module test programs | `MOD-16` | Standalone Hardware Test Suite | `diagnostics/diag_*.c` | Diagnostics build tests | Mock hardware bench simulation | `PENDING` |
| **REQ-16** | Software simulation | `INFRA` | Virtual Hand Dynamic Model | `sim/sim_hand_physics.py` | Simulation test runners | Full virtual hand physics & sensor simulator | `PENDING` |
| **REQ-17** | Automated testing | `INFRA` | Automated Test Harness | `tests/run_all_tests.py` | Continuous test runner | Automated execution of all test suites | `PENDING` |
| **REQ-18** | Integration testing at software level | `INFRA` | Closed-Loop Grasp Coordinator | `tests/test_end_to_end.py` | Multi-subsystem runner | End-to-end grasp scenario evaluation | `PENDING` |
| **REQ-19** | Complete technical documentation | `DOCS` | Engineering Manuals & Specifications | `docs/*.md` | Doc completeness review | Traceability matrix audit | `IN_PROGRESS` |
| **REQ-20** | Backups & recovery instructions | `DOCS/REPO`| Git Tags, Firmware Binaries | Git tags, `docs/RECOVERY.md` | Tag verification drill | Recovery flashing simulation | `PENDING` |

---

## 2. 11-Phase Implementation Roadmap Tracking

| Phase | Phase Scope | Core Deliverables | Phase Status |
| :---: | :--- | :--- | :---: |
| **Phase 0** | **Hardware-Aware Repository Documentation** | `HARDWARE_REFERENCE.md`, updated specifications, architecture, and task tracker | **IN PROGRESS (Current Turn)** |
| **Phase 1** | **HAL & Simulation Infrastructure** | Abstract interfaces (`hal_*.h`), mock adapters, simulation harness | `PENDING` |
| **Phase 2** | **EMG Acquisition, Filtering & Activation** | `emg_filter.c/.h`, `emg_activation.c/.h`, DSP notch/bandpass tests | `PENDING` |
| **Phase 3** | **Five FSR Acquisition & Grip Thresholding** | `fsr_sensors.c/.h`, `grip_force.c/.h`, ADS1115 + Direct ADC driver | `PENDING` |
| **Phase 4** | **Five Motor Direction, PWM, Encoders & PID** | `motor_driver.c/.h`, `encoder.c/.h`, `closed_loop_pid.c/.h` | `PENDING` |
| **Phase 5** | **MG90S Servo Integration Interface** | `servo_interface.c/.h` wrapping completed servo angle functionality | `PENDING` |
| **Phase 6** | **ESP32-CAM Image Capture & TinyML Recognition** | `camera_driver.c/.h`, `tinyml_vision.c/.h` | `PENDING` |
| **Phase 7** | **ESP32-CAM and NPG Lite Communication** | `comm_protocol.c/.h`, UART packet framing, CRC16, timeout handling | `PENDING` |
| **Phase 8** | **Emergency Stop, Fault Handling & Safety** | `safety_supervisor.c/.h`, over-grip, stall, low battery, and E-Stop | `PENDING` |
| **Phase 9** | **Complete Integrated Application Firmware** | `main_app.c/.h`, master grasp finite state machine | `PENDING` |
| **Phase 10** | **Testing, Simulation, Diagnostics & Release** | Full test runs, 8 diagnostic programs, documentation, and backups | `PENDING` |

---

## 3. Hardware Diagnostics Deliverables (For Electronics Team Physical Validation)

| Diagnostic Program | Target Hardware Tested | Intended Board | Software Implementation | Target Compilation | Physical Execution Status |
| :--- | :--- | :--- | :---: | :---: | :---: |
| `diag_emg_benchmark.c` | NPG Lite EMG Frontend (6 electrodes + 1 ref) | NPG Lite ESP32-C6 | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_fsr_5channel.c` | ADS1115 (4ch) + Direct ADC (1ch) + 10k dividers | NPG Lite ESP32-C6 | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_motor_directional.c` | 3x L293D Drivers, 5x N20 Geared DC Motors | NPG Lite ESP32-C6 | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_encoder_tracking.c` | 5x Encoders (10 lines: EN1 & EN2 per motor) | NPG Lite ESP32-C6 | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_servo_sweep.c` | MG90S 5V Servo 50 Hz PWM angle sweep | NPG Lite ESP32-C6 | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_camera_capture.c` | ESP32-CAM OV2640 Frame Acquisition | ESP32-CAM | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_interboard_comm.c` | UART Packet Ping-Pong & CRC16 Check | Both Boards | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_emergency_stop.c` | Hardware E-Stop pin trigger & power cutoff | NPG Lite ESP32-C6 | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
