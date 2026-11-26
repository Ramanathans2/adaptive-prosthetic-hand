# Motor Control Module (MOD-07): Five-Channel Finger Motor Control

**Read this page from top to bottom.** It takes you from "what is this?" through theory, hardware, code, a hardware-free demonstration, and finally how to move to the real hand. Deeper material lives in the companion files:

| File | Contents |
|---|---|
| [THEORY.md](THEORY.md) | DC motors, H-bridges, the L293D, PWM and duty cycle, stopping |
| [HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md) | Components, pin mapping, power and ground, encoder-vs-enable warning |
| [CIRCUIT_DESIGN.md](CIRCUIT_DESIGN.md) | Conceptual circuit, L293D suitability, protection, safety |
| [DEPENDENCIES.md](DEPENDENCIES.md) | Tools, versions, installation, exact build commands |
| [simulation/](simulation/) | Runnable demos that use the real C code |
| [tests/](tests/) | Module-specific C tests |
| [examples/](examples/) | Minimal usage example |
| [expected_output/](expected_output/) | Output captured from actual runs |
| [images/](images/) | Diagrams (SVG, editable as text) |

---

## 1. Module Overview

| Item | Description |
|---|---|
| **Name / ID** | Motor Control, MOD-07 (its HAL layer is part of MOD-01) |
| **Purpose** | Move each of the five fingers by driving its N20 DC motor forward, in reverse, at a chosen speed, or stopping it, safely and independently |
| **Role in the hand** | The actuator layer. Higher modules (EMG intent, grip control, closed-loop PID, safety) decide *what* each finger should do; this module turns that into driver commands |
| **Inputs** | Per channel (0 Thumb, 1 Index, 2 Middle, 3 Ring, 4 Pinky): direction (`motor_direction_t`), duty cycle (`uint8_t` count), stop requests; one configuration per channel (`motor_channel_config_t`) |
| **Outputs** | `hal_status_t` result for every call; per-channel `motor_status_t` (IDLE / RUNNING / STALL / FAULT). On hardware: IN1, IN2 and PWM signals to 3× L293D |
| **Depends on** | `hal_common.h` (status codes); one registered driver: the **mock** today, a **real ESP32-C6 adapter** later (not yet written) |
| **Used by (future)** | Closed-loop PID (MOD-09), grip control (MOD-06), safety supervisor (MOD-14), integrated firmware (MOD-15) |
| **Status** | Implemented and tested **in software with a mock driver**. Not yet run on hardware. See §11 |

```mermaid
flowchart LR
    APP["Higher modules<br/>(PID, grip, safety)"] -->|"hal_motor_set_speed()<br/>hal_motor_stop()"| HAL["Motor HAL<br/>src/hal/hal_motor.c<br/>validates every command"]
    HAL -->|"driver vtable"| MOCK["Mock driver<br/>src/mock/mock_motor.c<br/>(PC, SYNTHETIC)"]
    HAL -.->|"driver vtable<br/>NOT YET WRITTEN"| REAL["ESP32-C6 adapter<br/>GPIO + LEDC PWM"]
    REAL -.-> L293D["3× L293D"] -.-> N20["5× N20 motors"]
```
*Figure 1: Module block diagram. Solid lines exist and are tested; dashed lines are the planned hardware path.*

---

## 2. Theory and Working Principle

Full explanation: **[THEORY.md](THEORY.md)**. The essentials:

- A **DC motor's** torque is proportional to current; its speed sets a back-EMF. A blocked (**stalled**) motor draws its maximum current $I_{stall} = V/R$.
- An **H-bridge** reverses motor polarity. The **L293D** contains two H-bridges, each controlled by an enable pin and two inputs:

| EN | IN1 | IN2 | Result | API value |
|---|---|---|---|---|
| PWM | H | L | forward | `MOTOR_DIR_FORWARD` = 1 |
| PWM | L | H | reverse | `MOTOR_DIR_REVERSE` = 2 |
| H | H | H | brake (fast stop) | `MOTOR_DIR_BRAKE` = 3 |
| L | x | x | coast (free-wheel) | `MOTOR_DIR_COAST` = 0 |

- **PWM** sets speed: duty $D = \text{count}/(2^{bits}-1)$; average motor voltage $\approx D \cdot V_{motor}$.
- The HAL enforces a **duty ceiling**: $\lfloor 255 \times 95/100 \rfloor = 242$ counts by default.

---

## 3. Hardware Requirements

Full table with sources: **[HARDWARE_CONNECTIONS.md §1](HARDWARE_CONNECTIONS.md)**.

| Component | Qty | Purpose | Tag |
|---|---|---|---|
| NPG Lite ESP32-C6 | 1 | Generates direction + PWM signals | CONFIRMED board; pins **TODO** |
| L293D | 3 | 6 H-bridges (5 used, 1 disabled) | CONFIRMED |
| N20 geared DC motor with encoder | 5 | Finger actuators | CONFIRMED qty; voltage/stall **TODO** |
| Motor supply → L293D VCC2 | 1 | Motor power | **PROVISIONAL** (EQ-7) |
| 5 V buck → L293D VCC1 | shared | Driver logic power | CONFIRMED |
| Fuse + switch | 1 | Protection | rating **TODO** |

⚠ **L293D suitability is unresolved.** It is rated 600 mA continuous / 1.2 A peak per channel, and the N20 stall current is unknown (EQ-5). See [CIRCUIT_DESIGN.md §2](CIRCUIT_DESIGN.md).

---

## 4. Circuit Design and Hardware Connections

Details: **[HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md)** (pin tables) and **[CIRCUIT_DESIGN.md](CIRCUIT_DESIGN.md)** (circuit and safety).

| Channel | Finger | L293D (PROVISIONAL) | Controller GPIOs (IN1 / IN2 / PWM) |
|---|---|---|---|
| 0 | Thumb  | IC1 bridge A | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| 1 | Index  | IC1 bridge B | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| 2 | Middle | IC2 bridge A | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| 3 | Ring   | IC2 bridge B | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| 4 | Pinky  | IC3 bridge A | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| – | unused | IC3 bridge B | inputs and enable tied to GND |

**Missing information:** the NPG Lite free-GPIO list (EQ-1); the pin-budget scheme, 15 vs. 10 GPIOs or an expander (EQ-4); N20 stall current and rated voltage (EQ-5); battery voltage range (EQ-7).

> ⚠ **N20 `EN1`/`EN2` are ENCODER OUTPUTS. L293D `1,2EN`/`3,4EN` are DRIVER ENABLE INPUTS. Never connect one to the other.**
> ⚠ **Never power a motor from a GPIO pin.** Motors are powered only through L293D VCC2. All grounds must be common.

---

## 5. Required Software and Libraries

Full details: **[DEPENDENCIES.md](DEPENDENCIES.md)**.

| Dependency | Version | Purpose | Installation | Required? |
|---|---|---|---|---|
| C99 standard library | – | `stdint/stdbool/stddef/string/stdio/math` | bundled with the compiler | yes |
| Python | 3.14.3 | hosts Zig; runs behavioural models | python.org | yes |
| Zig (`ziglang` PyPI) | 0.17.1 | native Windows C compiler | `python -m pip install ziglang==0.17.1` | yes |
| Windows PowerShell | 5.1 | runs `tools/build_and_test.ps1` | built into Windows | yes |
| Arduino ESP32 core | 3.3.12 (GCC 14.2.0, esp-14.2.0_20260121) | ESP32-C6 / ESP32-CAM object compilation | Arduino IDE Boards Manager | optional |

No external C libraries. No configuration file is needed for the PC demos; the channel configuration is passed in code.

---

## 6. Source Code Explanation

### 6.1 Files

| File | Role |
|---|---|
| [include/hal/hal_motor.h](../../include/hal/hal_motor.h) | Public API, types, driver vtable `hal_motor_interface_t` |
| [src/hal/hal_motor.c](../../src/hal/hal_motor.c) | HAL dispatcher: validation, per-channel state, duty ceiling, fallbacks |
| [include/mock/mock_motor.h](../../include/mock/mock_motor.h) | Test-only controls for the mock |
| [src/mock/mock_motor.c](../../src/mock/mock_motor.c) | Mock driver with a SYNTHETIC kinematic model |
| [config/hardware_config_template.h](../../config/hardware_config_template.h) | `CONF_MOTOR_n_DIR_IN1_PIN` / `_IN2_PIN` / `_PWM_EN_PIN` (all `-1`, TODO) |

### 6.2 Types

| Type | Values / fields |
|---|---|
| `motor_direction_t` | `MOTOR_DIR_COAST`=0, `MOTOR_DIR_FORWARD`=1, `MOTOR_DIR_REVERSE`=2, `MOTOR_DIR_BRAKE`=3 |
| `motor_status_t` | `MOTOR_STATUS_IDLE`=0, `MOTOR_STATUS_RUNNING`=1, `MOTOR_STATUS_STALL`=2, `MOTOR_STATUS_FAULT`=3 |
| `motor_channel_config_t` | `uint32_t pwm_frequency_hz` (>0), `uint8_t pwm_resolution_bits` (1–8), `uint8_t max_duty_percent` (0–100) |
| `HAL_MOTOR_CHANNEL_COUNT` | 5 |

### 6.3 Functions (checks run in the order listed)

| Function | Purpose | Returns (error order) | Hardware interaction (future real adapter) |
|---|---|---|---|
| `hal_motor_register_driver(const hal_motor_interface_t *driver)` | Choose mock or real driver | `INVALID_ARG` if NULL or `init`/`set_direction`/`set_pwm` missing | none |
| `hal_motor_init(uint8_t channel, const motor_channel_config_t *config)` | Validate config, init channel, compute duty ceiling | `NOT_INITIALIZED` (no driver) → `INVALID_ARG` (channel ≥ 5, NULL, bits 0 or >8, percent > 100, 0 Hz) → driver result | configure 2 GPIO outputs + 1 PWM channel |
| `hal_motor_set_direction(uint8_t channel, motor_direction_t direction)` | Set H-bridge state, keep duty | `NOT_INITIALIZED` → `INVALID_ARG` (channel) → `NOT_INITIALIZED` (channel) → `INVALID_ARG` (direction ∉ 0..3) | write IN1/IN2 (and EN for COAST) |
| `hal_motor_set_pwm(uint8_t channel, uint8_t duty_cycle)` | Set duty, keep direction | … → `OUT_OF_RANGE` if duty > ceiling | update PWM duty |
| `hal_motor_set_speed(uint8_t channel, motor_direction_t direction, uint8_t duty_cycle)` | Direction + duty in one call | … → `INVALID_ARG` (direction) → `OUT_OF_RANGE` (duty) | both of the above |
| `hal_motor_stop(uint8_t channel, bool active_brake)` | Stop one motor: `true` = BRAKE, `false` = COAST | channel/init errors | IN1=IN2=H or EN=L; duty 0 |
| `hal_motor_stop_all(bool active_brake)` | Stop every channel | `NOT_INITIALIZED` if no driver, else `HAL_OK` | all channels |
| `hal_motor_get_status(uint8_t channel, motor_status_t *out_status)` | Read IDLE/RUNNING/STALL/FAULT | `NOT_INITIALIZED` (no driver) → `INVALID_ARG` (channel ≥ 5 or NULL) → `NOT_INITIALIZED` (channel) | read driver state |
| `hal_motor_deinit(uint8_t channel)` | Stop and release a channel | channel/init errors | release pins/PWM |

Every rejected command returns **before** the driver is called, so the hardware state never changes on an error. This is verified in tests T08 and T10 and demo scenarios §7 and §9.

**`hal_motor_stop_all` note:** when the driver provides `stop_all` (the mock does), it is applied to all five channels, including any that are not initialised. Without it, the HAL loops over initialised channels only.

### 6.4 Mock driver model (SYNTHETIC; not N20 data)

`mock_motor_update_derived()` recomputes status, speed and current after every command:

| Condition | status | speed | current |
|---|---|---|---|
| COAST/BRAKE, or duty 0 | IDLE | 0 | 0 |
| FORWARD/REVERSE, duty > 0, stall injected | STALL | 0 | 950 mA |
| FORWARD/REVERSE, duty > 0 | RUNNING | ±duty/255 × 120 RPM | 30 + 0.5·duty mA |

`mock_motor_step_physics(dt)` adds `speed/60 × 360 × dt` degrees to the shaft angle. Speed changes instantly; there is no inertia.

### 6.5 Execution flow

```mermaid
stateDiagram-v2
    [*] --> NoDriver
    NoDriver --> Registered: hal_motor_register_driver()
    Registered --> Ready: hal_motor_init(ch, cfg) OK
    Ready --> Running: set_speed(FWD/REV, duty>0)
    Running --> Running: set_pwm / set_direction / set_speed
    Running --> Ready: stop(ch, brake|coast) / stop_all
    Running --> Stall: driver reports STALL
    Stall --> Ready: stop(ch, true)
    Ready --> Registered: hal_motor_deinit(ch)
    Running --> Registered: hal_motor_deinit(ch) (coasts first)
```
*Figure 2: Per-channel lifecycle. Any invalid command leaves the channel in its current state and returns an error.*

---

## 7. Synthetic Input and Software Demonstration

Everything here runs on a Windows PC with **no hardware**. All inputs are **SYNTHETIC** commands. They call the **real** `src/hal/hal_motor.c` with the **real** `src/mock/mock_motor.c`. No Python re-implementation is involved.

### 7.1 Run everything

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1
```

### 7.2 Run one program

See [DEPENDENCIES.md §4](DEPENDENCIES.md) for the flag list `$F`, then for example:
```powershell
python -m ziglang cc @F modules\motor_control\simulation\motor_demo.c src\hal\hal_motor.c src\mock\mock_motor.c -o build\host\motor_demo.exe
.\build\host\motor_demo.exe
```

### 7.3 Programs and their synthetic inputs

| Program | What it demonstrates |
|---|---|
| [simulation/motor_demo.c](simulation/motor_demo.c) | The 11 scenarios below |
| [simulation/finger_close_open_sim.c](simulation/finger_close_open_sim.c) | Time-stepped close → stall → brake → open → rest profile (100 ms steps) |
| [examples/basic_usage.c](examples/basic_usage.c) | Smallest correct program with return-code checks |
| [tests/test_motor_control.c](tests/test_motor_control.c) | 13 test groups, 124 checks |

| # | Scenario | Synthetic input | What it represents |
|---|---|---|---|
| 1 | Initialisation | config `{20000 Hz, 8 bit, 95 %}` × 5 channels | power-up of all five finger drivers |
| 2 | Five independent channels | FWD 64, REV 96, FWD 128, REV 160, FWD 192 | each finger doing something different |
| 3 | Forward | Index FWD 128 | Index closing at ~50 % |
| 4 | Reverse | Index REV 128 | Index opening |
| 5 | Stop | `stop(1,false)` then `stop(1,true)` | relax vs. hold |
| 6 | PWM changes | Middle FWD 0 → 64 → 128 → 192 → 242 | speed ramp |
| 7 | Duty ceiling | 242, 243, `set_pwm` 255 | over-limit command from a buggy controller |
| 8 | Invalid channel | channel 5, 255, 7 | out-of-range index |
| 9 | Invalid direction | `(motor_direction_t)4`, `9` | corrupted command value |
| 10 | Error handling | injected stall on Pinky; use after deinit; `max_duty_percent = 120` | blocked finger; lifecycle misuse; bad config |
| 11 | Safe shutdown | all FWD 100 → `stop_all(true)` → deinit all → one more command | orderly power-down |

**Boundary cases:** duty 0 and 242 (accepted), 243 (rejected); channel 4 (accepted), 5 (rejected); percent 100 (allows 255), 0 (allows only 0); resolution 1–8 bits. **Invalid cases:** NULL pointers, unknown directions, uninitialised channels, duplicate deinit.

---

## 8. Expected Output

Captured from actual runs into [expected_output/](expected_output/). `tools/build_and_test.ps1` **fails** if a re-run produces different text. All values are SYNTHETIC.

**Scenario 2: five independent channels** (from [expected_output/motor_demo.txt](expected_output/motor_demo.txt)):
```text
    ch0 Thumb  dir=FORWARD duty= 64 ( 25.1%) status=RUNNING speed=  30.12 rpm current=  62.0 mA
    ch1 Index  dir=REVERSE duty= 96 ( 37.6%) status=RUNNING speed= -45.18 rpm current=  78.0 mA
    ch2 Middle dir=FORWARD duty=128 ( 50.2%) status=RUNNING speed=  60.24 rpm current=  94.0 mA
    ch3 Ring   dir=REVERSE duty=160 ( 62.7%) status=RUNNING speed= -75.29 rpm current= 110.0 mA
    ch4 Pinky  dir=FORWARD duty=192 ( 75.3%) status=RUNNING speed=  90.35 rpm current= 126.0 mA
```
Check: 64/255 × 120 = 30.12 RPM; 30 + 0.5 × 64 = 62 mA. Reverse channels show negative speed.

**Scenario 7: duty ceiling**:
```text
  hal_motor_set_speed(2, FORWARD, 242)             -> HAL_OK
  hal_motor_set_speed(2, FORWARD, 243)             -> HAL_ERR_OUT_OF_RANGE
  hal_motor_set_pwm(2, 255)                        -> HAL_ERR_OUT_OF_RANGE
  channel state after the rejected commands (still 242):
    ch2 Middle dir=FORWARD duty=242 ( 94.9%) status=RUNNING speed= 113.88 rpm current= 151.0 mA
```

**Scenarios 8 and 9: invalid channel and direction**:
```text
  hal_motor_set_speed(5, FORWARD, 100)             -> HAL_ERR_INVALID_ARG
  hal_motor_stop(255, true)                        -> HAL_ERR_INVALID_ARG
  hal_motor_init(7, &cfg)                          -> HAL_ERR_INVALID_ARG
  hal_motor_set_direction(3, (motor_direction_t)4) -> HAL_ERR_INVALID_ARG
  hal_motor_set_speed(3, (motor_direction_t)9, 50) -> HAL_ERR_INVALID_ARG
  channel state after the rejected commands (unchanged):
    ch3 Ring   dir=FORWARD duty=100 ( 39.2%) status=RUNNING speed=  47.06 rpm current=  80.0 mA
```

**Scenario 10: stall and recovery**:
```text
  hal_motor_get_status(4) reports STALL
    ch4 Pinky  dir=FORWARD duty=150 ( 58.8%) status=STALL   speed=   0.00 rpm current= 950.0 mA
  mock_motor_inject_stall(4, false)                -> HAL_OK
    ch4 Pinky  dir=FORWARD duty=150 ( 58.8%) status=RUNNING speed=  70.59 rpm current= 105.0 mA
  hal_motor_deinit(0)                              -> HAL_OK
  hal_motor_set_pwm(0, 50)   /* after deinit */    -> HAL_ERR_NOT_INITIALIZED
  hal_motor_init(0, {.., max_duty_percent=120})    -> HAL_ERR_INVALID_ARG
  hal_motor_init(0, &cfg)    /* recover */         -> HAL_OK
```

**Time-stepped run** (full file [expected_output/finger_close_open_sim.txt](expected_output/finger_close_open_sim.txt)):
```text
t[s]   phase  status  duty  speed[rpm] shaft[deg] I[mA]
  0.0  start  IDLE      0     0.00       0.0     0.0
  0.1  close  RUNNING 153    72.00      43.2   106.5
  0.2  close  RUNNING 153    72.00      86.4   106.5
  0.3  close  RUNNING 153    72.00     129.6   106.5
  0.4  close  STALL   153     0.00     129.6   950.0
       -> STALL detected: hal_motor_stop(1, brake)
  0.5  hold   IDLE      0     0.00     129.6     0.0
  0.6  hold   IDLE      0     0.00     129.6     0.0
  0.7  hold   IDLE      0     0.00     129.6     0.0
  0.8  open   RUNNING 153   -72.00      86.4   106.5
  0.9  open   RUNNING 153   -72.00      43.2   106.5
  1.0  open   RUNNING 153   -72.00       0.0   106.5
  1.1  rest   IDLE      0     0.00       0.0     0.0
  1.2  rest   IDLE      0     0.00       0.0     0.0
end: channel deinitialised
```
72 RPM = 153/255 × 120, and 72 RPM × 0.1 s = 43.2° per step. The shaft angle is the mock's motor-shaft angle, **not** a finger joint angle.

**Test summary:** `CHECKS: 124  PASSED: 124  FAILED: 0`

**Error codes you can see:** `HAL_OK` (0), `HAL_ERR_INVALID_ARG` (−2), `HAL_ERR_NOT_INITIALIZED` (−3), `HAL_ERR_OUT_OF_RANGE` (−7).

---

## 9. Hardware Integration Procedure

The four stages below are **separate claims**. Only the first three have been done.

### 9.1 Software implementation: ✅ done
HAL dispatcher + mock driver, as described in §6.

### 9.2 Native software testing: ✅ done
`tools/build_and_test.ps1` steps 2–4 (results in §11).

### 9.3 Target compilation: ✅ objects only
`src/hal/hal_motor.c` and `src/mock/mock_motor.c` compile for ESP32-C6 (RISC-V) and ESP32-CAM (Xtensa) with `-Werror` (script step 5). **No firmware image has been linked or flashed.**

### 9.4 Physical hardware testing: ⬜ not started (blocked)
Steps for when the blockers (§11 decisions, EQ items) are resolved:

1. **Resolve hardware facts:** EQ-1 (pins), EQ-4 (pin scheme), EQ-5 (stall current → L293D go/no-go), EQ-7 (battery).
2. **Fill the configuration:** copy `config/hardware_config_template.h` → `hardware_config.h` and set `CONF_MOTOR_0..4_DIR_IN1_PIN / _DIR_IN2_PIN / _PWM_EN_PIN`.
3. **Write the real driver** (not yet existing) in native ESP-IDF, planned as `firmware/esp32c6/drivers/esp32c6_motor.c` ([ADR-001](../../docs/decisions/ADR-001-esp-idf-target-framework.md)). It implements `hal_motor_interface_t` with GPIO outputs for IN1/IN2 and an LEDC channel **or** MCPWM generator per EN (choice tied to D-1). Only one line of application code changes:
   ```c
   hal_motor_register_driver(esp32c6_motor_get_interface());   /* instead of mock_motor_get_interface() */
   ```
4. **Build the target firmware** with ESP-IDF (`idf.py set-target esp32c6`, then `idf.py build`) in the planned `firmware/esp32c6/` project. Not set up yet.
5. **Flash** with `idf.py -p <COMx> flash monitor`. Exact port and settings are recorded when the project is created.
6. **Pre-power checks** (HIG §2.1): measure the 5 V and motor rails under load; check common ground; check L293D orientation and VCC1/VCC2 polarity; tie the unused bridge's inputs to GND.
7. **One channel at a time, on a current-limited bench supply, motor shaft free:**

   | Step | Command | Expected hardware behaviour | Measure |
   |---|---|---|---|
   | a | `set_speed(ch, FORWARD, 64)` | slow rotation, direction recorded (M-1) | IN1=H, IN2=L, EN ≈25 % duty on a scope |
   | b | `set_speed(ch, REVERSE, 64)` | opposite rotation | IN1=L, IN2=H |
   | c | `set_pwm(ch, 128 / 192 / 242)` | speed increases | supply current |
   | d | `stop(ch, true)` | abrupt stop | IN1=IN2=H |
   | e | `stop(ch, false)` | free-wheel stop | EN=L |
   | f | `set_pwm(ch, 243)` | **no change** (rejected in software) | return code `HAL_ERR_OUT_OF_RANGE` |
8. **Safety checks:** L293D case temperature after 60 s at the maximum duty; `stop_all(true)` stops all five within one control cycle; never hold a stall for more than about 1 s.
9. **Hardware verification checklist** (fill in when tested):
   - [ ] each channel: correct finger moves; FORWARD = close or open recorded
   - [ ] each channel: forward, reverse, brake, coast observed
   - [ ] each channel: PWM visible on a scope at the configured frequency
   - [ ] L293D temperature acceptable at maximum duty
   - [ ] measured stall current recorded and within the driver rating
   - [ ] unused bridge verified disabled
   - [ ] `stop_all(true)` verified

---

## 10. Troubleshooting

| Symptom | Probable cause | Corrective step |
|---|---|---|
| Every call returns `HAL_ERR_NOT_INITIALIZED` (−3) | Driver not registered, or channel not initialised | Call `hal_motor_register_driver()` then `hal_motor_init(ch, &cfg)` first |
| `hal_motor_init` returns `HAL_ERR_INVALID_ARG` (−2) | Channel ≥ 5, NULL config, bits 0 or >8, percent > 100, or 0 Hz | Fix the config values (see §6.2) |
| `set_speed` / `set_pwm` returns `HAL_ERR_OUT_OF_RANGE` (−7) | Duty above the ceiling (242 at 95 %/8-bit) | Lower the duty, or deliberately raise `max_duty_percent` |
| Demo output differs from `expected_output/` | Code behaviour changed | Review the diff; if intended, run the script with `-UpdateExpected` |
| `python -m ziglang` not found | Zig not installed | `python -m pip install ziglang==0.17.1` |
| ESP32 compile step shows SKIP | Arduino ESP32 core not installed | Install it (DEPENDENCIES.md) or set `APH_RISCV_GCC` / `APH_XTENSA_GCC` |
| *(hardware)* Motor does not turn, return codes OK | VCC2 missing, EN not driven, or encoder pin wired to EN | Check VCC2 (pin 8); check EN on a scope; verify N20 EN1/EN2 go to the MCU, not the L293D |
| *(hardware)* Motor turns the wrong way | M+/M− swapped | Swap the motor wires, or record the mapping (M-1) |
| *(hardware)* L293D hot | Stall, or current above 600 mA | Cut power; check the mechanism; measure current (CIRCUIT_DESIGN.md §2) |
| *(hardware)* Motor runs only at high duty | Driver voltage drop + gearbox friction | Expected to some degree; characterise the minimum duty on the bench |
| *(hardware)* Controller resets when motors start | Supply dip on a shared rail | Add bulk capacitance; check the grounding layout (HARDWARE_CONNECTIONS.md §5) |

---

## 11. Verification Checklist

| Status | State | Evidence |
|---|---|---|
| **IMPLEMENTED** | ✅ HAL + mock / ⬜ real ESP32-C6 adapter | `src/hal/hal_motor.c`, `src/mock/mock_motor.c` |
| **COMPILED** | ✅ | Native Zig 0.17.1 `-Werror`; ESP32-C6 and ESP32-CAM objects `-Werror` (script steps 3–5). No firmware link |
| **SOFTWARE TESTED** | ✅ | `test_motor_control`: 124/124 checks; full suite `test_c_hal_suite`: 429/429 (includes motor groups) |
| **MOCK TESTED** | ✅ | 11 demo scenarios + basic example: output identical to `expected_output/` (script step 4) |
| **SIMULATION TESTED** | 🟨 PARTIAL | Kinematic stepping only (`finger_close_open_sim`). No dynamic motor model (inertia, back-EMF, load, supply sag) exists yet |
| **HARDWARE INTEGRATION PREPARED** | 🟨 PARTIAL | Wiring, procedure, checklist, framework decision (ADR-001) and electronics decision sheet documented; config macros exist. 🚫 Blocked by D-1/D-3/D-4 (EQ-1/4/5/7); no ESP-IDF adapter or project yet |
| **HARDWARE TESTED** | ⬜ | No physical test performed |

**Open decisions:**

| ID | Decision | State | Record |
|---|---|---|---|
| D-1 | Final GPIO allocation and encoder interface strategy | **UNRESOLVED** (electronics) | [ELECTRONICS_DECISION_SHEET.md](../../docs/ELECTRONICS_DECISION_SHEET.md) |
| D-2 | Target framework for real ESP32-C6 drivers | **DECIDED: native ESP-IDF** (proposed pin v6.1.1); driver not yet implemented | [ADR-001](../../docs/decisions/ADR-001-esp-idf-target-framework.md) |
| D-3 | PWM frequency for N20 + L293D: 20 kHz **provisional** until bench-verified | **UNRESOLVED** (electronics) | [ELECTRONICS_DECISION_SHEET.md](../../docs/ELECTRONICS_DECISION_SHEET.md) |
| D-4 | L293D vs. alternative driver; needs motor rated voltage and stall current | **UNRESOLVED** (electronics) | [ELECTRONICS_DECISION_SHEET.md](../../docs/ELECTRONICS_DECISION_SHEET.md) |

---

## 12. References

**External (manufacturer and tool documentation):**
- Texas Instruments, *L293x Quadruple Half-H Drivers* datasheet, SLRS008: <https://www.ti.com/lit/ds/symlink/l293.pdf>
- Espressif, *ESP32-C6 Technical Reference Manual* (LEDC, GPIO, PCNT): <https://www.espressif.com/en/support/documents/technical-documents>
- Espressif, ESP-IDF LEDC API: <https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/api-reference/peripherals/ledc.html>
- Zig compiler: <https://ziglang.org/> · PyPI `ziglang`: <https://pypi.org/project/ziglang/>
- Mermaid diagram syntax: <https://mermaid.js.org/>

**Project-specific design decisions (this repository):**
- [docs/HARDWARE_REFERENCE.md](../../docs/HARDWARE_REFERENCE.md): hardware inventory, EQ-1 … EQ-8
- [docs/HARDWARE_INTEGRATION_GUIDE.md](../../docs/HARDWARE_INTEGRATION_GUIDE.md): bench procedures, L293D channel allocation
- [docs/PHASE_1_VERIFICATION_AUDIT.md](../../docs/PHASE_1_VERIFICATION_AUDIT.md): duty-limit and direction-validation corrections
- [config/hardware_config_template.h](../../config/hardware_config_template.h): pin macros
- [docs/MODULE_DOCUMENTATION_TEMPLATE.md](../../docs/MODULE_DOCUMENTATION_TEMPLATE.md): the standard this page follows
