# EMG Processing Module (MOD-03): Acquisition and Digital Signal Processing

**Read from top to bottom.** This page goes from purpose, through theory, hardware, code and a hardware-free demonstration, to the steps for moving onto the real NPG Lite. Companion files:

| File | Contents |
|---|---|
| [THEORY.md](THEORY.md) | What EMG is, electrodes, noise, sampling/aliasing, MAV vs RMS |
| [SIGNAL_PROCESSING.md](SIGNAL_PROCESSING.md) | Exact algorithms: equations, parameters, limits, quality flags |
| [HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md) | Known/unknown hardware facts, driver interface, electrical safety |
| [CIRCUIT_DESIGN.md](CIRCUIT_DESIGN.md) | Circuit questions and measurements requested (no schematic, deliberately) |
| [DEPENDENCIES.md](DEPENDENCIES.md) | Tools, versions, exact build commands |
| [MUSCLE_CONTROL.md](MUSCLE_CONTROL.md) | **How a contraction becomes a hand command:** calibration, thresholds, commands, limits |
| [simulation/](simulation/) | Synthetic generator, demo program, plot script |
| [tests/](tests/) | Native C tests (311 checks; run one group with e.g. `test_emg_processing.exe H`) |
| [examples/](examples/) | Minimal usage example |
| [expected_output/](expected_output/) | Output captured from actual runs |
| [images/](images/) | Plots generated from the captured output |

**Scope of this stage:** acquisition, filtering, rectification, envelope, signal quality, synthetic demonstrations. **Added later, outside this package:** calibration, activation detection and the hand commands ([MUSCLE_CONTROL.md](MUSCLE_CONTROL.md)), and the real driver [esp32_adc.c](../../src/drivers/esp32_adc.c). **Not included:** gesture classification.

---

## 1. Module Overview

| Item | Description |
|---|---|
| **Name / ID** | EMG Processing, MOD-03 (uses the MOD-01 EMG HAL) |
| **Purpose** | Turn raw EMG samples into a validated, filtered amplitude envelope that later stages can use to detect the user's intent |
| **Role in the hand** | The user-command input. Followed by calibration and activation detection (MOD-04), then finger control |
| **Inputs** | `emg_sample_t` from `hal_emg_read_sample()`: `raw_counts`, `voltage_mv`, `timestamp_us`, `status` |
| **Outputs** | Per sample: validation flags, quality flags, filtered value, rectified value, MAV, RMS, envelope; acquisition statistics |
| **Depends on** | `hal_emg.h` + one registered driver (mock today; ESP-IDF driver later); C99 `<math.h>` |
| **Status** | Implemented and tested **in software with synthetic data**. Not calibrated for, or tested on, real EMG hardware (§11) |

```mermaid
flowchart LR
    DRV["EMG driver<br/>mock (now) / ESP-IDF (later)"] --> HAL["hal_emg_read_sample()"]
    HAL --> ACQ["Acquisition<br/>validate, index, timestamps,<br/>ring buffer"]
    ACQ --> QUAL["Signal quality"]
    ACQ --> PIPE["Pipeline: HP → notch → LP<br/>→ rectify → MAV/RMS"]
    PIPE --> ENV["Envelope + MAV/RMS features"]
    ENV -.-> NEXT["(later) calibration,<br/>activation detection"]
```
*Figure 1: Module data flow. The dashed box is out of scope for this stage.*

---

## 2. Theory and Working Principle

Full text: **[THEORY.md](THEORY.md)**. In short:
- sEMG is a noise-like, zero-mean signal. **Its amplitude carries the information.**
- Remove DC and motion (high-pass), mains (notch, if needed) and broadband noise (low-pass). Then estimate the amplitude with a moving window:

$$\mathrm{MAV} = \frac{1}{N}\sum |x_i| \qquad \mathrm{RMS} = \sqrt{\frac{1}{N}\sum x_i^2}$$

- **Aliasing must be prevented in analog hardware.** Digital filters cannot undo it.

---

## 3. Hardware Requirements

| Component | Qty | Role | Tag |
|---|---|---|---|
| NPG Lite ESP32-C6 (with EMG interface) | 1 | electrode inputs, amplification, ADC, processing | CONFIRMED as the platform; EMG internals **TODO** |
| Surface electrodes | 6 + 1 reference | pick up the muscle signal | REPORTED connected; configuration **TODO** |

Everything else (output type, channel count, range, ADC, sampling rate, analog filtering) is **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED**. The list E-1 … E-10 is in [HARDWARE_CONNECTIONS.md §2](HARDWARE_CONNECTIONS.md).

---

## 4. Circuit Design and Hardware Connections

There is no schematic, because the front-end internals are unknown. See [CIRCUIT_DESIGN.md](CIRCUIT_DESIGN.md) for the questions and the bench measurements requested.

- **Channel limit:** the HAL reads **one** channel. Six electrodes plus a reference do **not** imply six channels. `emg_acq_init()` rejects `channel_count > 1` with `HAL_ERR_NOT_SUPPORTED`. A multi-channel HAL extension needs a separate proposal and approval.
- **Safety:** battery power only while electrodes are on a person (isolation TODO). Never connect battery, motor or GPIO voltages to EMG inputs. Keep motor wiring separate ([HARDWARE_CONNECTIONS.md §5](HARDWARE_CONNECTIONS.md)).

---

## 5. Required Software and Libraries

| Dependency | Version | Purpose | Installation | Required |
|---|---|---|---|---|
| C99 standard library | – | `math.h`, `string.h` | bundled | yes |
| Python | 3.14.3 | hosts Zig; plots | python.org | yes |
| Zig (`ziglang`) | 0.17.1 | native C compiler | `python -m pip install ziglang==0.17.1` | yes |
| Windows PowerShell | 5.1 | verification script | built in | yes |
| Arduino ESP32 core | 3.3.12 | ESP32 object compilation | Boards Manager | optional |

Details and exact commands: [DEPENDENCIES.md](DEPENDENCIES.md).

---

## 6. Source Code Explanation

### 6.1 Files (authoritative code lives in `src/emg/`)

| Header | Source | Purpose |
|---|---|---|
| [src/emg/emg_acquisition.h](../../src/emg/emg_acquisition.h) | [src/emg/emg_acquisition.c](../../src/emg/emg_acquisition.c) | HAL-based acquisition, validation, ring buffer |
| [src/emg/emg_biquad.h](../../src/emg/emg_biquad.h) | [src/emg/emg_biquad.c](../../src/emg/emg_biquad.c) | RBJ biquad design + DF2T filtering |
| [src/emg/emg_envelope.h](../../src/emg/emg_envelope.h) | [src/emg/emg_envelope.c](../../src/emg/emg_envelope.c) | Rectification, MAV/RMS window |
| [src/emg/emg_quality.h](../../src/emg/emg_quality.h) | [src/emg/emg_quality.c](../../src/emg/emg_quality.c) | Signal-quality flags |
| [src/emg/emg_pipeline.h](../../src/emg/emg_pipeline.h) | [src/emg/emg_pipeline.c](../../src/emg/emg_pipeline.c) | Per-channel processing pipeline |
| [src/hal/hal_emg.h](../../src/hal/hal_emg.h) | [src/hal/hal_emg.c](../../src/hal/hal_emg.c) | Phase 1 HAL (unchanged) |
| [src/mock/mock_emg.h](../../src/mock/mock_emg.h) | [src/mock/mock_emg.c](../../src/mock/mock_emg.c) | Mock driver (timestamp fix, §6.4) |

### 6.2 Public functions

| Function | Purpose | Key errors |
|---|---|---|
| `emg_acq_init(acq, cfg)` | validate config, call `hal_emg_init()` | `INVALID_ARG` (NULL, buffer, rate 0, bits, tolerance, `resync_samples` < 2), `NOT_SUPPORTED` (channels > 1), `OUT_OF_RANGE` (rate > 1 MHz), `ALREADY_INIT` |
| `emg_acq_poll(acq, max, &n)` | read ≤ max samples via `hal_emg_read_sample()`, validate, store | HAL error propagated, `NOT_INITIALIZED` |
| `emg_acq_pop(acq, &rec)` | oldest record | `HAL_ERR_TIMEOUT` when empty |
| `emg_acq_available`, `emg_acq_get_stats`, `emg_acq_record_is_usable` | buffer level, statistics, usability test | – |
| `emg_acq_deinit(acq)` | `hal_emg_deinit()`, clear instance | `NOT_INITIALIZED` on second call |
| `emg_biquad_design(type, fs, f0, q, &c, &warn)` | RBJ coefficients + validation; warnings near Nyquist and at low frequency | `OUT_OF_RANGE` (f0 ≥ fs/2, Q, unstable), `INVALID_ARG` |
| `emg_biquad_design_ex(type, fs, f0, q, low_frac, &c, &warn)` | as above with a configurable low-frequency warning threshold (0 disables it) | `INVALID_ARG` for a fraction outside [0, 0.5) |
| `emg_biquad_init / _process / _reset / _prime / _magnitude` | load, filter one sample, zero state, steady-state start, analytic \|H\| | – |
| `emg_biquad_coeffs_are_stable(c)` | finite + poles inside unit circle | – |
| `emg_rectify(x)` | \|x\| | – |
| `emg_window_init / _push / _mav / _rms / _is_full / _reset / _resync` | moving MAV/RMS with caller storage | `INVALID_ARG` for NaN/Inf push |
| `emg_quality_init / _update / _reset` | per-sample quality flags | `INVALID_ARG` (bad thresholds) |
| `emg_pipeline_init(p, cfg)` | validate mode/filters/window, init every channel | see [SIGNAL_PROCESSING.md §6](SIGNAL_PROCESSING.md) |
| `emg_pipeline_process(p, ch, x, usable, &out)` | one sample of one channel | `INVALID_ARG` (channel), `NOT_INITIALIZED` |
| `emg_pipeline_reset_channel`, `emg_pipeline_deinit` | reset one channel; mark uninitialised | – |

### 6.3 Execution flow

```mermaid
sequenceDiagram
    participant App
    participant Acq as emg_acq
    participant HAL as hal_emg
    participant Drv as driver (mock)
    participant Pipe as emg_pipeline
    App->>HAL: hal_emg_register_driver(mock)
    App->>Acq: emg_acq_init(cfg)
    Acq->>HAL: hal_emg_init()
    App->>Pipe: emg_pipeline_init(cfg)
    loop every control period
        App->>Acq: emg_acq_poll(n)
        Acq->>HAL: hal_emg_read_sample() x n
        HAL->>Drv: read_sample()
        App->>Acq: emg_acq_pop(rec)
        App->>Pipe: emg_pipeline_process(ch, rec.voltage_mv, usable)
    end
    App->>Pipe: emg_pipeline_deinit()
    App->>Acq: emg_acq_deinit()
    Acq->>HAL: hal_emg_deinit()
```
*Figure 2: Initialisation, operation and shutdown.*

### 6.4 Phase 1 infrastructure maintenance fix: mock timestamps

**Defect:** `src/mock/mock_emg.c` stamped every sample `index × 1000 µs`, ignoring `sampling_rate_hz`, so timestamps were wrong at any rate except 1 kHz. Injected samples reused the current index without advancing it, so consecutive injections produced **duplicate timestamps**.

**Fix:**
- Every read, generated or injected, now has `timestamp_us = index × 1 000 000 / sampling_rate_hz`. This is integer arithmetic, so there is no drift even at 333 Hz.
- Every read advances the index by exactly one.
- `init` rejects 0 Hz.
- A test-only control, `mock_emg_skip_samples(n)`, simulates lost samples.
- The HAL API is unchanged.

**Regression evidence:** test group A covers 1000, 500, 250 and 333 Hz, consecutive samples, injected samples, skipping, reset and re-initialisation. Group G covers the end-to-end gaps. **Against the old mock, 15 checks fail**; with the fix, all of them pass.

### 6.5 Source-audit corrections (2026-11-26)

An independent audit found five defects. Each was reproduced first: a pre-fix probe ran 12 behavioural checks and all 12 failed. Each was then fixed and is guarded by test group H (134 checks after the follow-up review). Every init, poll, pop and stats call in group H is asserted, and outputs are pre-filled with sentinel values, so no assertion can pass on leftover state. A deliberately broken `emg_acq_init` makes every D-B scenario fail explicitly.

| ID | Defect | Correction |
|---|---|---|
| D-A | A finite but extreme input (e.g. `FLT_MAX`) overflowed the float filter state. The channel then output NaN forever while still reporting `valid = true`, and the envelope froze at a stale value | Every stage output, filter state and MAV/RMS is checked for finiteness. On a fault the channel is reset, `numeric_faults` increments, and the output is all-zero with `valid = false` and `numeric_fault = true`. The next usable sample restarts the channel. Other channels are unaffected |
| D-B | After any backward timestamp jump (timer restart or wrap), every later sample was flagged out-of-order: a permanent lock-out | Controlled re-synchronisation after `resync_samples` (2–255) consecutive, consistently spaced backward samples (flag `EMG_ACQ_FLAG_RESYNC`, `stats.timestamp_resyncs`). **Known limitation:** a replayed block of old samples is indistinguishable from a restart (documented and pinned by a test, not fixed). See [SIGNAL_PROCESSING.md §5.1](SIGNAL_PROCESSING.md) |
| D-C | The mock's 32-bit sample index wrapped after 2³² samples, making timestamps jump back to 0 | 64-bit index; overflow-safe conversion `q·10⁶ + ⌊r·10⁶/fs⌋`. Saturates at `UINT64_MAX` beyond about 5.8·10⁵ years; after that, repeated timestamps are rejected as `DUPLICATE_TS` (tested) |
| D-D | Rates above 1 MHz were accepted, although µs timestamps cannot resolve them | `HAL_EMG_MAX_SAMPLING_RATE_HZ = 1 000 000`, enforced with `OUT_OF_RANGE` in `hal_emg_init()` (before the driver is called), the mock, `emg_acq_init`, the pipeline and `system_config_validate`. 0 Hz remains `INVALID_ARG` in the mock and in acquisition. A software limit, not a hardware capability |
| D-E | Very low cutoffs were accepted silently although float coefficients destroy their response | `EMG_BIQUAD_WARN_LOW_FREQUENCY` when f0 < 0.001·fs (configurable via `emg_biquad_design_ex`). It is a warning, not an error, and coefficients are never changed. See [SIGNAL_PROCESSING.md §2.6](SIGNAL_PROCESSING.md) |

**Configuration change for callers:** `emg_acq_config_t.resync_samples` must now be set (e.g. 3). There is deliberately no silent default: 0 and 1 are rejected.

---

## 7. Synthetic Input and Software Demonstration

All inputs are **SYNTHETIC, in arbitrary units (a.u.)**, produced by [simulation/emg_synth.c](simulation/emg_synth.c). The generator is deterministic: xorshift32 with a fixed seed, plus Box–Muller. Samples flow through the **real** path:
`emg_synth` → `mock_emg_inject_sample()` → `hal_emg_read_sample()` → `emg_acq` → `emg_quality` → `emg_pipeline`.

| Record | Content (a.u.) | Purpose |
|---|---|---|
| R (1 s) | DC 500 + Gaussian noise sd 2 | resting baseline |
| A (3 s) | R + bursts (0.8–1.4 s sd 40; 2.0–2.6 s sd 80, 50 ms raised-cosine ramps) + 50 Hz sine 30 + 1 Hz motion 20 + HF noise sd 1 | bursts of different strength; interference |
| F (3 s) | like A, but range clipped to 380–620 a.u. and mapped onto counts 0–4095; gaps of 10 and 3 samples | ADC saturation and missing samples |

The generator also supports 60 Hz interference, any number of bursts and any gap list. Demo filter settings: HP 20 Hz, notch 50 Hz Q 10, LP 350 Hz, 100-sample RMS/MAV window. **These are demo choices, not hardware decisions.**

Run everything:
```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1
```
Run the demo only: see [DEPENDENCIES.md §3](DEPENDENCIES.md).

**Boundary and invalid cases covered by the tests:**
- f0 = Nyquist; Q of 0.05 or 101; NaN/Inf parameters.
- The 450 Hz @ 1 kHz case.
- Window lengths 0 and 65536.
- 12-bit counts −1 and 4096, plus the signed range.
- Duplicate, out-of-order and early timestamps.
- Buffer wrap-around.
- `channel_count` 0, 2 and 6.
- The preconditioned mode with filter settings.
- NaN in the window and pipeline.
- 20 repeated init/shutdown cycles.

---

## 8. Expected Output

Captured from actual runs ([expected_output/emg_demo.txt](expected_output/emg_demo.txt)). The verification script **fails** if a re-run differs, for the text and both CSV files.

```text
[1] Resting signal (record R: DC 500 + noise sd 2, 1 s)
  raw mean 500.07  raw sd 2.016 | filtered mean -0.0126  filtered sd 1.624 | RMS envelope (0.5-1.0 s) 1.627
```
```text
[3] Noisy signal before and after filtering (rest segment 0.2-0.7 s, 25 periods of 50 Hz)
  50 Hz component amplitude: raw 30.495 -> filtered 0.172
  1 Hz motion artefact (0-3 s, 3 periods): raw 18.710 -> filtered 0.048
  raw mean (DC) 498.39 -> filtered mean 0.0059
```
```text
[6] MAV vs RMS (window means)
  segment            MAV       RMS      MAV/RMS   (Gaussian theory sqrt(2/pi) = 0.798)
  rest                 1.342     1.683     0.797
  burst1              25.284    31.211     0.810
  burst2              51.859    65.523     0.791
```
```text
[7] Fault injection (record F: input clipped to 380..620 a.u., gaps of 10 and 3 samples)
  acquisition: read 2987, valid 2987, gaps 2, missing estimated 13, duplicates 0, out-of-order 0
  quality: clipped 82, missing events 2, timestamp faults 0, non-finite 0, flat-line samples 0
```

What these show:
- The 50 Hz component falls by about 45 dB.
- The DC offset of 500 is removed.
- MAV/RMS ≈ √(2/π) for Gaussian-like bursts.
- Exactly the 13 configured missing samples are detected.
- Clipped samples are flagged.

The burst envelope (§5 of the demo output) rises from about 1.6 (rest) to about 30 (burst 1) and about 65 (burst 2).

| Plot (generated from the captured CSV by `plot_emg.py`) | Shows |
|---|---|
| ![resting](images/emg_demo_resting.svg) | Demo 1: resting raw vs filtered |
| ![filtering](images/emg_demo_filtering.svg) | Demos 2+3: bursts and interference, before and after filtering |
| ![envelope](images/emg_demo_envelope.svg) | Demos 4+5: rectified signal and RMS envelope |
| ![mav vs rms](images/emg_demo_mav_vs_rms.svg) | Demo 6: MAV vs RMS |

*Every plot is labelled SYNTHETIC, a.u., fs = 1000 Hz, with the filter settings.*

**Test summary:** `CHECKS: 311  PASSED: 311  FAILED: 0`

---

## 9. Hardware Integration Procedure

| Stage | State |
|---|---|
| Software implementation | ✅ done (§6) |
| Native software testing | ✅ done (tests, demos) |
| Target compilation | ✅ `src/emg/*.c` compile as objects for ESP32-C6 and ESP32-CAM with `-Werror`. The [complete firmware](../complete_hand/README.md) links; it has run only in an emulator |
| Physical hardware testing | ⬜ not started, blocked by E-1 … E-10 |

Steps, once the blockers are resolved:
1. The electronics team answers E-1 … E-10 and runs the measurements in [CIRCUIT_DESIGN.md §2](CIRCUIT_DESIGN.md).
2. Choose the mode (RAW / PRECONDITIONED), sampling rate, filter band (respecting the Nyquist rule), and whether a notch is needed. Record them in the configuration.
3. The driver is written: [esp32_adc.c](../../src/drivers/esp32_adc.c) (timer sampling into a queue, not ADC DMA). Compare it with the requirements in [HARDWARE_CONNECTIONS.md §4](HARDWARE_CONNECTIONS.md). The only application change is the driver registration.
4. Enter the EMG pin in `hardware_config.h` and upload `main_controller` ([handover guide](../../docs/HANDOVER_GUIDE.md)).
5. Diagnostics:
   - Log `emg_acq_stats_t` once per second. Gaps, overruns and early samples must stay at 0 at the target rate.
   - Measure the CPU time of `emg_pipeline_process()` per sample; the ESP32-C6 has **no FPU**.
6. Bench checks, with the electronics **battery-powered**:
   - Rest: the envelope is stable and low.
   - Contraction: the envelope rises clearly.
   - Electrodes removed: observe the quality flags, without assuming lead-off detection.
   - Mains: compare the residual with the notch on and off.
7. Hardware verification checklist (fill in after testing):
   - [ ] sustained sampling rate verified (no gaps for 10 min)
   - [ ] signal range verified (no clipping at maximum contraction)
   - [ ] rest vs contraction envelope separation recorded
   - [ ] mains residual measured; notch decision recorded
   - [ ] per-sample CPU time on ESP32-C6 measured
   - [ ] isolation and safety procedure confirmed

---

## 10. Troubleshooting

| Symptom | Probable cause | Corrective step |
|---|---|---|
| `emg_acq_init` → `HAL_ERR_NOT_SUPPORTED` | `channel_count > 1` | The HAL reads one channel; use 1 |
| `emg_acq_init` → `HAL_ERR_ALREADY_INIT` | instance not zero-initialised, or initialised twice | `emg_acq_t acq = {0};` and call `emg_acq_deinit` before re-init |
| `emg_pipeline_init` → `HAL_ERR_OUT_OF_RANGE` | a frequency ≥ fs/2, or ≥ 0.4·fs without `accept_near_nyquist` | Lower the cutoff or raise fs; check `design_warnings` |
| `emg_pipeline_init` → `HAL_ERR_INVALID_ARG` in PRECONDITIONED mode | filter or window fields set | Clear them; preconditioned input is passed through unchanged |
| Many `GAP_BEFORE` / `missing_estimated` | driver queue overflow or slow polling | Poll more often; enlarge the driver queue |
| `DUPLICATE_TS` / `OUT_OF_ORDER_TS` | driver timestamping fault | Fix the driver; take the timestamp at conversion time |
| Envelope never drops after a burst | window too long | Shorten `window_len` (latency ≈ N/2 samples) |
| Large start-up spike | priming disabled with a large DC offset | `prime_on_first_sample = true` |
| Strong 50/60 Hz residue | notch off, wrong frequency, or harmonics | Enable the notch at the measured mains frequency; investigate the analog front-end |
| `emg_acq_init` → `HAL_ERR_INVALID_ARG` after upgrading | `resync_samples` not set (0 or 1) | Set it explicitly, e.g. 3 |
| `emg_acq_init` / pipeline → `HAL_ERR_OUT_OF_RANGE` | sampling rate > 1 MHz (µs timestamps cannot resolve it) | Use ≤ `HAL_EMG_MAX_SAMPLING_RATE_HZ` |
| Output `numeric_fault = true`, `numeric_faults` rising | input so large that float arithmetic overflows (driver or scaling bug) | Check the driver's `voltage_mv` conversion; the channel recovers automatically on the next usable sample |
| `timestamp_resyncs` > 0 | the driver's timestamps jumped backwards (restart or wrap), **or** the driver replayed an old block of samples | Expected after a driver restart; otherwise investigate the driver timer and buffering |
| A gap with missing samples right after a resync, though no data was lost | **known limitation:** a replayed old block was taken as a restart, so the timeline was re-anchored in the past ([SIGNAL_PROCESSING.md §5.1](SIGNAL_PROCESSING.md)) | Treat gap and missing statistics near a resync with caution. Fix the driver so it never re-delivers samples. A driver restart signal is the planned remedy (needs its own design review) |
| `design_warnings` has `EMG_BIQUAD_WARN_LOW_FREQUENCY` | f0 < 0.001·fs: float coefficients distort the response | Raise f0, lower fs, or redesign that stage in double precision |
| Demo output differs from `expected_output/` | behaviour changed | Review the diff; if intended, `-UpdateExpected` |

---

## 11. Verification Checklist

| Status | State | Evidence (command: `tools/build_and_test.ps1`) |
|---|---|---|
| **IMPLEMENTED** | ✅ acquisition, biquad, envelope, quality, pipeline / ⬜ real ESP-IDF driver | `src/emg/*.c` |
| **COMPILED** | ✅ | Native Zig `-Werror`; ESP32-C6 + ESP32-CAM objects `-Werror` (script step 5). No firmware link |
| **SOFTWARE TESTED** | ✅ | `test_emg_processing`: 311/311 checks, including mock timestamp regressions (group A) and audit regressions D-A … D-E with review follow-ups (group H, 134 checks; each group also passes when run alone) |
| **MOCK TESTED** | ✅ | `emg_demo` and `basic_emg_usage` outputs and CSVs identical to `expected_output/` |
| **SIMULATION TESTED** | 🟨 PARTIAL | Deterministic synthetic signals through the real chain. No physiological EMG model and no closed-loop simulation |
| **HARDWARE INTEGRATION PREPARED** | 🟨 PARTIAL | Driver contract and integration steps documented. 🚫 Blocked by E-1 … E-10; no ESP-IDF driver |
| **HARDWARE TESTED** | ⬜ | No real electrode signal has been acquired |

**Not claimed:** calibration for the real hardware; correct units for real signals; any human EMG result.

---

## 12. References

**External:**
- R. Bristow-Johnson, *Cookbook formulae for audio EQ biquad filter coefficients* (W3C Audio EQ Cookbook): <https://www.w3.org/TR/audio-eq-cookbook/>
- C. J. De Luca, "The use of surface electromyography in biomechanics", *J. Applied Biomechanics*, 1997 (sEMG amplitude and bandwidth background)
- R. Merletti, P. Parker (eds.), *Electromyography: Physiology, Engineering, and Noninvasive Applications*, Wiley-IEEE Press, 2004
- SENIAM project, recommendations for sEMG sensors and placement: <http://www.seniam.org/>
- Espressif ESP-IDF ADC continuous-mode driver (ESP32-C6): <https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-reference/peripherals/adc_continuous.html>

**Project-specific:**
- [docs/HARDWARE_REFERENCE.md](../../docs/HARDWARE_REFERENCE.md): EQ-2 (EMG signal type)
- [docs/decisions/ADR-001-esp-idf-target-framework.md](../../docs/decisions/ADR-001-esp-idf-target-framework.md): driver framework
- [docs/MODULE_DOCUMENTATION_TEMPLATE.md](../../docs/MODULE_DOCUMENTATION_TEMPLATE.md): the standard this page follows
- [modules/motor_control/README.md](../motor_control/README.md): reference module package
