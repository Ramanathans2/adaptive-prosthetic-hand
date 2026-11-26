# 5-Channel Quadrature Encoder Interface Specification

**Module ID:** `MOD-01` (Subsystem E)  
**Header:** `include/hal/hal_encoder.h`  
**Mock Header:** `include/mock/mock_encoder.h`  

---

## 1. Functional Purpose
Abstracts position and speed feedback from five N20 encoder motors.
Supports 10 digital lines (`EN1` and `EN2` per motor) with quadrature phase tracking, direction detection, and velocity calculation.

---

## 2. Core API Functions
- `hal_status_t hal_encoder_init(uint8_t channel, const encoder_config_t *config)`: Configures CPR and gear ratio.
- `hal_status_t hal_encoder_get_state(uint8_t channel, encoder_state_t *out_state)`: Returns total ticks, direction, velocity, and channel states.
- `hal_status_t hal_encoder_get_ticks(uint8_t channel, int32_t *out_ticks)`: Direct position readout.
- `hal_status_t hal_encoder_get_velocity(uint8_t channel, float *out_velocity)`: Velocity in ticks/sec.
- `hal_status_t hal_encoder_reset_count(uint8_t channel)`: Zeroes position counter.
- `hal_status_t hal_encoder_reset_all(void)`: Zeroes all 5 encoders.

---

## 3. Mock Adapter Features
- `mock_encoder_set_ticks(uint8_t channel, int32_t ticks)`: Injects ticks.
- `mock_encoder_add_ticks(uint8_t channel, int32_t delta)`: Simulates movement step.
- `mock_encoder_link_to_mock_motor(bool link)`: Couples encoder counting directly to virtual motor velocity.

---

## 4. Test Verification
Tested in `tests/test_hal_encoder.py`:
- Bi-directional tick accumulation.
- Direction detection (FORWARD / REVERSE / STOPPED).
- Individual and global encoder reset.
- Out-of-range channel rejection.
Result: **100% Pass**.
