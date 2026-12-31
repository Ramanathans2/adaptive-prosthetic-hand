# ADR-001: Native ESP-IDF as the ESP32-C6 Hardware-Driver Framework

| | |
|---|---|
| **Status** | ACCEPTED (project owner, 2026-11-26). Packaging and build path changed by [ADR-002](ADR-002-arduino-library-packaging.md); the drivers now exist in `src/drivers/`. |
| **Scope** | Real (non-mock) adapters for the NPG Lite ESP32-C6 that implement the existing HAL interfaces. The motor driver comes first. |
| **Related** | [modules/motor_control/README.md](../../modules/motor_control/README.md) §9, decision D-2 · [ELECTRONICS_DECISION_SHEET.md](../ELECTRONICS_DECISION_SHEET.md) |

---

## 1. Decision

Production hardware drivers for the ESP32-C6 will use **native ESP-IDF** and its official driver APIs. Arduino APIs will not be used in production drivers.

## 2. Reasons

| Need | Why ESP-IDF |
|---|---|
| Choose between LEDC and MCPWM (§4) | Both have first-party drivers. MCPWM exposes timers, operators, generators and fault handling. |
| Hardware encoder counting | Pulse counter (PCNT) driver with quadrature decoding and glitch filter |
| Deterministic control loop | FreeRTOS tasks, priorities and `esp_timer` are available directly |
| Pinned, reproducible toolchain | Each ESP-IDF release fixes its compiler and component versions |
| Long-term support | Each minor release is supported for 30 months (12 service + 18 maintenance), per Espressif's versions page |

The Arduino core is still installed. It provides the cross-compilers used today for **object-compilation checks only** ([tools/build_and_test.ps1](../../tools/build_and_test.ps1) step 5). That is not a production dependency.

## 3. Version pin

- **Proposed pin: ESP-IDF v6.1.1.** The official "stable" documentation is currently published as *v6.1.1* (docs.espressif.com, checked 2026-11-26).
- The pin becomes final when the ESP-IDF project is first created. At that point:
  1. Confirm on <https://github.com/espressif/esp-idf/releases> that v6.1.x is still the newest stable minor release and in service.
  2. Record the exact tag in a `firmware/esp32c6/README.md` and in the CI/build script.
  3. Use only the **current (non-legacy) driver APIs**. Their headers include `driver/ledc.h`, `driver/mcpwm_prelude.h`, `driver/pulse_cnt.h` and `driver/gpio.h`.
- The host compilers used today (GCC 14.2.0, esp-14.2.0_20260121, from Arduino core 3.3.12) are **not** necessarily the compilers bundled with ESP-IDF v6.1.1. Object-compile checks must be repeated with the ESP-IDF toolchain once it is installed.

## 4. PWM resource options (ESP32-C6)

| Resource | What the official sources state | Implication |
|---|---|---|
| **LEDC** (LED PWM controller) | "LED PWM controller, up to 6 channels" (ESP32-C6 datasheet v1.6, features list) | 5 motor EN + 1 servo = **all 6 channels**, with none to spare |
| **MCPWM** (motor control PWM) | Supports "brushed/brushless DC motor, RC servo motor" (ESP-IDF MCPWM docs, ESP32-C6). Datasheet body describes 3 timers, 3 operators, 6 PWM outputs ⚠ *count taken from a summarised read; confirm in the ESP32-C6 TRM MCPWM chapter* | Up to 6 PWM outputs. The two outputs of one operator share that operator's timer, so frequency is per timer. Fault inputs could force outputs off in hardware (to be evaluated for the E-stop) |
| **PCNT** (pulse counter) | Datasheet body describes four pulse-counter units with two channels each ⚠ *summarised read; confirm in TRM* | 4 hardware quadrature encoders. The **fifth encoder** needs another method (part of D-1) |

**Candidate allocations, for evaluation (not decided):**

| Option | Motors (5 PWM) | Servo (1 PWM) | Notes |
|---|---|---|---|
| P1 | LEDC ch 0–4 | LEDC ch 5 | Simplest API; no spare PWM channel |
| P2 | MCPWM generators (5 of 6) | LEDC | Leaves 5 LEDC channels free; MCPWM fault inputs available for hardware stop; motors share at most 3 timer frequencies (fine, since all motors use one frequency) |
| P3 | I2C PWM expander (EQ-4 option c) | LEDC | Saves GPIOs, but adds latency and a part |

The choice depends on D-1 (GPIO allocation) and is recorded in the electronics decision sheet.

## 5. Planned driver architecture

```mermaid
flowchart TB
    APP["Application / control modules<br/>(portable C99)"] --> HAL["HAL dispatchers<br/>src/hal/*.c (portable C99)"]
    HAL -->|"hal_motor_interface_t"| MOCK["Mock drivers<br/>src/mock/*.c<br/>host-native, no ESP-IDF"]
    HAL -->|"hal_motor_interface_t"| IDF["ESP-IDF adapters (planned)<br/>firmware/esp32c6/drivers/esp32c6_motor.c<br/>uses driver/gpio.h + LEDC or MCPWM"]
    CFG["hardware_config.h<br/>(pins, from template)"] --> IDF
```
*Figure 1: Planned layering. Only the adapter box includes ESP-IDF headers.*

Rules:
1. **`src/hal/*.h` and `src/hal/*.c` stay free of ESP-IDF types.** The HAL uses `stdint` types and `hal_status_t`. ESP-IDF's `esp_err_t` is converted inside the adapter (e.g. `ESP_OK → HAL_OK`, `ESP_ERR_INVALID_ARG → HAL_ERR_INVALID_ARG`, otherwise `HAL_ERR_IO`).
2. **Mocks stay host-native.** No ESP-IDF headers in `src/mock/`. `tools/build_and_test.ps1` keeps building them with Zig.
3. **Adapters live outside `src/`**, in a separate ESP-IDF project (planned `firmware/esp32c6/`), so host builds never see ESP-IDF code.
4. **Pins come only from `hardware_config.h`.** An adapter refuses to initialise (`HAL_ERR_NOT_INITIALIZED`) while any required pin is still `-1`.
5. **The motor adapter is a thin translator.** All validation (channel, direction, duty ceiling) stays in `hal_motor.c`, so it is tested on the host once and shared by every driver.
6. **Safe defaults.** At init the adapter configures every motor output LOW (coast) *before* enabling PWM. On any error path it leaves outputs LOW.

Planned motor adapter mapping (L293D, scheme "IN1/IN2 GPIO + PWM on EN", subject to D-1):

| HAL call | ESP-IDF action |
|---|---|
| `init` | `gpio_config()` IN1/IN2 as outputs LOW; configure PWM (LEDC or MCPWM) at `pwm_frequency_hz`, duty 0 |
| `set_direction` | set IN1/IN2 levels; COAST → EN duty 0 |
| `set_pwm` | update duty (LEDC duty update, or MCPWM comparator value) |
| `stop(ch, brake)` | brake: IN1=IN2=1, EN fully on; coast: EN duty 0 |
| `deinit` | duty 0, IN1=IN2=0, release the PWM channel |

## 6. Consequences

- A new ESP-IDF build path must be created (planned `firmware/esp32c6/`). It is **not created yet**.
- Two toolchains then coexist: Zig for host tests, and ESP-IDF for firmware. Both are run from the verification script.
- Students need ESP-IDF installed (Espressif installer for Windows) before hardware work. Host-side learning remains possible without it.

## 7. Sources

- ESP32-C6 datasheet: <https://documentation.espressif.com/esp32-c6_datasheet_en.html>
- ESP-IDF MCPWM (ESP32-C6): <https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-reference/peripherals/mcpwm.html>
- ESP-IDF versions and support policy: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/versions.html>, <https://github.com/espressif/esp-idf/blob/master/SUPPORT_POLICY.md>
- ESP-IDF releases: <https://github.com/espressif/esp-idf/releases>
