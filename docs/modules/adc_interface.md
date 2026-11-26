# Direct On-Chip ADC Interface Specification

**Module ID:** `MOD-01` (Subsystem C)  
**Header:** `include/hal/hal_adc_direct.h`  
**Mock Header:** `include/mock/mock_adc_direct.h`  

---

## 1. Functional Purpose
Provides on-chip ADC acquisition for the **fifth FSR channel (Pinky finger)** and auxiliary voltage sensing.
Isolates the core algorithm from specific ESP32-C6 ADC attenuation registers and pin assignments.

---

## 2. Core API Functions
- `hal_status_t hal_adc_direct_init(const adc_direct_config_t *config)`: Sets resolution bits and reference voltage.
- `hal_status_t hal_adc_direct_read_raw(uint16_t *out_raw)`: Reads raw 12-bit counts (0–4095).
- `hal_status_t hal_adc_direct_read_voltage_mv(float *out_mv)`: Calculates calibrated voltage in millivolts.
- `hal_status_t hal_adc_direct_deinit(void)`: Releases ADC channel.

---

## 3. Mock Adapter Features
- `mock_adc_direct_set_raw(uint16_t counts)`: Injects raw ADC count.
- `mock_adc_direct_set_voltage_mv(float millivolts)`: Injects analog voltage.
- `mock_adc_direct_simulate_disconnect(bool disconnected)`: Simulates open-circuit pull-down to 0V.

---

## 4. Test Verification
Tested in `tests/test_hal_adc_direct.py`:
- Pinky FSR nominal voltage conversion.
- Open-circuit disconnection simulation.
- Rail-to-rail clamping limits (0 to 3300 mV).
Result: **100% Pass**.
