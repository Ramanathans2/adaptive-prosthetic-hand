# Motor Control: Conceptual Circuit and Electrical Design Considerations

Part of the [motor_control module](README.md). Pin-level wiring is in [HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md).

> **This is a conceptual design for review, not a validated schematic.** A KiCad schematic will be produced only after the electronics team resolves EQ-1, EQ-4, EQ-5 and EQ-7. Drawing a polished schematic now would make unconfirmed choices look final.

---

## 1. One motor channel (repeated 5×)

```mermaid
flowchart LR
    subgraph MCU["NPG Lite ESP32-C6 (3.3 V logic)"]
        G1["GPIO IN1<br/>TODO"]
        G2["GPIO IN2<br/>TODO"]
        G3["GPIO PWM<br/>TODO (LEDC)"]
    end
    subgraph DRV["L293D, one H-bridge"]
        A1["xA (IN1)"]
        A2["yA (IN2)"]
        EN["x,yEN"]
        Y1["xY"]
        Y2["yY"]
        V2["VCC2 pin 8"]
        V1["VCC1 pin 16"]
    end
    subgraph MOT["N20 motor (motor wires only)"]
        MP["M+"]
        MN["M−"]
    end
    G1 --> A1
    G2 --> A2
    G3 --> EN
    Y1 --> MP
    Y2 --> MN
    VBAT["Battery rail (PROVISIONAL)"] --> V2
    V5["5 V buck"] --> V1
```
*Figure C1: Conceptual signal path for one finger channel. GPIO numbers are unassigned (TODO). The N20 encoder wires (VCC, GND, EN1, EN2) are deliberately absent: they belong to the encoder module and must not connect to the L293D.*

---

## 2. Is the L293D suitable for the N20 motors? (UNRESOLVED)

The decision needs **one measured number**: the N20 stall current at the voltage actually applied to it (EQ-5).

| Check | Requirement | Status |
|---|---|---|
| Continuous current | Running current per motor ≤ 600 mA (L293D, per channel) | **TODO**: N20 running current under finger load unknown |
| Peak / stall current | $I_{stall} = V_{motor}/R_{winding}$ ≤ 1.2 A peak (non-repetitive, datasheet), and stalls must be short | **TODO**: EQ-5. HR §2-D3 warns N20 stall may reach 1.0–1.5 A |
| Motor voltage | Voltage at the motor ≤ the N20's rated voltage | **TODO**: N20 variant (e.g. 6 V or 12 V) unknown; supply is PROVISIONAL 9–12.6 V |
| Thermal | Total L293D dissipation within package limits at the actual duty and current | **TODO**: depends on the above + PCB copper |

**How to measure the stall current (bench procedure for the electronics team):** use a current-limited bench supply set to the intended motor voltage, with the limit about 1.5 A. Connect one N20 directly (no L293D), hold the output shaft firmly for under 2 s, and read the current. Repeat for all five motors and record the results here.

**How to estimate it without stalling the motor:** measure the winding resistance $R$ with a multimeter across M+/M−, rotating the shaft slightly and taking the lowest stable reading. Then $I_{stall} \approx V_{motor} / R$.

**L293D voltage drop.** The L293D is a bipolar driver. Its datasheet lists output saturation voltages for the high-side and low-side transistors, and the combined drop grows with current (on the order of a few volts near 600 mA). The motor therefore receives noticeably less than VCC2. Check the exact values in the datasheet tables for the measured current.

**If the L293D is not suitable**, the options are: reduce the motor voltage, use a lower-current N20 variant, or use a MOSFET-based dual H-bridge driver rated for the stall current. *This is the electronics team's decision.* The HAL API would not change; only the real adapter would.

---

## 3. Protection already provided by software (verified in native tests)

| Protection | Where | Evidence |
|---|---|---|
| Duty never exceeds `max_duty_percent` (default 95 % → 242) | `hal_motor_set_pwm`, `hal_motor_set_speed` in [src/hal/hal_motor.c](../../src/hal/hal_motor.c) | [tests/test_motor_control.c](tests/test_motor_control.c) T08; demo §7 |
| Unknown direction values rejected (no undefined input pattern reaches the driver) | `hal_motor_direction_valid()` in [src/hal/hal_motor.c](../../src/hal/hal_motor.c) | T10; demo §9 |
| Commands to non-existent or uninitialised channels rejected | same file | T02, T09, T13; demo §8, §10 |
| All motors can be braked with one call | `hal_motor_stop_all(true)` | T06; demo §11 |

Software **cannot** replace hardware protection. A duty ceiling lowers the average current but not the instantaneous stall current. The fuse, the driver's current rating and thermal design remain hardware responsibilities.

---

## 4. Supporting components and good practice

| Item | Purpose | Status |
|---|---|---|
| Internal clamp diodes | Absorb inductive kick at switch-off | Built into L293D (datasheet) |
| 100 nF ceramic at VCC1 and at VCC2, close to each IC | Suppress switching noise | Recommendation; values TODO |
| Bulk electrolytic on the motor rail | Supply ripple when motors start | Recommendation; value TODO |
| Copper area on GND pins 4, 5, 12, 13 | Heat removal (the DIP package conducts heat through these pins) | TODO with PCB/perfboard layout |
| Unused bridge inputs tied to GND | Prevent spurious enable | Required (HR §2-B6) |
| Fuse on the battery rail | Limit fault current | Required; rating TODO (EQ-5, EQ-7) |

---

## 5. Electrical safety precautions

1. First power-up on a **current-limited bench supply**, never directly on the battery (HIG §4.3).
2. Never connect motor terminals or VCC2 to a GPIO or to the 3.3 V rail.
3. Check polarity of VCC1/VCC2 before inserting the ICs. Reversed supply destroys the L293D.
4. Keep stalls short: a stalled N20 on an L293D overheats within seconds.
5. Disconnect the battery before rewiring. Lithium cells can deliver very large short-circuit currents.
