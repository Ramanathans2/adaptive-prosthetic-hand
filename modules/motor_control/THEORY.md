# Motor Control: Theory and Working Principle

Part of the [motor_control module](README.md). Read this before the hardware and code sections.
Every number labelled *example* is illustrative. Project-specific values are in [HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md).

---

## 1. The brushed DC motor

A brushed DC motor turns electrical current into torque. Current flows through coils on the rotating armature. The brushes and commutator keep switching which coil carries current, so the magnetic force always pushes the shaft in the same direction.

Three relationships are enough for this project:

| Relationship | Equation | Meaning |
|---|---|---|
| Torque ∝ current | $T = k_t \cdot I$ | More current → more turning force. A finger squeezing an object draws more current. |
| Speed ∝ back-EMF | $E_b = k_e \cdot \omega$ | A spinning motor generates a voltage opposing the supply. |
| Electrical balance | $V = I \cdot R + E_b$ | Supply voltage = resistive drop + back-EMF. |

**Stall** is the case $\omega = 0$, which happens when the finger is blocked by an object or a mechanical end stop. Then $E_b = 0$ and the current rises to its maximum:

$$I_{stall} = \frac{V}{R}$$

This is the largest current the motor can draw, and it is the number that decides whether a driver chip survives (see [CIRCUIT_DESIGN.md §2](CIRCUIT_DESIGN.md)). For the project's N20 motors this value is **not yet known** (EQ-5).

**N20 geared motor:** a small (about 12 mm) brushed DC motor with a metal gearbox. The gearbox trades speed for torque: the output shaft turns $N$ times slower and about $N$ times stronger, minus friction losses, where $N$ is the gear ratio. The project's N20 units also carry a two-channel magnetic encoder on the motor shaft. That encoder belongs to the [encoder feedback module](../../docs/modules/encoder_interface.md), not to this one.

---

## 2. Reversing direction: the H-bridge

The direction of rotation follows the polarity of the voltage across the motor terminals (M+ and M−). An **H-bridge** is four switches arranged like the letter H around the motor:

```mermaid
flowchart TB
    VS["VS (motor supply)"] --- S1["S1 high-side"] & S3["S3 high-side"]
    S1 --- MP(("M+"))
    S3 --- MN(("M−"))
    MP --- MOTOR["DC motor"] --- MN
    MP --- S2["S2 low-side"]
    MN --- S4["S4 low-side"]
    S2 --- GND["GND"]
    S4 --- GND
```
*Figure T1: H-bridge concept. Closing S1+S4 drives current M+→M− (one direction); closing S3+S2 reverses it. Closing S1+S2 (or S3+S4) shorts the supply ("shoot-through") and must never happen. The driver IC's internal logic prevents it.*

| Switches closed | Motor voltage | Result |
|---|---|---|
| S1 + S4 | +V | rotates one way (this project calls it **FORWARD**) |
| S3 + S2 | −V | rotates the other way (**REVERSE**) |
| S2 + S4 (or S1 + S3) | 0, terminals shorted | **BRAKE**: back-EMF drives current through the short and stops the motor quickly |
| all open | floating | **COAST**: motor free-wheels to a stop |

Which physical direction (finger closing or opening) "FORWARD" corresponds to depends on how M+/M− are wired and how the gearbox is mounted. **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED**: record the actual mapping per finger after the first bench test.

---

## 3. The L293D driver

The L293D (Texas Instruments, datasheet SLRS008) contains **four half-bridges**. Two half-bridges form one full H-bridge, so **one L293D drives two DC motors bidirectionally**. Three L293Ds give six H-bridges. The project uses five; the sixth is unused and must be held disabled.

Each H-bridge has three logic inputs:

| Input | Datasheet name (bridge A / bridge B) | Function |
|---|---|---|
| Enable | `1,2EN` / `3,4EN` | HIGH = outputs active; LOW = outputs off (high impedance) |
| Input 1 | `1A` / `3A` | sets output `1Y` / `3Y` (→ M+) |
| Input 2 | `2A` / `4A` | sets output `2Y` / `4Y` (→ M−) |

Bidirectional motor control truth table (from the TI datasheet's bidirectional DC motor example):

| EN | IN1 (xA) | IN2 (yA) | Motor | `motor_direction_t` |
|---|---|---|---|---|
| H | H | L | turns one way | `MOTOR_DIR_FORWARD` (1) |
| H | L | H | turns the other way | `MOTOR_DIR_REVERSE` (2) |
| H | H | H | fast motor stop | `MOTOR_DIR_BRAKE` (3) |
| H | L | L | fast motor stop | (equivalent brake) |
| L | X | X | free-running stop | `MOTOR_DIR_COAST` (0) |

The "D" in L293D means it includes **internal clamp (flyback) diodes**, which absorb the inductive voltage spike when motor current is switched off.

> **Naming hazard:** the L293D's **EN** pins are *driver enable inputs*. The N20 motor's connector also has pins labelled **EN1/EN2**, but those are *encoder outputs*. They are completely different signals and must never be connected together. See [HARDWARE_CONNECTIONS.md §3](HARDWARE_CONNECTIONS.md).

---

## 4. Speed control: PWM and duty cycle

A microcontroller pin is either ON or OFF. It cannot output "half voltage". **Pulse-width modulation (PWM)** switches the enable input on and off very quickly. Because the motor's inductance and mechanical inertia smooth the pulses, the motor responds to the **average** voltage:

$$D = \frac{t_{on}}{T}, \qquad V_{avg} \approx D \cdot V_{motor}, \qquad T = \frac{1}{f_{PWM}}$$

![PWM waveforms at 25 %, 50 % and 95 % duty](images/pwm_duty_cycle.svg)

*Figure T2: Three PWM signals with the same period T. The blue trace is the enable pin; the dashed orange line is the average voltage. Duty values are the 8-bit counts used by the HAL (64, 128, 242 of 255). This is an idealised drawing; it ignores the driver's voltage drop.*

**Duty-cycle resolution.** With $b$ bits of PWM resolution the duty is an integer count $0 \ldots 2^b - 1$. The project uses $b = 8$, so $0 \ldots 255$:

$$D = \frac{\text{duty count}}{2^b - 1} \qquad \text{e.g. } 128/255 = 50.2\,\%$$

**Duty ceiling.** The HAL enforces a per-channel maximum (`max_duty_percent`, default 95 %):

$$\text{max\_raw} = \left\lfloor \frac{(2^b - 1) \cdot \text{max\_duty\_percent}}{100} \right\rfloor = \left\lfloor \frac{255 \cdot 95}{100} \right\rfloor = 242$$

A command above 242 is rejected with `HAL_ERR_OUT_OF_RANGE` and never reaches the driver. A ceiling limits the average voltage, and with it the current and heat in the driver. It does **not** limit stall current during the ON part of each pulse; that needs current sensing or a suitable driver (see [CIRCUIT_DESIGN.md §2](CIRCUIT_DESIGN.md)).

**PWM frequency.** The configured default is 20 kHz (`pwm_frequency_hz`), which is above human hearing. Higher frequencies mean more switching transitions per second, and so more switching loss in the driver. The L293D is a relatively slow bipolar driver. Whether 20 kHz is appropriate for it (heat, and how linear speed is versus duty) must be checked on the bench. **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** (decision D-3, [electronics decision sheet](../../docs/ELECTRONICS_DECISION_SHEET.md)). 20 kHz stays provisional until then.

**PWM during the OFF time.** When PWM is applied to EN, the bridge outputs float during each OFF interval, so the motor coasts between pulses. This "sign-magnitude with coast" scheme is the simplest one for the L293D.

---

## 5. Stopping and fault handling

| Situation | Action in software | Why |
|---|---|---|
| Normal stop, finger may relax | `hal_motor_stop(ch, false)` → COAST | No braking current; gentlest |
| Hold position / stop quickly | `hal_motor_stop(ch, true)` → BRAKE | Back-EMF dissipated in the short; motor stops fast |
| Emergency (any fault) | `hal_motor_stop_all(true)` | All five channels braked with one call |
| Stall (blocked finger) | detect, then stop | At stall, current = $I_{stall}$ continuously, which overheats the driver and the motor |

**How a stall is detected** in the real system is still open. Options are: no encoder ticks while duty > 0, or a current measurement. This module only *reports* `MOTOR_STATUS_STALL` when the driver says so. The mock driver lets tests inject one with `mock_motor_inject_stall()`. Detecting a stall and deciding what to do about it is the job of the closed-loop and safety modules (Phases 4 and 8).

---

## 6. Glossary

| Term | Meaning |
|---|---|
| Back-EMF | Voltage generated by a spinning motor, opposing the supply |
| Brake (dynamic braking) | Shorting the motor terminals so back-EMF current stops the motor |
| Coast | Disconnecting the motor so it free-wheels |
| Duty cycle | Fraction of each PWM period the output is ON |
| H-bridge | Four-switch circuit that can apply either polarity to a motor |
| HAL | Hardware Abstraction Layer: software interface that hides which hardware (or mock) is underneath |
| PWM | Pulse-width modulation: rapid ON/OFF switching to control average power |
| Stall | Motor energised but not turning; current is at its maximum |
| Mock driver | Software that pretends to be the hardware, so code can run on a PC |
