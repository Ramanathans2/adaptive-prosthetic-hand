# ADS1115 4-Channel I2C ADC Interface Specification

**Module ID:** `MOD-01` (Subsystem B)  
**Header:** `include/hal/hal_ads1115.h`  
**Mock Header:** `include/mock/mock_ads1115.h`  

---

## 1. Functional Purpose
Provides communication with the external 16-bit ADS1115 I2C ADC dedicated to reading four fingertip Force Sensing Resistors (FSRs):
- Channel A0: Thumb FSR
- Channel A1: Index FSR
- Channel A2: Middle FSR
- Channel A3: Ring FSR

*Note: The 5th FSR (Pinky) is read via the Direct ADC interface.*

---

## 2. Core API Functions
- `hal_status_t hal_ads1115_init(const ads1115_config_t *config)`: Configures I2C address (default `0x48`), clock speed, gain, and data rate.
- `hal_status_t hal_ads1115_read_channel_raw(uint8_t channel, int16_t *out_raw)`: Reads 16-bit signed conversion counts.
- `hal_status_t hal_ads1115_read_channel_mv(uint8_t channel, float *out_mv)`: Converts raw reading to millivolts.
- `hal_status_t hal_ads1115_get_status(ads1115_status_t *out_status)`: Returns `READY`, `BUSY`, or `ERROR`.
- `hal_status_t hal_ads1115_deinit(void)`: Releases driver.

---

## 3. Mock Adapter Features
- `mock_ads1115_set_channel_mv(uint8_t channel, float millivolts)`: Injects voltage per channel.
- `mock_ads1115_simulate_i2c_nack(bool enable)`: Simulates I2C bus disconnection / NACK error.
- `mock_ads1115_set_status(ads1115_status_t status)`: Simulates ADC conversion delay (`BUSY`).

---

## 4. Test Verification
Tested in `tests/test_hal_ads1115.py`:
- 4-channel independent reads.
- Out-of-range channel rejection (channel $\ge 4$).
- I2C NACK failure handling.
- Busy state handling.
Result: **100% Pass**.
