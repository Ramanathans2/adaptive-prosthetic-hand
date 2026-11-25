# Adaptive Prosthetic Hand - Software Repository

## 1. Project Overview

The **Adaptive Prosthetic Hand** is an advanced bionic hand control software stack engineered for real-time, low-latency, and safe multi-articulated grasp control.

The software development is executed independently of physical hardware access using a **Hardware Abstraction Layer (HAL)**, **Editable Configuration Templates**, and a **Multi-Environment Testing Strategy**.

---

## 2. Mandatory Checklist Requirements vs Implementation

The original project checklist serves as the authoritative source of requirements. All deliverables map directly to these requirements:

| Requirement ID | Original Checklist Scope | Module | Source Deliverable | Verification Focus |
| :---: | :--- | :---: | :--- | :--- |
| **REQ-01** | EMG acquisition and filtering | `MOD-03` | `src/emg_filter.c` | Digital filter response, notch & bandpass attenuation |
| **REQ-02** | EMG calibration & activation detection | `MOD-04` | `src/emg_activation.c` | Baseline noise tracking, dynamic thresholding |
| **REQ-03** | 5-Channel FSR sensor acquisition & calibration | `MOD-05` | `src/fsr_sensors.c` | Piecewise force mapping across 5 fingers |
| **REQ-04** | Grip-force threshold & over-grip detection | `MOD-06` | `src/grip_force.c` | Contact force hold & emergency over-grip cutoff |
| **REQ-05** | Five motor direction control | `MOD-07` | `src/motor_driver.c` | H-Bridge logic (Forward, Reverse, Brake, Coast) |
| **REQ-06** | Motor PWM speed control | `MOD-07` | `src/motor_driver.c` | Duty cycle ramping and frequency bounds |
| **REQ-07** | Encoder position & speed measurement | `MOD-08` | `src/encoder.c` | Pulse counting, direction detection, velocity filtering |
| **REQ-08** | Closed-loop motor control | `MOD-09` | `src/closed_loop_pid.c` | PID tracking, anti-windup, position hold |
| **REQ-09** | Existing servo functionality & interface | `MOD-10` | `src/servo_interface.c` | Pulse-width angle mapping & auxiliary actuation |
| **REQ-10** | ESP32-CAM image capture | `MOD-11` | `src/camera_driver.c` | Frame buffer acquisition & preprocessing |
| **REQ-11** | TinyML object recognition | `MOD-12` | `src/tinyml_vision.c` | Edge neural classifier for grasp target objects |
| **REQ-12** | ESP32-CAM & main board communication | `MOD-13` | `src/comm_protocol.c` | Robust packet framing, checksums, timeout handling |
| **REQ-13** | Complete integrated application firmware | `MOD-15` | `src/main_app.c` | Master grasp finite state machine & coordination |
| **REQ-14** | Emergency motor stop & fault handling | `MOD-14` | `src/safety_supervisor.c` | Deterministic fail-safe cutoff & latch recovery |
| **REQ-15** | Independent testing programs for modules | `MOD-16` | `diagnostics/diag_*.c` | 8 Standalone test utilities for electronics team |
| **REQ-16** | Software simulation | `INFRA` | `sim/` | Hardware-independent dynamic hand simulation |
| **REQ-17** | Automated testing | `INFRA` | `tests/` | Automated test runner with recorded assertions |
| **REQ-18** | Integration testing at software level | `INFRA` | `tests/` | End-to-end simulated closed-loop grasp scenarios |
| **REQ-19** | Complete technical documentation | `DOCS` | `docs/` | Architecture, specifications, guides, and manuals |
| **REQ-20** | Stable firmware backups & recovery | `DOCS/REPO` | `docs/RECOVERY.md` | Versioned tags, backup images, recovery procedures |

---

## 3. Four Separate Testing Environments

1. **Environment A: Host-Native Software Unit Tests** (Software Scope)
   - Executed on host machine using mock HAL adapters.
   - Verifies algorithmic logic, boundary values, and state transitions.
2. **Environment B: Hardware-Independent Simulation Tests** (Software Scope)
   - Dynamic simulation models running on host machine.
   - Evaluates closed-loop responses with synthetic EMG noise, motor inertia, and FSR contacts.
3. **Environment C: Target Compilation Tests** (Software Scope)
   - Cross-compiles code against target compilers (`riscv32-esp-elf-gcc` and `xtensa-esp32-elf-gcc`).
   - Verifies target compatibility, binary footprint, and header consistency.
4. **Environment D: Independent Diagnostic Firmware for Physical Testing** (Electronics Team Scope)
   - Standalone firmware (`diagnostics/diag_*.c`) handed off to the electronics team.
   - Physical execution and electrical signoff conducted on actual bench hardware.

---

## 4. Hardware Configuration & Integration

- All physical pinouts, timer frequencies, and ADC channels are configured via [config/hardware_config_template.h](config/hardware_config_template.h).
- Refer to [docs/HARDWARE_INTEGRATION_GUIDE.md](docs/HARDWARE_INTEGRATION_GUIDE.md) for bench test instructions and troubleshooting.
- Progress across all modules is tracked in [docs/TASK_TRACKER.md](docs/TASK_TRACKER.md).
