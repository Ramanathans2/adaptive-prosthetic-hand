# Adaptive Prosthetic Hand - Master README & Repository Overview

## Project Overview

The **Adaptive Prosthetic Hand** is an advanced upper-limb bionic prosthesis software stack engineered for real-time, low-latency, and safe multi-articulated grasp control.

The software architecture is decoupled from physical hardware through a comprehensive **Hardware Abstraction Layer (HAL)** and **Editable Configuration Templates**.

### System Architecture Highlights:
- **Dual-MCU Architecture:**
  - **ESP32-C6 (Main Node):** Real-time DSP EMG filtering, 5-channel FSR force acquisition, 5-channel closed-loop DC motor control with quadrature encoder feedback, auxiliary servo profiling, and fault/emergency stop handling.
  - **ESP32-CAM (Vision Node):** Real-time image capture and TinyML object categorization for predictive grasp selection.
- **Real-Time Safety Supervisor:** Continuous over-grip detection, stall detection, and fail-safe emergency motor cutoff.
- **Robust Inter-Board Protocol:** High-speed, packetized, CRC16-protected binary communication protocol.

---

## Repository Directory Structure

```text
├── config/
│   └── hardware_config_template.h     # Configurable pinout, timer, and sensor templates
├── docs/
│   ├── ARCHITECTURE.md                 # Multi-layered software architecture specification
│   ├── PROJECT_SPECIFICATION.md        # Comprehensive project specification & scope
│   ├── TASK_TRACKER.md                 # 4-status verification matrix & audit trail
│   └── HARDWARE_INTEGRATION_GUIDE.md   # Electronics team test manual & diagnostics guide
├── include/                            # Public header files & HAL interface definitions
├── src/                                # Core algorithmic modules (hardware-independent)
├── diagnostics/                        # Standalone test firmware for electronics team
├── sim/                                # Simulation models & synthetic test traces
└── tests/                              # Automated host unit test suites & test runners
```

---

## Software Completion Status Model

Every module in this repository is tracked against four official statuses in [TASK_TRACKER.md](docs/TASK_TRACKER.md):
1. **IMPLEMENTED:** Complete source and header files.
2. **COMPILED:** Verified compilation for target (Host-Native vs ESP32 target).
3. **SOFTWARE TESTED:** Automated test suites executed with passing assertion counts.
4. **SIMULATION TESTED:** End-to-end simulation verified against synthetic physical dynamics.

*Note: Physical circuit integration and physical test verification are the exclusive responsibility of the electronics team.*

---

## Instructions for Hardware / Electronics Contributors

1. Copy `config/hardware_config_template.h` to `config/hardware_config.h`.
2. Configure physical pin numbers, ADC channels, and motor PWM settings.
3. Refer to [HARDWARE_INTEGRATION_GUIDE.md](docs/HARDWARE_INTEGRATION_GUIDE.md) to run the diagnostic test suite on physical hardware.
