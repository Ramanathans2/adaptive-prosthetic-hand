# Adaptive Prosthetic Hand - Mock Testing & Simulation Guide

**Document Version:** 1.0.0  
**Purpose:** Instructions for running host-native unit tests, simulated hardware injection, and dynamic scenarios without physical electronics.

---

## 1. Overview of Desktop Mock Harness

The desktop mock framework allows all software algorithms, state machines, and interfaces to be tested deterministically on host Windows.
The mock adapters emulate peripheral hardware behavior, error conditions, and physics:

| Subsystem | Mock Module | Emulated Capabilities |
| :--- | :--- | :--- |
| **EMG** | `src/mock/mock_emg.c` | Baseline noise, contraction bursts, 50 Hz powerline hum, lead-off open circuit, rail saturation. |
| **ADS1115** | `src/mock/mock_ads1115.c` | 4-channel force voltage injection, I2C NACK error simulation, conversion busy state. |
| **Direct ADC**| `src/mock/mock_adc_direct.c`| 5th FSR voltage injection, sensor disconnect (0 counts), rail saturation (4095 counts). |
| **Motors** | `src/mock/mock_motor.c` | Direction tracking, PWM duty cycle, virtual RPM, current draw, stall injection. |
| **Encoders** | `src/mock/mock_encoder.c` | Bi-directional tick accumulation, quadrature channel toggles, motor speed coupling. |
| **Servo** | `src/mock/mock_servo.c` | Commanded angle tracking, pulse width conversion, travel limits clamping. |
| **Camera** | `src/mock/mock_camera.c` | Synthetic test patterns (gradient, checkerboard, custom buffer), frame drop timeout. |
| **Comm** | `src/mock/mock_comm.c` | 1024-byte FIFO loopback buffer, receive timeout on empty, bit corruption injection. |
| **Safety** | `src/mock/mock_safety.c` | E-stop trigger, latching, reset, motor stop broadcast, fault code reporting. |

---

## 2. Executing Automated Host Unit Tests

All unit tests are executed using Python 3.14:

```powershell
# Run the master test runner
& "C:\Users\User\AppData\Local\Python\bin\python.exe" tests\run_all_hal_tests.py
```

### Individual Test Suites
```powershell
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_emg.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_ads1115.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_adc_direct.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_motor.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_encoder.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_servo.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_camera.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_comm.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_hal_safety.py
& "C:\Users\User\AppData\Local\Python\bin\python.exe" -m unittest tests/test_system_config.py
```

---

## 3. Cross-Compilation Commands

To verify target compilation compatibility against both hardware targets:

```powershell
# RISC-V Compiler (Target: NPG Lite ESP32-C6)
$rvGcc = "C:\Users\User\AppData\Local\Arduino15\packages\esp32\tools\esp-rv32\2601\bin\riscv32-esp-elf-gcc.exe"
& $rvGcc -std=c99 -Wall -Wextra -Iinclude -c src/hal/*.c src/mock/*.c src/config/*.c

# Xtensa Compiler (Target: ESP32-CAM)
$xtGcc = "C:\Users\User\AppData\Local\Arduino15\packages\esp32\tools\esp-x32\2601\bin\xtensa-esp32-elf-gcc.exe"
& $xtGcc -std=c99 -Wall -Wextra -Iinclude -c src/hal/*.c src/mock/*.c src/config/*.c
```

---

## 4. Deterministic Simulation Examples

### 4.1. Simulating Motor Stall Escalating to Safety Cutoff
```c
/* 1. Register mock drivers */
hal_motor_register_driver(mock_motor_get_interface());
hal_safety_register_driver(mock_safety_get_interface());

/* 2. Command motor forward */
hal_motor_set_speed(0, MOTOR_DIR_FORWARD, 200);

/* 3. Inject physical stall */
mock_motor_inject_stall(0, true);

/* 4. Safety supervisor detects stall and triggers E-stop */
hal_safety_trigger_estop(FAULT_MOTOR_STALL);
hal_motor_stop_all(true);
```

### 4.2. Simulating EMG Contraction Trigger
```c
hal_emg_register_driver(mock_emg_get_interface());
mock_emg_set_scenario(MOCK_EMG_SCENARIO_CONTRACTION);

emg_sample_t sample;
hal_emg_read_sample(&sample);
/* sample.voltage_mv will reflect a high-amplitude contraction burst */
```
