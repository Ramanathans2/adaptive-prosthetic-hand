# Adaptive Prosthetic Hand - Software Task Tracker & Verification Register

**Document Version:** 1.1.0  
**Updated:** 2026-11-25  
**Governing Rule:** All modules must be systematically tracked against the four official completion statuses: `IMPLEMENTED`, `COMPILED`, `SOFTWARE TESTED`, and `SIMULATION TESTED`. Physical hardware testing is exclusively reserved for the electronics team.

---

## 1. Master Requirements & Module Verification Matrix

| Req ID | Original Checklist Requirement | Module ID | Source Deliverable | Testing Deliverable | Simulation Strategy | Docs Deliverable | IMPLEMENTED | COMPILED | SOFTWARE TESTED | SIMULATION TESTED |
| :---: | :--- | :---: | :--- | :--- | :--- | :--- | :---: | :---: | :---: | :---: |
| **REQ-01** | EMG acquisition and filtering | `MOD-03` | `src/emg_filter.c`, `include/emg_filter.h` | `tests/test_emg_filter.py` / C test runner | Synthetic noisy EMG trace with 50Hz hum injection | `docs/modules/emg_filter.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-02** | EMG calibration and muscle activation detection | `MOD-04` | `src/emg_activation.c`, `include/emg_activation.h` | `tests/test_emg_activation.py` | Simulated resting vs contraction signal sequences | `docs/modules/emg_activation.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-03** | Five FSR sensor acquisition and calibration | `MOD-05` | `src/fsr_sensors.c`, `include/fsr_sensors.h` | `tests/test_fsr_sensors.py` | 5-channel simulated force load profiles | `docs/modules/fsr_sensors.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-04** | Grip-force threshold and over-grip detection | `MOD-06` | `src/grip_force.c`, `include/grip_force.h` | `tests/test_grip_force.py` | Simulated dynamic contact and excessive pressure spike | `docs/modules/grip_force.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-05** | Five motor direction control | `MOD-07` | `src/motor_driver.c`, `include/motor_driver.h` | `tests/test_motor_driver.py` | H-bridge direction verification in mock harness | `docs/modules/motor_driver.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-06** | Motor PWM speed control | `MOD-07` | `src/motor_driver.c`, `include/motor_driver.h` | `tests/test_motor_driver.py` | Simulated PWM duty cycle ramping and frequency bounds | `docs/modules/motor_driver.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-07** | Encoder position and speed measurement | `MOD-08` | `src/encoder.c`, `include/encoder.h` | `tests/test_encoder.py` | Synthetic quadrature pulse generation & tick counting | `docs/modules/encoder.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-08** | Closed-loop motor control | `MOD-09` | `src/closed_loop_pid.c`, `include/closed_loop_pid.h`| `tests/test_closed_loop_pid.py` | Virtual motor physics model (inertia, friction, stall) | `docs/modules/closed_loop_pid.md`| `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-09** | Existing servo functionality & integration | `MOD-10` | `src/servo_interface.c`, `include/servo_interface.h`| `tests/test_servo_interface.py` | Simulated angle tracking & pulse-width timing check | `docs/modules/servo_interface.md`| `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-10** | ESP32-CAM image capture | `MOD-11` | `src/camera_driver.c`, `include/camera_driver.h` | `tests/test_camera_driver.py` | Synthetic frame injection buffer | `docs/modules/camera_driver.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-11** | TinyML object recognition | `MOD-12` | `src/tinyml_vision.c`, `include/tinyml_vision.h` | `tests/test_tinyml_vision.py` | Static test image inference validation | `docs/modules/tinyml_vision.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-12** | ESP32-CAM & main board communication | `MOD-13` | `src/comm_protocol.c`, `include/comm_protocol.h` | `tests/test_comm_protocol.py` | Packet loss, bit corruption & timeout simulation | `docs/modules/comm_protocol.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-13** | Complete integrated application firmware | `MOD-15` | `src/main_app.c`, `include/main_app.h` | `tests/test_integration.py` | End-to-end grasp lifecycle simulation | `docs/INTEGRATION_MANUAL.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-14** | Emergency motor stop and fault handling | `MOD-14` | `src/safety_supervisor.c`, `include/safety_supervisor.h`| `tests/test_safety_supervisor.py`| Fault injection simulation (over-grip, stall, comm loss)| `docs/SAFETY_MANUAL.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-15** | Independent testing programs for modules | `MOD-16` | `diagnostics/diag_*.c` | Diagnostics build tests | Mock hardware bench simulation | `docs/HARDWARE_INTEGRATION_GUIDE.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-16** | Software simulation | `INFRA` | `sim/sim_hand_physics.py` | Simulation test runners | Full virtual hand physics & sensor simulator | `sim/README.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-17** | Automated testing | `INFRA` | `tests/run_all_tests.py` | Continuous test runner | Automated execution of all test suites | `tests/README.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-18** | Integration testing at software level | `INFRA` | `tests/test_end_to_end.py` | Multi-subsystem integration runner | End-to-end scenario evaluation | `docs/INTEGRATION_TEST_REPORT.md`| `PENDING` | `PENDING` | `PENDING` | `PENDING` |
| **REQ-19** | Complete technical documentation | `DOCS` | `docs/*.md` | Doc review & completeness check | Traceability audit | `docs/INDEX.md` | `IN_PROGRESS` | `N/A` | `N/A` | `N/A` |
| **REQ-20** | Stable firmware backups & recovery instructions| `DOCS/REPO` | Git release tags, `firmware_backup/` | Tag verification & recovery drill | Recovery flashing simulation | `docs/RECOVERY.md` | `PENDING` | `PENDING` | `PENDING` | `PENDING` |

---

## 2. Hardware Diagnostics Deliverables (For Electronics Team Physical Validation)

These programs are prepared as standalone firmware for the electronics team to execute on bench setups. Physical results are strictly reserved for the electronics team.

| Diagnostic Firmware | Target Subsystem | Intended Board | Software Implementation | Cross-Compilation Status | Physical Hardware Execution |
| :--- | :--- | :--- | :---: | :---: | :---: |
| `diag_emg_benchmark.c` | EMG ADC signal chain & noise floor | Main Board (ESP32-C6) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_fsr_5channel.c` | 5-Channel FSR ADC linearity & contact | Main Board (ESP32-C6) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_motor_directional.c` | 5 DC motors H-bridge forward/reverse/brake | Main Board (ESP32-C6) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_encoder_tracking.c` | 5 Encoders pulse accumulation & velocity | Main Board (ESP32-C6) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_servo_sweep.c` | Auxiliary Servo 50 Hz PWM angle sweep | Main Board (ESP32-C6) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_camera_capture.c` | ESP32-CAM frame buffer capture & test image | Vision Board (ESP32-CAM) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_interboard_comm.c` | High-speed inter-board packet ping-pong & CRC | Both Boards | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |
| `diag_emergency_stop.c` | Hardware E-Stop pin trigger & power cutoff | Main Board (ESP32-C6) | `PENDING` | `PENDING` | `PENDING ELECTRONICS TEAM` |

---

## 3. Detailed Audit Log

| Date | Requirement ID | Action Taken | Target / Context | Verification Evidence | Notes |
| :--- | :---: | :--- | :--- | :--- | :--- |
| 2026-11-25 | `ALL` | Full pre-implementation alignment | Repository specification | Updated architecture, tracker, and config | Preserved original requirements, established 4-status matrix |
