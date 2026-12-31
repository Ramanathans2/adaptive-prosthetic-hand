# Adaptive Prosthetic Hand - Software Architecture Specification

**Document Version:** 1.2.0  
**Status:** Pre-Implementation Baseline  
**Date:** 2026-11-25  
**Primary Hardware Reference:** `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx`  

---

## 1. Hardware Architecture Alignment

The software architecture directly reflects the components, connections, and power distribution established in the engineering project report:

```text
+---------------------------------------------------------------------------------------------------+
|                                      POWER ARCHITECTURE                                           |
|  - 6x 18650 Li-ion Cells (Provisional 3S2P Topology -> 11.1V Nom / 12.6V Peak)                    |
|  - Motor Rail (VS, Pin 8 on 3x L293D): Direct un-stepped battery voltage via fuse/switch          |
|  - Regulated 5.0V Rail: Buck Converter #1 -> L293D VSS (Pin 16), ESP32-CAM 5V, MG90S Servo VCC   |
|  - Regulated 3.3V Rail: Buck Converter #2 -> ADS1115 VDD, 5x FSR Dividers (10k), NPG Lite 3V3     |
|  - Common Signal Ground with separated high-current motor return paths                            |
+---------------------------------------------------------------------------------------------------+

+-------------------------------------+                +--------------------------------------------+
|        ESP32-CAM VISION NODE        |                |          NPG LITE ESP32-C6 MAIN NODE       |
|                                     |                |                                            |
| - OV2640 Camera Sensor              |     UART       | - 6 EMG Electrodes + 1 Ref Frontend        |
| - Grayscale Frame Acquisition       | <============> | - 4x FSRs via ADS1115 I2C (A0,A1,A2,A3)    |
| - Quantized TinyML Inference Engine | (Configurable) | - 1x FSR via Direct NPG Lite ADC Pin       |
| - Object / Grasp Class Broadcast    |                | - 5x N20 Geared DC Motors via 3x L293D     |
|                                     |                | - 5x Quadrature Encoders (10 Signal Lines) |
|                                     |                | - 1x MG90S Servo Integration Interface    |
|                                     |                | - Safety Supervisor & E-Stop Logic         |
+-------------------------------------+                +--------------------------------------------+
```

---

## 2. Hardware Abstraction Layer (HAL) & Required Software Interfaces

To isolate algorithms from physical hardware and provide comprehensive testing support, ten dedicated software interfaces are established. Each interface provides:
1. An abstract API function-pointer table.
2. A **Real Hardware Adapter** for execution on target ESP32 hardware.
3. A **Mock / Simulated Adapter** for host-native testing and simulation.

```text
                +-----------------------------------------------------------+
                |                 CORE ALGORITHMIC MODULES                  |
                |  - EMG Filter & Activation Engine                         |
                |  - Unified 5-Channel FSR Force Calibrator                 |
                |  - Closed-Loop Multi-Axis PID Motor Controller            |
                |  - TinyML Grasp Classifier & Inter-Board Protocol         |
                +-----------------------------+-----------------------------+
                                              |
                                              v
                +-----------------------------------------------------------+
                |                HARDWARE ABSTRACTION LAYER                 |
                +-----------------------------+-----------------------------+
                                              |
                     +------------------------+------------------------+
                     |                                                 |
                     v                                                 v
+-----------------------------------------+   +-----------------------------------------+
|          REAL HARDWARE ADAPTERS         |   |         MOCK / SIMULATED ADAPTERS       |
|  - Configured via hardware_config.h     |   |  - Host-native software execution       |
|  - Uses real ESP32-C6 / CAM registers   |   |  - Injects synthetic sensor waveforms   |
|  - Zero GPIOs hardcoded in core logic   |   |  - Models motor inertia & stall physics |
|  - Flashed by electronics team          |   |  - 100% deterministic unit tests        |
+-----------------------------------------+   +-----------------------------------------+
```

### 2.1. NPG Lite EMG Acquisition Interface (`hal_emg_interface_t`)
- **Full module documentation:** [modules/emg_processing/README.md](../modules/emg_processing/README.md).
- **Driver vtable:** `init(const emg_config_t *)`, `read_sample(emg_sample_t *)`, `get_status(emg_status_t *)`, `set_mode(emg_mode_t)`, `deinit()`. Public wrappers are `hal_emg_*` in `src/hal/hal_emg.h`. The interface is **single-channel**.
- **Processing layer (MOD-03):** `src/emg/` (acquisition with validation and ring buffer, biquad HP/notch/LP, MAV/RMS envelope, signal quality, RAW/PRECONDITIONED pipeline).
- **Real Adapter (`src/drivers/esp32_adc.c`, not yet run on hardware):** timer sampling into a driver queue; fills `raw_counts`, `voltage_mv`, `timestamp_us`, `status`.
- **Mock Adapter:** deterministic sinusoidal scenarios plus sample injection; timestamps follow the configured sampling rate.

### 2.2. ADS1115 Four-Channel Acquisition Interface (`hal_ads1115_interface_t`)
- **API Functions:** `init()`, `configure_gain()`, `read_channel_raw(uint8_t ch)`, `read_channel_mv(uint8_t ch)`.
- **Real Adapter:** Communicates over I2C (provisional SDA=GPIO23, SCL=GPIO22) at address 0x48 to read differential/single-ended registers for channels A0–A3.
- **Mock Adapter:** Returns programmable simulated millivolt values corresponding to fingertip pressure on Thumb, Index, Middle, and Ring fingers.

### 2.3. Fifth FSR Direct ADC Interface (`hal_adc_direct_t`)
- **API Functions:** `init(uint8_t pin)`, `read_raw()`, `read_voltage_mv()`.
- **Real Adapter:** Direct one-shot or continuous ADC read on a verified free ADC pin on NPG Lite.
- **Mock Adapter:** Injects simulated millivolt values for Pinky finger pressure.

### 2.4. Unified Five-Channel FSR Manager (`fsr_manager_t`)
- **Purpose:** Abstract away the hybrid architecture (4 channels on I2C ADS1115 + 1 channel on direct ADC) so that upper-level algorithms observe a seamless 5-channel force array:
  $$\vec{F} = [F_{thumb}, F_{index}, F_{middle}, F_{ring}, F_{pinky}]$$
- Merges reads, normalizes voltages, executes piecewise calibration, and computes grip-force thresholds.

### 2.5. Five-Channel L293D Motor Interface (`hal_motor_interface_t`)
- **Full module documentation:** [modules/motor_control/README.md](../modules/motor_control/README.md).
- **Driver vtable:** `init(uint8_t channel, const motor_channel_config_t *)`, `set_direction(uint8_t channel, motor_direction_t)`, `set_pwm(uint8_t channel, uint8_t duty_cycle)`, `set_speed(...)`, `stop(uint8_t channel, bool active_brake)`, `stop_all(bool)`, `get_status(uint8_t channel, motor_status_t *)`, `deinit(uint8_t channel)`. Public wrappers are `hal_motor_*` in `src/hal/hal_motor.h`.
- **Direction Modes:** `MOTOR_DIR_COAST`, `MOTOR_DIR_FORWARD` (IN1=1, IN2=0), `MOTOR_DIR_REVERSE` (IN1=0, IN2=1), `MOTOR_DIR_BRAKE` (IN1=1, IN2=1). Other values are rejected with `HAL_ERR_INVALID_ARG`.
- **Duty limit:** the HAL rejects duty above `floor((2^bits - 1) * max_duty_percent / 100)` (242 at 8-bit / 95 %) with `HAL_ERR_OUT_OF_RANGE`.
- **Driver Allocation:** 3x L293D ICs provide 6 channels; channel 6 is held disabled in hardware.
- **Real Adapter (`src/drivers/esp32_motor.c`, not yet run on hardware):** drives GPIO direction pins and LEDC PWM channels, or a PCA9685.
- **Mock Adapter:** records commanded direction and duty and derives SYNTHETIC speed, current and stall status.

### 2.6. Five-Channel Encoder Interface (`hal_encoder_interface_t`)
- **API Functions:** `init()`, `get_ticks(uint8_t motor_idx)`, `reset_ticks(uint8_t motor_idx)`, `get_velocity(uint8_t motor_idx)`.
- **Real Adapter:** Connects to 10 digital inputs (`EN1`, `EN2` for 5 motors); handles hardware pulse counting / PCNT or edge interrupts.
- **Mock Adapter:** Updates encoder counts dynamically based on simulated motor speed and direction from the motor physics model.

### 2.7. MG90S Servo Integration Interface (`hal_servo_interface_t`)
- **API Functions:** `init()`, `set_angle(uint8_t angle_deg)`, `set_pulse_us(uint16_t pulse_us)`, `get_angle()`.
- **Scope:** Wraps and preserves the completed servo angle control code, exposing a clean interface to the central state machine.
- **Real Adapter:** Generates 50 Hz PWM on designated GPIO (with travel limits calibrated in `hardware_config.h`).
- **Mock Adapter:** Tracks target vs current simulated servo position.

### 2.8. ESP32-CAM OV2640 Capture Interface (`hal_camera_interface_t`)
- **API Functions:** `init()`, `capture_frame()`, `release_frame()`, `get_frame_buffer()`.
- **Real Adapter:** Configures camera driver, clock, and DMA frame buffer.
- **Mock Adapter:** Supplies synthetic test frames (grayscale 96x96) representing target grasp objects.

### 2.9. Configurable UART Communication Interface (`hal_comm_interface_t`)
- **API Functions:** `init(uint32_t baud)`, `send_packet(uint8_t* data, size_t len)`, `receive_packet(uint8_t* buffer, size_t max_len)`.
- **Real Adapter:** Hardware UART driver (provisional NPG Lite TX=GPIO16, RX=GPIO17) with ring-buffered RX.
- **Mock Adapter:** In-memory loopback FIFO queue for deterministic protocol unit tests.

### 2.10. Safety & Fault Supervision Interface (`hal_safety_interface_t`)
- **API Functions:** `emergency_stop()`, `is_fault_active()`, `clear_fault()`, `read_battery_voltage_mv()`.
- **Supervised Faults:** Over-grip limit exceeded, motor stall detected, communication heartbeat timeout, battery low-voltage cutoff, physical E-stop triggered.

---

## 3. Four Separate Testing Environments

```text
+-----------------------------------------------------------------------------------------+
|                               SOFTWARE VERIFICATION SCOPE                               |
|                                                                                         |
|  [Environment A: Host-Native Software Unit Tests]                                       |
|  - Executed on host machine using mock HAL adapters                                     |
|  - Verifies algorithm correctness, filtering, calibration curves, and state logic       |
|                                                                                         |
|  [Environment B: Hardware-Independent Simulation Tests]                                 |
|  - Host-native physics and signal simulation                                            |
|  - Simulates dynamic hand mechanics: EMG contraction bursts, FSR contact impacts,      |
|    motor inertia, back-EMF, and grip slip                                               |
|                                                                                         |
|  [Environment C: Target Compilation Tests]                                              |
|  - Cross-compiles code using discovered target compilers:                               |
|    * riscv32-esp-elf-gcc (NPG Lite ESP32-C6 target)                                     |
|    * xtensa-esp32-elf-gcc (ESP32-CAM Xtensa target)                                     |
|  - Verifies zero syntax errors, header consistency, and target memory bounds            |
+-----------------------------------------------------------------------------------------+
                                             |
                                             | Delivered Firmware & Diagnostics
                                             v
+-----------------------------------------------------------------------------------------+
|                            ELECTRONICS TEAM VALIDATION SCOPE                            |
|                                                                                         |
|  [Environment D: Physical Hardware Diagnostics]                                         |
|  - Standalone diagnostic programs (diag_*.c) flashed to physical boards                 |
|  - Validates physical voltage rails, multimeter checks, and bench wiring                |
|  - Physical testing results recorded exclusively by the electronics team                |
+-----------------------------------------------------------------------------------------+
```
