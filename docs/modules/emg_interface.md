# EMG Subsystem Interface Specification

**Module ID:** `MOD-01` (Subsystem A)  
**Header:** `include/hal/hal_emg.h`  
**Mock Header:** `include/mock/mock_emg.h`  

---

## 1. Functional Purpose
Provides an abstract acquisition channel for myoelectric biopotential signals from the forearm.
Supports both **Raw Differential Biopotential Mode** (high sample rate, digital filtering required) and **Conditioned Analog Envelope Mode** (pre-filtered voltage output).

---

## 2. Core API Functions
- `hal_status_t hal_emg_init(const emg_config_t *config)`: Configures sample rate, bit resolution, and mode.
- `hal_status_t hal_emg_read_sample(emg_sample_t *out_sample)`: Returns raw count, millivolts, status, and microsecond timestamp.
- `hal_status_t hal_emg_get_status(emg_status_t *out_status)`: Checks lead-off, rail saturation, or error.
- `hal_status_t hal_emg_set_mode(emg_mode_t mode)`: Switches between raw and envelope modes.
- `hal_status_t hal_emg_deinit(void)`: Releases acquisition channel.

---

## 3. Mock Adapter Scenarios
The mock implementation (`mock_emg.c`) generates deterministic synthetic signals:
- `MOCK_EMG_SCENARIO_RESTING`: Normal low-amplitude baseline noise ($\pm 15\text{ mV}$).
- `MOCK_EMG_SCENARIO_CONTRACTION`: High-amplitude muscle activation burst ($\pm 450\text{ mV}$).
- `MOCK_EMG_SCENARIO_NOISE`: Superimposed 50 Hz powerline mains hum ($\pm 800\text{ mV}$).
- `MOCK_EMG_SCENARIO_INTERRUPTED`: Simulated electrode lead-off ($0\text{ V}$, `EMG_STATUS_DISCONNECTED`).
- `MOCK_EMG_SCENARIO_SATURATED`: Rail saturation ($3300\text{ mV}$, `EMG_STATUS_NOISE_SATURATED`).

---

## 4. Test Verification
Tested in `tests/test_hal_emg.py`:
- Nominal resting baseline verification.
- Isometric contraction peak detection.
- Lead-off disconnect detection.
- Custom single-sample injection.
Result: **100% Pass**.
