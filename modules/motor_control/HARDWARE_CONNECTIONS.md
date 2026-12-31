# Motor Control: Hardware Components, Wiring and Pin Mapping

Part of the [motor_control module](README.md).

> **Status of everything on this page: CONCEPTUAL WIRING, NOT AN ELECTRICALLY VALIDATED CIRCUIT.**
> Sources: [docs/HARDWARE_REFERENCE.md](../../docs/HARDWARE_REFERENCE.md) (HR), [docs/HARDWARE_INTEGRATION_GUIDE.md](../../docs/HARDWARE_INTEGRATION_GUIDE.md) (HIG), [examples/main_controller/hardware_config.h](../../examples/main_controller/hardware_config.h), and the TI L293D datasheet (SLRS008).
> The project report `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx` cited by HR is **not in this repository**, so it could not be checked directly.

Tags used below: **CONFIRMED** = stated as a requirement or fact in the repository's hardware documents (not electrically measured). **PROVISIONAL** = proposed in the repository documents, not yet decided. **TODO** = unknown, electronics team must supply.

---

## 1. Components

| Component | Qty | Purpose | Key ratings | Tag | Source |
|---|---|---|---|---|---|
| NPG Lite ESP32-C6 board | 1 | Generates direction and PWM signals | 3.3 V logic GPIO; revision, schematic and free pins unknown | CONFIRMED (board); TODO (pins, EQ-1) | HR §1, §2-D1 |
| L293D quad half-H driver (DIP-16) | 3 | 6 H-bridges; 5 used, 1 disabled | VCC1 (logic) 4.5–7 V; VCC2 (motor) up to 36 V; 600 mA continuous / 1.2 A peak per channel; internal clamp diodes | CONFIRMED (qty, use); ratings from TI datasheet | HR §1, §2-B6 |
| N20 geared DC motor with encoder | 5 | Finger actuation (Thumb … Pinky) | 6-wire connector `VCC, GND, EN1, EN2, M+, M-`; rated voltage, gear ratio, stall current **TODO** (EQ-5) | CONFIRMED (qty, connector) | HR §1 |
| Motor supply (battery rail) | 1 | Feeds L293D VCC2 (pin 8) | Reported "12 V". The 6×18650 topology is unconfirmed: 3S2P would be 11.1 V nominal / 12.6 V full / about 9–9.6 V cut-off | PROVISIONAL (EQ-7) | HR §2-A3, §2-C4 |
| 5 V buck converter | 1 (shared) | Feeds L293D VCC1 (pin 16) | 5.0 V; current budget shared with camera and servo | CONFIRMED (exists); load capacity TODO | HR §1, §3.1 |
| Fuse + main switch | 1 | Protects the battery rail | Rating must cover the motor stall budget; **TODO** | PROVISIONAL | HR §3.1, HIG §2.1 |
| Decoupling capacitors | per IC | Local supply stability | Values **TODO** (common practice: 100 nF ceramic at VCC1 and VCC2, plus bulk electrolytic on VCC2) | Recommendation only | – |

---

## 2. Channel allocation (PROVISIONAL, from HIG §4.3)

| Software channel | Finger | L293D IC | Bridge | EN pin | IN1 / IN2 pins | Outputs → motor |
|---|---|---|---|---|---|---|
| 0 | Thumb  | IC1 | A | 1 (`1,2EN`) | 2 (`1A`) / 7 (`2A`)   | 3 (`1Y`) → M+, 6 (`2Y`) → M− |
| 1 | Index  | IC1 | B | 9 (`3,4EN`) | 10 (`3A`) / 15 (`4A`) | 11 (`3Y`) → M+, 14 (`4Y`) → M− |
| 2 | Middle | IC2 | A | 1  | 2 / 7   | 3 → M+, 6 → M− |
| 3 | Ring   | IC2 | B | 9  | 10 / 15 | 11 → M+, 14 → M− |
| 4 | Pinky  | IC3 | A | 1  | 2 / 7   | 3 → M+, 6 → M− |
| – | unused | IC3 | B | 9 → GND | 10, 15 → GND | 11, 14 not connected |

![L293D pinout](images/l293d_pinout.svg)

*Figure H1: L293D DIP-16 pinout (TI SLRS008), showing which pins belong to H-bridge A and B. The bridge annotations are this project's naming.*

---

## 3. Motor connector vs. encoder connector: do not mix them up

Each N20 has **one 6-wire connector carrying two unrelated circuits**:

| N20 wire | Circuit | Goes to | Handled by |
|---|---|---|---|
| `M+`, `M-` | **Motor power** (high current) | L293D outputs `xY` | **this module** |
| `VCC`, `GND` | Encoder sensor supply | 3.3 V or 5 V rail (**TODO**, EQ-8) + GND | encoder module |
| `EN1`, `EN2` | **Encoder outputs** (quadrature A/B) | ESP32-C6 **input** pins (level-shifted if 5 V) | encoder module |

> ⚠ **N20 `EN1`/`EN2` are ENCODER OUTPUTS. L293D `1,2EN`/`3,4EN` are DRIVER ENABLE INPUTS.**
> Connecting an encoder output to an L293D enable would let the encoder randomly switch the motor on and off. Connecting an MCU PWM output to an encoder output would short two outputs together. In this documentation, driver enables are always written `1,2EN`/`3,4EN` or "PWM/EN", and encoder lines are always written "encoder A/B (N20 EN1/EN2)".

---

## 4. Per-channel signals from the controller

| Signal | Direction | Logic level | Function | Config macro | GPIO |
|---|---|---|---|---|---|
| IN1 | ESP32-C6 → L293D `xA` | 3.3 V | direction bit 1 | `CONF_MOTOR_n_DIR_IN1_PIN` | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| IN2 | ESP32-C6 → L293D `yA` | 3.3 V | direction bit 2 | `CONF_MOTOR_n_DIR_IN2_PIN` | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |
| PWM/EN | ESP32-C6 → L293D `x,yEN` | 3.3 V | speed (PWM) and coast | `CONF_MOTOR_n_PWM_EN_PIN` | **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** |

(`n` = 0…4. All 15 macros are currently `-1` in [examples/main_controller/hardware_config.h](../../examples/main_controller/hardware_config.h).)

**Logic-level compatibility:** the L293D datasheet gives a minimum input-high voltage of 2.3 V with VCC1 = 5 V, so 3.3 V GPIO outputs should register as HIGH. *Datasheet value; confirm on the bench.*

**What is missing, precisely:**
1. Which ESP32-C6 GPIO numbers on the NPG Lite are free for these signals (needs the NPG Lite schematic and reserved/strapping-pin list, EQ-1).
2. Whether there are enough pins. The 3-wire scheme needs **15 GPIOs** for motors alone; the whole hand needs 26–32 vs. roughly 22 usable (HR §2-D4, EQ-4). Options the electronics team must choose between:
   - **(a)** 3 pins per motor (IN1, IN2, PWM on EN): 15 GPIO, simplest software.
   - **(b)** EN tied HIGH and PWM applied to IN1 or IN2: 10 GPIO, but coast is no longer available, and the real adapter must switch PWM between pins.
   - **(c)** An I2C PWM/GPIO expander (e.g. PCA9685, mentioned in EQ-4): 2 shared I2C pins; adds latency and a part.
3. PWM resources: the ESP32-C6 datasheet states "LED PWM controller, up to 6 channels", so 5 motors + 1 servo on LEDC would use all of them. The chip also has an **MCPWM** motor-control PWM peripheral that can carry the motor PWMs instead. Options P1–P3 are in [ADR-001 §4](../../docs/decisions/ADR-001-esp-idf-target-framework.md); the choice is part of D-1.

The HAL API does not change between options (a), (b) and (c); only the future real adapter differs.

---

## 5. Power and ground

```mermaid
flowchart LR
    BAT["Battery rail<br/>PROVISIONAL 9–12.6 V"] --> FUSE["Fuse + switch<br/>rating TODO"]
    FUSE --> VS["L293D ×3<br/>pin 8 VCC2"]
    FUSE --> BUCK5["Buck 5 V"]
    BUCK5 --> VL["L293D ×3<br/>pin 16 VCC1"]
    BUCK5 -.-> OTHER5["ESP32-CAM, servo<br/>(other modules)"]
    VS --> M["5× N20 M+/M−<br/>via L293D outputs"]
    GND(("Common GND")) --- VSG["L293D pins 4,5,12,13"]
    GND --- MCUG["NPG Lite GND"]
    GND --- BATG["Battery −"]
```
*Figure H2: Conceptual motor power path. Solid arrows are the motor-module supplies; the dashed arrow shows the shared 5 V rail. **PROVISIONAL, not validated.***

Rules (from HR §3.1 and HIG §2):
1. **Never power motors from a GPIO pin or from the 3.3 V rail.** Motors are powered only through L293D VCC2.
2. **One common ground** is required: the L293D logic inputs are referenced to ground, so the NPG Lite GND, L293D GND pins and battery negative must be connected.
3. Route the high-current motor return (L293D GND pins) back to the battery separately from the sensitive EMG/ADC grounds, joining at one point (HIG §2.1-3).
4. Measure both buck outputs under load before connecting any IC (HIG §2.1).

---

## 6. Unused sixth H-bridge (IC3 bridge B)

Hold it disabled: tie `3,4EN` (pin 9), `3A` (pin 10) and `4A` (pin 15) to GND, and leave outputs 11 and 14 unconnected (HIG §4.3, HR §2-B6). Floating inputs could switch the bridge on unpredictably.

---

## 7. Open questions for the electronics team (motor-specific)

| ID | Question | Blocks |
|---|---|---|
| EQ-1 | NPG Lite schematic and free-GPIO list | any pin assignment |
| EQ-4 | Pin budget: option (a), (b) or (c) above? | real adapter design |
| EQ-5 | N20 rated voltage and **stall current at the actual motor voltage** | L293D suitability, fuse rating, duty ceiling |
| EQ-7 | Battery topology and voltage range | motor voltage, L293D VCC2 headroom |
| M-1 | Mapping of FORWARD (IN1=H) to finger close/open for each finger | sign conventions in closed-loop control |
| M-2 | Decoupling capacitor values; heatsinking / copper area for the L293Ds | thermal design |
