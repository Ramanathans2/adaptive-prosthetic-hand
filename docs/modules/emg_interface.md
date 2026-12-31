# EMG Subsystem Interface (moved)

The EMG documentation now lives in the self-contained module package:

**→ [modules/emg_processing/README.md](../../modules/emg_processing/README.md)**

Quick reference (checked against [include/hal/hal_emg.h](../../include/hal/hal_emg.h)):

- HAL: `hal_emg_register_driver`, `hal_emg_init(const emg_config_t *)`, `hal_emg_read_sample(emg_sample_t *)`, `hal_emg_get_status`, `hal_emg_set_mode`, `hal_emg_deinit`. **Single channel** (no channel argument).
- `emg_sample_t` = `raw_counts`, `voltage_mv` (filled by the driver), `timestamp_us`, `status`.
- Processing layer (MOD-03): `include/emg/` and `src/emg/` (acquisition, biquad filters, MAV/RMS envelope, quality, pipeline).
- Mock: scenarios RESTING / CONTRACTION / NOISE / INTERRUPTED / SATURATED are deterministic sinusoids in an assumed mV domain (see `include/mock/mock_emg.h`); `mock_emg_inject_sample()` and `mock_emg_skip_samples()` support test-driven input. Timestamps follow the configured sampling rate (maintenance fix, 2026-11-26).

**Verification evidence:** native C tests [modules/emg_processing/tests/test_emg_processing.c](../../modules/emg_processing/tests/test_emg_processing.c) and [tests/test_c_hal_suite.c](../../tests/test_c_hal_suite.c), run by [tools/build_and_test.ps1](../../tools/build_and_test.ps1).
`tests/test_hal_emg.py` is a Python **behavioural model**. It does not execute the C implementation.
