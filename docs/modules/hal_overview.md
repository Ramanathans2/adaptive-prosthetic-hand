# Hardware Abstraction Layer (HAL) Overview

**Module ID:** `MOD-01`  
**Status:** IMPLEMENTED, COMPILED, SOFTWARE TESTED, SIMULATION TESTED  
**Date:** 2026-11-26  

---

## 1. Architectural Purpose

The **Hardware Abstraction Layer (HAL)** provides a uniform, decoupled interface between the prosthetic hand's core control algorithms and the physical microcontrollers (NPG Lite ESP32-C6 and ESP32-CAM).

It strictly enforces the **Dual-Adapter Pattern**:
1. **Real Hardware Adapters:** Wrap platform-specific hardware peripheral drivers (ESP-IDF / Arduino registers) without exposing hardware details to application code.
2. **Desktop Mock Adapters:** Provide fully deterministic, simulated peripheral implementations for host-native unit testing, algorithm verification, and scenario simulation.

```text
       Core Algorithm Layer (EMG Filter, PID, State Machine)
                                  |
                                  v
                      Subsystem HAL Interface
                                  |
            +---------------------+---------------------+
            |                                           |
            v                                           v
   Real Hardware Adapter                     Desktop Mock Adapter
   (NPG Lite ESP32-C6 / CAM)                 (Host-Native Test Harness)
```

---

## 2. Subsystem Interface Registry

| Subsystem | Header | Dispatcher | Mock Implementation | Hardware Component from Report |
| :--- | :--- | :--- | :--- | :--- |
| **EMG** | `hal/hal_emg.h` | `src/hal/hal_emg.c` | `src/mock/mock_emg.c` | NPG Lite EMG Frontend (6 electrodes + 1 ref) |
| **ADS1115** | `hal/hal_ads1115.h` | `src/hal/hal_ads1115.c` | `src/mock/mock_ads1115.c` | 4-Channel I2C ADC (Thumb, Index, Middle, Ring FSRs) |
| **Direct ADC** | `hal/hal_adc_direct.h` | `src/hal/hal_adc_direct.c`| `src/mock/mock_adc_direct.c` | NPG Lite Direct ADC Input (Pinky FSR) |
| **Motors** | `hal/hal_motor.h` | `src/hal/hal_motor.c` | `src/mock/mock_motor.c` | 3x L293D Dual H-Bridges, 5x N20 Geared DC Motors |
| **Encoders** | `hal/hal_encoder.h` | `src/hal/hal_encoder.c` | `src/mock/mock_encoder.c` | 5x Quadrature Encoders (10 lines: EN1 & EN2) |
| **Servo** | `hal/hal_servo.h` | `src/hal/hal_servo.c` | `src/mock/mock_servo.c` | MG90S 5V Auxiliary Servo (Completed angle logic) |
| **Camera** | `hal/hal_camera.h` | `src/hal/hal_camera.c` | `src/mock/mock_camera.c` | ESP32-CAM Board with OV2640 Image Sensor |
| **Comm** | `hal/hal_comm.h` | `src/hal/hal_comm.c` | `src/mock/mock_comm.c` | Inter-Board UART Link (Provisional GPIO16/17) |
| **Safety** | `hal/hal_safety.h` | `src/hal/hal_safety.c` | `src/mock/mock_safety.c` | Safety Supervisor, E-Stop Switch, L293D Power Kill |

---

## 3. Common Error Codes (`hal_common.h`)

All HAL operations return a standardized `hal_status_t` enum:
- `HAL_OK (0)`: Operation succeeded.
- `HAL_ERR_GENERIC (-1)`: General unspecified error.
- `HAL_ERR_INVALID_ARG (-2)`: Null pointer, channel out of range, or invalid parameter.
- `HAL_ERR_NOT_INITIALIZED (-3)`: Subsystem not yet initialized.
- `HAL_ERR_TIMEOUT (-5)`: Hardware or communication operation timed out.
- `HAL_ERR_BUSY (-6)`: Hardware conversion or buffer currently locked.
- `HAL_ERR_OUT_OF_RANGE (-7)`: Value violates configured physical/mechanical limits.
- `HAL_ERR_IO (-8)`: Underlying I2C, UART, or bus transmission failure.
- `HAL_ERR_SAFETY_INTERLOCK (-10)`: Operation blocked because emergency stop is active.

---

## 4. Compilation Verification

The HAL interfaces and mock implementations have been verified against both target cross-compilers:
- `riscv32-esp-elf-gcc` (crosstool-NG esp-14.2.0, Target: NPG Lite ESP32-C6)
- `xtensa-esp32-elf-gcc` (crosstool-NG esp-14.2.0, Target: ESP32-CAM)
Build flags: `-std=c99 -Wall -Wextra -Iinclude -c`
Result: **Zero errors, zero warnings**.
