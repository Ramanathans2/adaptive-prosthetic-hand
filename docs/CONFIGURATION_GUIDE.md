# Adaptive Prosthetic Hand - Hardware Configuration Guide

**Document Version:** 1.0.0  
**Module ID:** `MOD-02`  
**Header:** `src/config/system_config.h`  
**Source:** `src/config/system_config.c`  
**File to edit for real hardware:** `examples/main_controller/hardware_config.h`, see [HANDOVER_GUIDE.md](HANDOVER_GUIDE.md)  

---

## 1. Architectural Role

The **Hardware Configuration System** provides a single, unified configuration baseline for the Adaptive Prosthetic Hand. It separates confirmed hardware specifications from unconfirmed parameters, ensuring that physical pin changes, sensor voltage adjustments, and mechanical travel limits never require modifying core software algorithms.

All unconfirmed parameters are explicitly marked:  
`TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED`

---

## 2. Configuration Subsystems

### 2.1. Board Identity & Hardware Revision
```c
typedef struct {
    const char *main_board_name;        /* "NPG Lite ESP32-C6" */
    uint32_t main_board_revision;       /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
    const char *vision_board_name;      /* "ESP32-CAM" */
    uint32_t vision_board_revision;     /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
} board_identity_config_t;
```

### 2.2. EMG Interface Mode & Sampling
- `mode`: `EMG_MODE_RAW_DIFFERENTIAL` (default) vs `EMG_MODE_CONDITIONED_ENVELOPE`.
- `sampling_rate_hz`: Default `1000` Hz.
- `adc_resolution_bits`: Default `12` bits.
- `reference_voltage_mv`: Default `3300.0` mV.

### 2.3. ADS1115 I2C Settings & Channel Mappings (4 FSRs)
- `i2c_address`: Default `0x48` (valid range `0x48` to `0x4B`).
- `i2c_clock_speed`: Default `400000` Hz (Fast Mode).
- `gain`: `ADS1115_FSR_4_096V` ($\pm 4.096\text{V}$ range, because the force divider can rise towards 3.3 V).
- Channels: A0=Thumb, A1=Index, A2=Middle, A3=Ring.

### 2.4. Direct ADC (5th FSR - Pinky)
- `resolution_bits`: `12` bits.
- `vref_mv`: `3300.0` mV.
- `sampling_rate_hz`: `200` Hz.

### 2.5. 5-Channel Motors (3x L293D)
- `pwm_frequency_hz`: `20000` Hz (20 kHz ultrasonic for silent actuation).
- `pwm_resolution_bits`: `8` bits (duty cycle 0–255).
- `max_duty_percent`: `95%` (duty ceiling protecting L293D from sustained high thermal load).

### 2.6. 5-Channel Encoders
- `counts_per_revolution`: Counts per motor shaft revolution (placeholder: `12`).
- `gear_ratio`: Gearbox reduction ratio (placeholder: `150.0`).
- `invert_direction`: Invert polarity if motor leads swapped.

### 2.7. MG90S Auxiliary Servo
- `min_angle_deg`: `15.0^\circ` (prevents mechanical binding).
- `max_angle_deg`: `165.0^\circ`.
- `min_pulse_us`: `500` µs.
- `max_pulse_us`: `2500` µs.
- `pwm_frequency_hz`: `50` Hz.

### 2.8. Safety Thresholds
- `max_safe_grip_force_n`: Maximum force before over-grip cutoff (`25.0` N). The lower per-finger `max_safe_force_n` (`20.0` N) wins.
- `motor_stall_current_ma` (`550.0` mA) and `motor_stall_timeout_ms` (`1500` ms): validated but **not used by the control program**, because the hardware has no current sensor. Stalls are detected from the encoder, see [SAFETY.md](../modules/complete_hand/SAFETY.md).
- `battery_low_voltage_cutoff_mv`: Brownout protection (`9600` mV for 3S Li-ion pack).

---

## 3. Configuration Validation Engine

The `system_config_validate()` function evaluates all configuration records before peripheral initialization:
```c
hal_status_t system_config_validate(const system_config_t *config);
```
- Rejects non-positive sampling rates or reference voltages, and NaN/Inf in the EMG reference voltage, the servo angle limits and the safety thresholds (grip force, stall current).
- Rejects EMG sampling rates above `HAL_EMG_MAX_SAMPLING_RATE_HZ` (1 000 000 Hz) with `HAL_ERR_OUT_OF_RANGE`. This is a **software validation limit** that follows from the 1 µs timestamp resolution. It is **not** a confirmed hardware capability or a measured performance guarantee; the rate the NPG Lite EMG interface can actually sustain is unconfirmed (EQ-2). The same limit is enforced by `hal_emg_init()`, the mock driver, `emg_acq_init()` and the EMG pipeline.
- Rejects I2C addresses outside `0x48–0x4B`.
- Rejects motor duty cycles $> 100\%$.
- Rejects inverted servo travel limits (`min_angle >= max_angle`).
- Rejects non-positive safety force and current limits.
