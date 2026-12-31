# Electronics Team Decision Sheet: Motor and Encoder Subsystem

**Issued:** 2026-11-26 · **For:** electronics team · **From:** software (motor_control pilot)
**Why this matters:** the software is implemented and tested on a PC. It cannot be connected to the real hand until the three decisions below are made. Please return the filled-in tables. **Do not guess. "Unknown" is a valid answer.**

Background reading: [modules/motor_control/HARDWARE_CONNECTIONS.md](../modules/motor_control/HARDWARE_CONNECTIONS.md), [CIRCUIT_DESIGN.md](../modules/motor_control/CIRCUIT_DESIGN.md), [HARDWARE_REFERENCE.md](HARDWARE_REFERENCE.md) (EQ-1 … EQ-8), [decisions/ADR-001](decisions/ADR-001-esp-idf-target-framework.md).

---

## D-1: GPIO allocation and encoder interface strategy (UNRESOLVED)

**Known facts (ESP32-C6 datasheet v1.6):** 30 GPIOs on QFN40 or 22 on QFN32. Five are strapping pins (GPIO4, 5, 8, 9, 15). GPIO16/17 carry UART0 (U0TXD/U0RXD), which is normally the programming and log port. The chip has LEDC (up to 6 PWM channels), MCPWM and PCNT. PCNT is believed to have 4 units and must be confirmed in the TRM.

**Signals needed** (HARDWARE_REFERENCE §2-D4): motors 10–15, encoders 10, ADS1115 I2C 2, fifth FSR ADC 1, camera UART 2, servo 1, E-stop 1–2. **Total 27–33.**

| # | Information needed | How to obtain | Answer |
|---|---|---|---|
| 1.1 | NPG Lite board revision and schematic | board documentation / vendor | |
| 1.2 | ESP32-C6 package on the NPG Lite (QFN40 or QFN32) and flash type | schematic / module marking | |
| 1.3 | List of GPIOs physically broken out **and free** (not used by EMG front-end, USB, LEDs, flash, strapping) | schematic | |
| 1.4 | Motor pin scheme: **(a)** IN1+IN2+PWM-EN = 15 pins · **(b)** EN tied high, PWM on IN = 10 pins, no coast · **(c)** I2C PWM/GPIO expander | team decision | |
| 1.5 | Encoder strategy: **(i)** 4 on PCNT + 1 on GPIO interrupts · **(ii)** encoder co-processor / expander · **(iii)** fewer encoded fingers | team decision | |
| 1.6 | Is UART0 (GPIO16/17) kept for programming/logging? If yes, which pins carry the camera link? | team decision | |
| 1.7 | Final pin table: every `CONF_*_PIN` in [examples/main_controller/hardware_config.h](../examples/main_controller/hardware_config.h) | after 1.1–1.6 | |

---

## D-3: PWM frequency for N20 + L293D (PROVISIONAL 20 kHz)

The software default is **20 kHz** (`pwm_frequency_hz`). It stays provisional until bench data supports it. The L293D is a slow bipolar driver, so its switching losses and its linearity at 20 kHz must be checked.

| # | Measurement | Procedure | Result |
|---|---|---|---|
| 3.1 | L293D case temperature after 60 s at maximum duty (242/255), one motor, free shaft, at 20 kHz, 5 kHz and 1 kHz | thermocouple / IR thermometer | |
| 3.2 | Minimum duty at which the finger starts moving, at each frequency | step duty upward | |
| 3.3 | Speed vs. duty (or encoder ticks/s) at 25 / 50 / 75 / 95 %, at each frequency | encoder or tachometer | |
| 3.4 | Audible noise at each frequency | listen | |
| 3.5 | EN and output waveform rise/fall at the chosen frequency | oscilloscope | |
| 3.6 | **Chosen frequency** and reason | | |

---

## D-4: L293D suitability vs. an alternative driver (UNRESOLVED)

The L293D (TI SLRS008) is rated **600 mA continuous and 1.2 A peak per channel**, with VCC2 up to 36 V. HARDWARE_REFERENCE §2-D3 warns that N20 stall current may reach 1.0–1.5 A. **No decision can be made without the measurements below.**

| # | Information / measurement | How | Per motor (Thumb, Index, Middle, Ring, Pinky) |
|---|---|---|---|
| 4.1 | N20 **rated voltage** and **gear ratio** (label or purchase listing) | documentation | |
| 4.2 | Winding resistance across M+/M− (lowest stable reading while turning the shaft slightly) | multimeter | |
| 4.3 | **Stall current** at the actual motor voltage: current-limited bench supply (limit about 1.5 A), shaft held for **< 2 s**, motor connected directly (no L293D) | bench supply ammeter | |
| 4.4 | Running current with the finger closing on a typical object | bench supply ammeter | |
| 4.5 | Actual motor-rail voltage range (battery topology, EQ-7): full / nominal / cut-off | multimeter | |
| 4.6 | Voltage at the motor terminals through the L293D at 95 % duty and the running current | multimeter | |

**Decision rule proposed by software (to be confirmed by electronics):**
- Keep the L293D only if the running current (4.4) is ≤ 600 mA with margin, the stall current (4.3) is ≤ 1.2 A, and stalls can be ended in software within a short bound (the duration is to be set by the electronics team).
- Otherwise choose a driver rated above the measured stall current. The software HAL does not change; only the ESP-IDF adapter does.

---

## Return checklist
- [ ] D-1 tables 1.1–1.7 completed
- [ ] D-3 measurements 3.1–3.6 completed
- [ ] D-4 measurements 4.1–4.6 completed for all five motors
- [ ] Results committed to the repository, or sent to the software lead, with photos of the bench setup
