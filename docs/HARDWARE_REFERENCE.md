# Adaptive Prosthetic Hand - Hardware Reference & Engineering Report Analysis

**Document Version:** 1.0.0  
**Date:** 2026-11-25  
**Primary Source Document:** `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx`  
**Authoritative Hardware Scope:** Consolidated hardware inventory, reported connections, known electrical constraints, provisional interfaces, and outstanding engineering questions.

---

## 1. Hardware Inventory & Component Specifications

| Component | Quantity | Purpose in System | Engineering Notes & Status |
| :--- | :---: | :--- | :--- |
| **NPG Lite ESP32-C6 Board** | 1 | Main Controller & EMG Platform | Hosts ESP32-C6 MCU (RISC-V core); dedicated EMG analog frontend; pinout & board revision require physical verification. |
| **ESP32-CAM Board** | 1 | Vision Processing Node | Equipped with OV2640 camera sensor; executes capture & TinyML object inference; links via UART to NPG Lite. |
| **N20 Geared DC Motors with Encoders** | 5 | Actuation for 5 Fingers | 6-wire connector per motor: `VCC`, `GND`, `EN1`, `EN2`, `M+`, `M-`. `EN1`/`EN2` are encoder outputs (NOT driver enables); `M+`/`M-` are motor DC terminals. |
| **L293D Motor Driver ICs** | 3 | Multi-channel H-Bridge Drivers | 3x dual H-bridge ICs provide 6 channels total (5 channels used for 5 fingers; 1 channel unused). Motor supply pin 8 (`VS`), logic supply pin 16 (`VSS`). |
| **MG90S Servo** | 1 | Auxiliary Actuator (Wrist / Thumb) | Metal-gear micro-servo (5V PWM, 50 Hz). Existing angle control logic reported as completed by project owner; signal pin unallocated. |
| **FSR Force Sensors** | 5 | Fingertip Pressure Measurement | Analog piezoresistive sensors positioned at the 5 fingertips for contact & grip force monitoring. |
| **ADS1115 ADC Module** | 1 | 16-Bit I2C ADC (4 Channels) | Four single-ended analog inputs (A0–A3) assigned to read 4 FSRs. Does NOT support 5 channels directly. |
| **10 kΩ Resistors** | 5 | FSR Voltage Divider Resistors | Non-polarized pull-down resistors forming voltage dividers: $3.3\text{V} \rightarrow \text{FSR} \rightarrow \text{V}_{sig} \rightarrow 10\text{k}\Omega \rightarrow \text{GND}$. |
| **18650 Li-ion Cells** | 6 | System Power Source | 6x rechargeable cells. Series/parallel configuration unconfirmed (e.g. 3S2P = 11.1V nom / 12.6V peak; NOT intrinsically 12.0V). |
| **Buck Converters** | 2 | Step-down Voltage Regulators | 1 converter set to 5.0V (L293D logic, camera, servo); 1 converter set to 3.3V (ADS1115, FSR dividers, NPG Lite logic). |
| **3S BMS / Charger / Fuse** | 1 | Battery Management & Protection | Required for safe pack charging, over-current cutoff, and cell balancing; ratings must match motor stall & pack draw. |

---

## 2. Status Classification of Hardware Details

To prevent assumptions from contaminating software development, hardware information is classified into four distinct categories:

### Category A: Reported as Completed by Project Owner
*(Note: Reported as completed in discussion, but has NOT been independently inspected or electrically verified)*
1. Six 18650 cells assembled into a battery arrangement.
2. Battery output routed to two buck converters (adjusted to 5V and 3.3V rails).
3. 12V supply line wired to motor supply input (Pin 8, `VS`) of all three L293D drivers.
4. 5V regulated supply line wired to logic supply input (Pin 16, `VSS`) of all three L293D drivers.
5. Six EMG electrode inputs and one reference electrode connected to the NPG Lite EMG interface.
6. All five FSR sensors physically wired with 10 kΩ pull-downs, and ADS1115 module connected.
7. ESP32-CAM physically connected to the main controller.
8. MG90S servo physically connected to power rails (signal pin unresolved).
9. Basic servo angle positioning code reported as functional.

### Category B: Confirmed by Project Documentation
1. System requires five independent finger actuation channels (Thumb, Index, Middle, Ring, Pinky).
2. System requires five independent fingertip pressure sensing channels.
3. ADS1115 has strictly four analog input channels (`A0`, `A1`, `A2`, `A3`); the fifth FSR cannot be connected to ADS1115 without hardware multiplexing.
4. Each N20 motor has two dedicated encoder output lines (`EN1` and `EN2`).
5. Five quadrature encoders produce a total of ten digital feedback signals.
6. Three L293D ICs provide a maximum of six H-bridge channels; channel 6 must remain disabled with inputs tied to defined logic levels.
7. Dual-microcontroller architecture: NPG Lite ESP32-C6 as main controller, ESP32-CAM as vision node.

### Category C: Provisional Design Decisions (Subject to Verification)
1. **Fifth FSR Channel:** Reading the fifth FSR via an available onboard ADC pin on NPG Lite ESP32-C6.
2. **Inter-Board Serial Pins:** UART communication using `GPIO16` (TX) and `GPIO17` (RX) on NPG Lite.
3. **I2C Bus Pins for ADS1115:** Provisional allocation of `GPIO22` (SCL) and `GPIO23` (SDA).
4. **Battery Pack Topology:** 3S2P wiring assumption producing 11.1V nominal / 12.6V peak.
5. **Servo Signal Placement:** Moving servo PWM signal to ESP32-CAM or keeping on NPG Lite.

### Category D: Unresolved Specifications & Critical Questions
1. **NPG Lite Board Revision & Pinout:** Exact pin labels, schematic, strapping pins, and reserved pins are unknown.
2. **EMG Signal Conditioning:** Unclear whether NPG Lite outputs raw differential biopotential voltages requiring high-gain digital filtering or pre-conditioned envelope analog voltages.
3. **L293D Current Compatibility:** L293D continuous channel current rating is ~600 mA (1.2A peak). N20 motor stall current at 12V can exceed 1.0A–1.5A. Risk of thermal shutdown or driver burnout under finger grip stall.
4. **GPIO Resource Shortage:** NPG Lite ESP32-C6 has limited GPIOs. Total required signals:
   - Camera UART: 2 pins
   - ADS1115 I2C: 2 pins
   - Fifth FSR ADC: 1 pin
   - Motor Direction (5 channels $\times$ 2 inputs): 10 pins (or 5 direction + 5 PWM enable = 10 to 15 pins)
   - Encoder Inputs: 10 pins (5 motors $\times$ 2 channels)
   - Servo PWM: 1 pin
   - Emergency Stop / Fault Input: 1–2 pins
   *Total required GPIOs:* 26 to 32 pins. The ESP32-C6 has only ~22 usable GPIOs total, many of which are bootstrapping pins. Directly connecting all signals to NPG Lite without an external expander or dedicated encoder processor is electrically unfeasible.
5. **Servo GPIO Routing:** MicroSD card on ESP32-CAM occupies `GPIO2`, `GPIO4`, `GPIO12`, `GPIO13`, `GPIO14`. If SD card is used, ESP32-CAM cannot host the servo pin without conflicts.
6. **Encoder Signal Voltage:** Whether N20 encoder hall sensors are powered at 3.3V or 5V; if 5V, logic level shifting is required before connecting to ESP32 3.3V GPIOs.

---

## 3. Detailed Circuit Interconnection Architecture

### 3.1. Power Distribution Topology
```text
[6x 18650 Cells (3S2P)] ---> [Fuse / Main Switch] ---> [Battery Rail (11.1V - 12.6V)]
                                                      |
                  +-----------------------------------+-----------------------------------+
                  |                                   |                                   |
                  v                                   v                                   v
        [L293D Pin 8 (VS)]                  [Buck Converter #1]                 [Buck Converter #2]
        (Motor Power Supply)                        |                                   |
        Direct battery voltage                      v                                   v
                                              [5.0V Regulated Rail]               [3.3V Regulated Rail]
                                              - L293D Pin 16 (VSS)                - ADS1115 VDD
                                              - MG90S Servo VCC                   - 5x FSR Voltage Dividers
                                              - ESP32-CAM 5V Input                - NPG Lite 3V3 Reference
```

### 3.2. FSR 5-Channel Hybrid Acquisition Topology
```text
3.3V Rail -------------------------+--------------------+--------------------+--------------------+--------------------+
                                   |                    |                    |                    |                    |
                                [FSR 1]              [FSR 2]              [FSR 3]              [FSR 4]              [FSR 5]
                                (Thumb)              (Index)              (Middle)             (Ring)               (Pinky)
                                   |                    |                    |                    |                    |
Signal Junction -------------------+--------------------+--------------------+--------------------+                    |
                                   |                    |                    |                    |                    |
                                [10k Ohm]            [10k Ohm]            [10k Ohm]            [10k Ohm]            [10k Ohm]
                                   |                    |                    |                    |                    |
                                  GND                  GND                  GND                  GND                  GND
                                   |                    |                    |                    |                    |
Destination:                   ADS1115 A0           ADS1115 A1           ADS1115 A2           ADS1115 A3          NPG Lite ADC Pin
                               \____________________________________________________/                                  |
                                                          |                                                             |
                                               I2C Bus (SDA / SCL)                                                      |
                                                          |                                                             |
                                                          v                                                             v
                                        +-----------------------------------------------------------------------------------+
                                        |                   UNIFIED 5-CHANNEL FSR SOFTWARE INTERFACE                        |
                                        +-----------------------------------------------------------------------------------+
```

### 3.3. Motor & Encoder Topology (Per Channel, $\times 5$)
```text
                                  +-------------------+
                                  |     L293D IC      |
NPG Lite DIR_A (GPIO) ----------> | IN1 (Pin 2)       |
NPG Lite DIR_B (GPIO) ----------> | IN2 (Pin 7)       | ===> OUT1 (Pin 3) ---> N20 Motor Terminal M+
NPG Lite PWM_EN (GPIO) ---------> | EN1 (Pin 1)       | ===> OUT2 (Pin 6) ---> N20 Motor Terminal M-
                                  | VS (Pin 8: 12V)   |
                                  | VSS (Pin 16: 5V)  |
                                  | GND (Pins 4,5,12) |
                                  +-------------------+

                                  +-------------------+
                                  |   N20 ENCODER     |
NPG Lite ENC_A (GPIO/Counter) <-- | EN1 (Channel A)   | <--- Encoder VCC (3.3V or 5V with level shift)
NPG Lite ENC_B (GPIO/Counter) <-- | EN2 (Channel B)   | <--- Encoder GND
                                  +-------------------+
```

---

## 4. Unresolved Engineering Questions for Electronics Team

Before hardware integration can occur, the electronics team must resolve:

1. **Item EQ-1:** Provide the exact pinout diagram and board schematic of the **NPG Lite ESP32-C6**.
2. **Item EQ-2:** Confirm whether the EMG interface outputs conditioned envelope data or high-impedance raw biopotential signals.
3. **Item EQ-3:** Designate the exact ADC-capable GPIO pin on NPG Lite allocated for the **fifth FSR channel**.
4. **Item EQ-4:** Resolve the **GPIO pin budget shortage** (addressing 10 encoder inputs, 10 motor direction/PWM lines, I2C, UART, ADC, and Servo). Confirm whether an I2C PWM expander (PCA9685) or dedicated encoder coprocessor is being integrated.
5. **Item EQ-5:** Measure or provide datasheet stall current for the **N20 geared motors** at operating voltage to confirm L293D thermal viability.
6. **Item EQ-6:** Finalize the **MG90S servo PWM signal routing** (confirming whether it is driven from NPG Lite or ESP32-CAM, and verifying conflict-free pin allocation with camera microSD lines).
7. **Item EQ-7:** Confirm the **18650 battery pack wiring topology** (3S2P vs other), nominal/peak voltage, continuous discharge rating, and BMS cut-off current.
8. **Item EQ-8:** Confirm **encoder supply voltage** and logic level compatibility with ESP32-C6 3.3V inputs.
