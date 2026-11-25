# Adaptive Prosthetic Hand - Software Repository

## 1. Project Overview

The **Adaptive Prosthetic Hand** is an advanced bionic hand software stack engineered for real-time, low-latency, and safe multi-articulated grasp control.

Software development is conducted independently of physical circuit access using a **Hardware Abstraction Layer (HAL)**, **Hardware Configuration Templates**, and a **Multi-Environment Testing Strategy**.

The authoritative hardware baseline is defined by the engineering project report:  
📄 **`Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx`** (analyzed in [docs/HARDWARE_REFERENCE.md](docs/HARDWARE_REFERENCE.md)).

---

## 2. Hardware Architecture & Inventory Summary

| Subsystem | Hardware Component | Electrical Details |
| :--- | :--- | :--- |
| **Main Controller** | NPG Lite ESP32-C6 | Hosts RISC-V MCU; manages EMG, FSRs, motors, encoders, safety, and master FSM. |
| **Vision Processor** | ESP32-CAM (OV2640) | Executes image acquisition and TinyML grasp object categorization. |
| **EMG Interface** | NPG Lite Analog Frontend | 6 electrode inputs + 1 reference electrode connected to NPG Lite. |
| **FSR Sensors** | 5x Piezoresistive FSRs | 5 fingertip dividers ($3.3\text{V} \rightarrow \text{FSR} \rightarrow \text{V}_{sig} \rightarrow 10\text{k}\Omega \rightarrow \text{GND}$). |
| **ADC Expansion** | ADS1115 16-Bit I2C ADC | Reads 4 FSR channels (Thumb, Index, Middle, Ring) over I2C at address 0x48. |
| **Direct ADC** | NPG Lite On-Chip ADC | Reads the 5th FSR channel (Pinky) via a verified free analog input. |
| **Motor Drivers** | 3x L293D Dual H-Bridges | 5 active motor channels + 1 disabled channel; motor supply $V_S=12\text{V}$, logic $V_{SS}=5\text{V}$. |
| **Finger Actuators** | 5x N20 Geared DC Motors | Direct drive for 5 fingers; terminals M+ and M-. |
| **Feedback Encoders**| 5x Quadrature Encoders | 10 digital feedback lines (`EN1`, `EN2` per motor) for position & speed tracking. |
| **Auxiliary Actuator**| MG90S 5V PWM Servo | Standard 50 Hz PWM; integration interface wraps completed angle control logic. |
| **Power System** | 6x 18650 Li-ion Cells | 2 buck converters (5.0V logic/camera/servo, 3.3V ADC/dividers/NPG Lite). |

---

## 3. Revised 11-Phase Implementation Sequence

Development proceeds strictly in the following phased order:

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

## 4. Four Separate Testing Environments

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

## 5. Documentation Navigation

- [docs/HARDWARE_REFERENCE.md](docs/HARDWARE_REFERENCE.md): Full hardware inventory, reported connections, electrical constraints, and unresolved questions.
- [docs/PROJECT_SPECIFICATION.md](docs/PROJECT_SPECIFICATION.md): Complete project specification, requirement traceability matrix, and boundary definition.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): Multi-layered software architecture, HAL interface definitions, and adapter patterns.
- [docs/TASK_TRACKER.md](docs/TASK_TRACKER.md): Verification matrix tracking all modules across the four official statuses.
- [config/hardware_config_template.h](config/hardware_config_template.h): Editable configuration template with explicit TODO markers for the electronics team.
- [docs/HARDWARE_INTEGRATION_GUIDE.md](docs/HARDWARE_INTEGRATION_GUIDE.md): Electronics team bench testing procedures, multimeter checks, and troubleshooting.
