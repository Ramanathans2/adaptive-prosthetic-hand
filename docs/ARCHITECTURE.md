# Adaptive Prosthetic Hand - Software Architecture Specification

**Document Version:** 1.0.0  
**Target:** ESP32-C6 (Main Controller) & ESP32-CAM (Vision Processor)  
**Date:** 2026-11-25  

---

## 1. Layered Architectural Model

The software is structured in five decoupled layers to ensure hardware independence, modularity, and testability:

```
+---------------------------------------------------------------------------------------+
|  LAYER 5: SIMULATION & AUTOMATED TEST HARNESS                                         |
|  - Host Test Runners (Unity/CTest/Python Runners)                                     |
|  - Synthetic EMG/FSR Profile Generators                                               |
|  - Motor & Load Physics Simulator (Back-EMF, friction, stall dynamics)                |
+---------------------------------------------------------------------------------------+
|  LAYER 4: HARDWARE DIAGNOSTICS & BENCH UTILITIES                                      |
|  - Standalone EMG Diagnostic Utility         - Standalone 5-Channel FSR Diagnostic    |
|  - Standalone 5-Motor Calibration Utility     - Standalone Encoder Verification Tool   |
|  - Standalone Servo Benchmark Utility        - Standalone Camera & TinyML Tester      |
|  - Inter-Board Communication Diagnostic      - E-Stop & Fault Injection Harness       |
+---------------------------------------------------------------------------------------+
|  LAYER 3: APPLICATION & SYSTEM COORDINATION LAYER                                     |
|  - Central Finite State Machine (Idle, Calibrating, VisionGrasp, ActiveGrip, Fault)   |
|  - Grasp Trajectory Planner & Finger Coordination Matrix                              |
|  - Supervisory Safety Monitor & Emergency Stop Controller                             |
+---------------------------------------------------------------------------------------+
|  LAYER 2: CORE PROCESSING & CONTROL ALGORITHMS (Hardware Independent)                 |
|  - EMG DSP Engine (Biquad Notch, Bandpass, Rectified Moving RMS, Fatigue Index)       |
|  - EMG Activation & Gesture Classifier (Thresholding, state hold, false-trigger reject)|
|  - 5-Channel FSR Calibration & Force Estimator                                        |
|  - Closed-Loop Multi-Axis PID Position & Velocity Controller                          |
|  - Over-Grip, Slip Detection & Force Limiter                                          |
|  - TinyML Grasp Categorization Engine (Quantized TFLite Micro Pipeline)               |
|  - Inter-Board Binary Frame Protocol (Sync, Packet Type, Payload, CRC16)              |
+---------------------------------------------------------------------------------------+
|  LAYER 1: HARDWARE ABSTRACTION LAYER (HAL) & CONFIGURATION TEMPLATES                  |
|  - GPIO Driver Interface (Direction, Read, Write, Interrupt Configuration)            |
|  - ADC Driver Interface (Multi-channel sampled voltage readout, DMA support)           |
|  - PWM Driver Interface (Frequency, Resolution, Duty Cycle ramp)                      |
|  - Encoder Counter Interface (Hardware pulse counter / Quadrature PCNT)               |
|  - UART / Serial Driver Interface (Ring-buffered asynchronous send/receive)           |
|  - Camera Interface (Frame grab, resolution, format configuration)                    |
|  - MOCK HAL IMPLEMENTATIONS (For desktop testing and simulation harness)              |
+---------------------------------------------------------------------------------------+
```

---

## 2. Distributed Architecture: Dual-MCU Topology

The system uses two dedicated microcontrollers communicating over an isolated serial bus:

```
                     +----------------------------------+
                     |         ESP32-CAM NODE           |
                     |  - OV2640 / Camera Sensor        |
                     |  - Frame Capture & Downsampling  |
                     |  - TinyML Object Classification  |
                     |  - Grasp Suggestion Pipeline     |
                     +-----------------+----------------+
                                       |
                                       | High-Speed UART (Packetized Protocol)
                                       | Frame: [SYNC:0xAA55][LEN][TYPE][PAYLOAD][CRC16]
                                       v
+-------------------------------------------------------------------------------+
|                             ESP32-C6 MAIN NODE                                |
|                                                                               |
|  [EMG Input]  --> [DSP Filter] --> [Activation Detection]                     |
|                                            |                                  |
|  [Vision Grasp Suggestion] ----------------+                                  |
|                                            v                                  |
|                              [Master State Machine]                           |
|                                            |                                  |
|                      +---------------------+---------------------+            |
|                      v                                           v            |
|        [Closed-Loop PID Controllers]                    [Safety Supervisor]   |
|         - Channel 0: Thumb Motor                         - Over-Grip Monitor  |
|         - Channel 1: Index Motor                         - Stall Detector     |
|         - Channel 2: Middle Motor                        - Timeout Failsafe   |
|         - Channel 3: Ring Motor                          - Emergency Stop     |
|         - Channel 4: Pinky Motor                         - Hardware Cutoff    |
|         - Channel 5: Auxiliary Servo                                          |
|                      ^                                           |            |
|                      |                                           |            |
|  [Feedback Sensors] -+                                           |            |
|  - 5x Incremental Encoders                                       |            |
|  - 5x FSR Force Resistors                                        |            |
|                                                                  v            |
|                                                       [Motor Driver Hardware] |
+-------------------------------------------------------------------------------+
```

---

## 3. Data Flow & Latency Budget

| Pipeline Stage | Target Frequency | Max Latency | Determinism Requirement |
| :--- | :--- | :--- | :--- |
| **EMG Sampling & Filtering** | 1000 Hz (1 ms) | < 2 ms | Hard Real-Time (Timer Interrupt / DMA) |
| **FSR Force Sampling** | 200 Hz (5 ms) | < 10 ms | Deterministic Real-Time |
| **Encoder Position Tracking** | Interrupt / Hardware PCNT | < 0.5 ms | Hardware-Assisted Counting |
| **Motor PID Control Loop** | 100 Hz (10 ms) | < 5 ms | Real-Time Periodic Task |
| **Emergency Stop Supervision** | 500 Hz (2 ms) | < 4 ms | Critical Priority Preemptive |
| **TinyML Vision Inference** | 5 Hz (200 ms) | < 250 ms | Asynchronous Background Worker |
| **Inter-Board Frame Protocol** | 50 Hz (20 ms) | < 15 ms | Packet Checksummed Streaming |

---

## 4. Hardware Abstraction Layer (HAL) Contract

Every hardware component interacts exclusively through C function pointer tables (`hal_*.h`):
1. **`hal_gpio_t`**: `set_level()`, `get_level()`, `attach_interrupt()`, `detach_interrupt()`
2. **`hal_adc_t`**: `read_raw()`, `read_voltage_mv()`, `calibrate()`
3. **`hal_pwm_t`**: `set_duty()`, `set_frequency()`, `stop()`
4. **`hal_encoder_t`**: `get_count()`, `reset_count()`, `get_velocity()`
5. **`hal_uart_t`**: `send_bytes()`, `read_bytes()`, `available()`, `flush()`
6. **`hal_camera_t`**: `init()`, `capture_frame()`, `release_frame()`

For software testing and simulation, a complete **`mock_hal`** suite intercepts these calls, validating inputs, simulating hardware responses (e.g. motor spin-up generating encoder ticks, synthetic EMG waveforms, simulated finger pressure increasing FSR readings), and logging operations.
