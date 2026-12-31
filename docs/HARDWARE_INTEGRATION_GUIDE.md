# Adaptive Prosthetic Hand - Hardware Integration & Diagnostic Guide

**Target Audience:** Electronics and Circuit Design Team  
**Document Version:** 1.2.0  
**Date:** 2026-11-25  
**Primary Reference:** `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx`  

---

## 1. Overview & Electronics Team Responsibility Boundary

This manual provides the electronics team with bench-test instructions, diagnostic firmware documentation, and electrical verification steps for the physical assembly of the **Adaptive Prosthetic Hand**.

### Critical Boundary Notice
- The software repository is completely decoupled from physical circuits through abstract HAL interfaces.
- The electronics team is responsible for:
  1. Confirming PCB schematics, board revisions, and wiring polarity.
  2. Measuring buck converter voltages **under load** before connecting logic boards.
  3. Filling out `hardware_config.h` in their copy of the `main_controller` example ([HANDOVER_GUIDE.md](HANDOVER_GUIDE.md)).
  4. Flashing diagnostic firmware and executing physical bench validation.
  5. Recording physical test results. The software team does not claim physical validation.

---

## 2. Power Architecture & Electrical Verification Checklist

### 2.1. Pre-Power Bench Multimeter Verification
Before connecting the NPG Lite, ESP32-CAM, ADS1115, or L293D ICs:
1. **Battery Pack Inspection:**
   - Measure raw battery pack terminal voltage. Do not assume the pack is exactly 12.0V.
   - For a 3S2P Li-ion pack: fully charged is ~12.6V, nominal is ~11.1V, discharged cutoff is ~9.0V–9.6V.
   - Verify that an inline fuse (minimum rating matching motor stall budget) and power switch are installed.
2. **Buck Converter Rail Measurements Under Load:**
   - **5.0V Rail:** Measure output of Buck Converter #1 with a multimeter. Ensure it supplies $5.0\text{V} \pm 0.1\text{V}$. Verify current capacity covers camera current spikes (~500 mA) and servo surges (~1.0A).
   - **3.3V Rail:** Measure output of Buck Converter #2 with a multimeter. Ensure it supplies $3.3\text{V} \pm 0.05\text{V}$. Never back-feed 5V into a 3.3V pin or into the ADS1115 VDD.
3. **Grounding:**
   - Ensure a single common ground reference connects all boards, buck converters, and sensors.
   - High-current motor return paths on L293D (Pins 4, 5, 12, 13) should be routed back to the battery ground return separately from sensitive analog EMG/ADC signal grounds.

---

## 3. Hardware Interconnection & Diagnostic Suite

### 3.1. Diagnostic Test Matrix

The sketches and upload steps are in [diagnostics/README.md](../diagnostics/README.md). The motor and encoder sketches test one finger at a time.

| Diagnostic Firmware | Target Hardware | Target Board | Required Circuit Conditions |
| :--- | :--- | :--- | :--- |
| `diag_emg_benchmark` | 6 Electrodes + 1 Ref | NPG Lite ESP32-C6 | EMG electrodes attached to forearm or signal generator; 3.3V logic. |
| `diag_fsr_5channel` | 5x FSRs + 5x 10k dividers | NPG Lite ESP32-C6 | ADS1115 on I2C (A0–A3) + 5th FSR on direct NPG Lite ADC pin. |
| `diag_motor_directional`| 3x L293D + 5x N20 Motors | NPG Lite ESP32-C6 | 12V motor supply (Pin 8), 5V logic supply (Pin 16); current-limited bench supply. |
| `diag_encoder_tracking` | 5x Encoders (10 signals) | NPG Lite ESP32-C6 | Encoder VCC powered at verified voltage (3.3V or level-shifted); EN1/EN2 connected. |
| `diag_servo_sweep` | MG90S 5V Servo | NPG Lite ESP32-C6 | 5V power from buck converter (NEVER powered from GPIO); PWM signal connected. |
| `diag_camera_capture` | OV2640 Sensor Module | ESP32-CAM | 5V regulated power to ESP32-CAM; camera ribbon cable securely seated. |
| `diag_interboard_comm` | UART Serial Bus | Both Boards | Crossed TX-RX link (TX $\rightarrow$ RX, RX $\rightarrow$ TX) + Common Ground. |
| `diag_emergency_stop` | Safety Interlock / E-Stop | NPG Lite ESP32-C6 | Physical E-stop switch / pull-up logic pin. |

---

## 4. Subsystem Bench Test Procedures

### 4.1. EMG Benchmark (`diag_emg_benchmark`)
- **Objective:** Verify analog sampling from NPG Lite EMG interface and test noise floor.
- **Procedure:**
  1. Open serial monitor at 115200 baud.
  2. Leave electrodes disconnected: confirm baseline ADC noise reads steady resting counts.
  3. Attach reference electrode to boney area (elbow/wrist) and active electrodes to forearm.
  4. Perform isometric muscle contraction: confirm envelope increases by $\ge 3\times$ baseline.

### 4.2. 5-Channel FSR Benchmark (`diag_fsr_5channel`)
- **Objective:** Verify hybrid FSR acquisition (4 channels on ADS1115 + 1 channel on direct ADC).
- **Wiring Verification:**
  - `3.3V` $\rightarrow$ FSR $\rightarrow$ Signal Node $\rightarrow$ `10 kΩ` $\rightarrow$ `GND`.
  - Channels A0–A3 on ADS1115: Thumb, Index, Middle, Ring.
  - Channel 5 on NPG Lite ADC: Pinky.
- **Expected Output:**
  ```text
  [FSR-DIAG] ADS1115(0x48) Online | A0(Thumb): 120mV | A1(Index): 1400mV | A2(Mid): 110mV | A3(Ring): 95mV | ADC(Pinky): 130mV
  ```

### 4.3. Motor Direction & PWM Step Test (`diag_motor_directional`)
- **CAUTION (L293D Thermal Warning):** The L293D is rated for ~600 mA continuous per channel. N20 motor stall currents can exceed 1.0A. Always use a current-limited DC bench supply during initial testing!
- **Wiring Check:**
  - 3x L293D ICs:
    - IC 1: Channel 1 (Thumb), Channel 2 (Index)
    - IC 2: Channel 3 (Middle), Channel 4 (Ring)
    - IC 3: Channel 5 (Pinky), Channel 6 (UNUSED - Tie inputs 3A, 4A to GND and 3,4EN to GND).
- **Procedure:** Runs sequential Forward (2s) $\rightarrow$ Brake (1s) $\rightarrow$ Reverse (2s) $\rightarrow$ Coast for each finger.

### 4.4. Closed-Loop Encoder Tracking (`diag_encoder_tracking`)
- **Objective:** Verify 10 encoder lines (`EN1`, `EN2` across 5 motors).
- **Note:** Confirm encoder supply voltage before connecting to ESP32-C6. If encoder VCC is 5V, ensure outputs do not exceed 3.3V!
- **Procedure:** Manually rotate finger joint or run motor at low PWM. Confirm forward rotation increments ticks, reverse rotation decrements ticks.

### 4.5. Servo Integration Benchmark (`diag_servo_sweep`)
- **Objective:** Verify MG90S angle travel limits without mechanical binding.
- **CAUTION:** Do not assume 0–180° full travel is mechanically safe on the prosthetic hand. Calibrate safe limits in `hardware_config.h` (e.g. 15°–165°).

### 4.6. Inter-Board Communication Diagnostic (`diag_interboard_comm`)
- **Objective:** Validate UART link between ESP32-CAM and NPG Lite.
- **Procedure:**
  - Connect NPG Lite TX (provisional GPIO16) to ESP32-CAM RX (U0R).
  - Connect NPG Lite RX (provisional GPIO17) to ESP32-CAM TX (U0T).
  - Run ping-pong test over 1,000 packets. Acceptance criterion: 0% packet loss and 0 CRC errors.

---

## 5. Troubleshooting & Critical Pitfalls

| Symptom | Probable Cause | Corrective Action |
| :--- | :--- | :--- |
| L293D gets hot during motor test | Motor mechanical binding or stall current exceeds 600 mA | Immediately cut power; inspect finger gearbox; verify current limit. |
| ADS1115 not responding on I2C | Missing pull-up resistors or wrong address | Verify 4.7k pull-ups on SDA/SCL; verify ADDR pin is connected to GND (address 0x48). |
| Pinky FSR reads constant 0 or 4095 | NPG Lite ADC pin incorrect or floating | Verify selected pin is ADC-capable and configured in `hardware_config.h`. |
| ESP32-CAM brownout / reboot loop | 5V rail voltage drop during camera burst | Ensure 5V buck converter can supply $\ge 1.5\text{A}$ peak and add $470\mu\text{F}$ capacitor across 5V rail. |
| Encoders miss counts or count backwards | Phase A and Phase B swapped | Swap `EN1` and `EN2` assignments in `hardware_config.h`. |
| MicroSD init fails on ESP32-CAM | Servo pin placed on active SD card data line | Disconnect servo signal and confirm microSD mode (1-bit vs 4-bit). |
