# Project Continuation Handoff

**Purpose:** let a future development session resume work without re-deriving context. Read this first, then the module READMEs.
**Recorded:** 2026-11-26, at the EMG acquisition and signal-processing milestone.

---

## A. Project identity

| Item | Value |
|---|---|
| Project | Adaptive Prosthetic Hand |
| Repository | <https://github.com/Ramanathans2/adaptive-prosthetic-hand> |
| Main branch | `main` (only published branch) |
| Local-only branch | `backup-before-rewrite`: original pre-identity-rewrite history; keep it, never push it |
| Current milestone | Phase 2, stage 1: EMG acquisition and digital signal-processing foundation (software only) |

---

## B. Current architecture (implemented vs. planned)

```text
Application coordination (FSM, grip logic) ............ NOT IMPLEMENTED (Phase 9)
Core processing modules
  EMG acquisition + DSP (src/emg/) ..................... IMPLEMENTED, host-tested
  EMG calibration / activation / command mapping ........ NOT IMPLEMENTED (Phase 2, next)
  FSR, grip, PID, servo logic, vision, protocol, safety .. NOT IMPLEMENTED
Hardware Abstraction Layer (include/hal/, src/hal/) ...... IMPLEMENTED (9 interfaces, dispatchers)
Mock hardware adapters (src/mock/) ...................... IMPLEMENTED (desktop, SYNTHETIC)
Real ESP32-C6 / ESP32-CAM drivers (ESP-IDF) .............. NOT IMPLEMENTED (framework decided: ADR-001)
Diagnostic sketches (diagnostics/diag_*/*.ino) ........... WRITTEN, compile; NOT RUN on hardware
Configuration system (include/config/, src/config/,
  config/hardware_config_template.h) ..................... IMPLEMENTED; all pins TODO
Tests and verification
  tests/test_c_hal_suite.c (native C) .................... IMPLEMENTED
  modules/*/tests/*.c (native C) ......................... IMPLEMENTED (motor, EMG)
  tests/*.py (behavioural MODELS, not C tests) ........... present, supplementary only
  tools/build_and_test.ps1 (central entry point) ......... IMPLEMENTED
Dynamic simulation (virtual hand physics) ................ NOT IMPLEMENTED (only kinematic mock stepping)
```

Key documents: [ARCHITECTURE.md](ARCHITECTURE.md), [HARDWARE_REFERENCE.md](HARDWARE_REFERENCE.md), [MODULE_DOCUMENTATION_TEMPLATE.md](MODULE_DOCUMENTATION_TEMPLATE.md), [decisions/ADR-001-esp-idf-target-framework.md](decisions/ADR-001-esp-idf-target-framework.md), [ELECTRONICS_DECISION_SHEET.md](ELECTRONICS_DECISION_SHEET.md).

---

## C. Completed milestones

| Milestone | Commit | Evidence |
|---|---|---|
| Phase 0: project foundation (spec, architecture, tracker, config template, integration guide) | `98a5b79` | documents |
| Phase 0: pre-implementation corrections (checklist, confirmed vs. unconfirmed hardware, HAL adapters, test environments) | `9159224` | documents |
| Phase 0: hardware reference imported from the project report | `bf87d94` | `HARDWARE_REFERENCE.md` |
| Phase 1: HAL, mocks, configuration (MOD-01, MOD-02) | `869a40d` | cross-compiled objects |
| Phase 1: verified C tests and 10 defect fixes | `a958ab9` | native C suite (now 429/429) |
| Motor-control documentation and software-demonstration pilot | `390f8d5` | motor tests 124/124, 3 demos matching captured output |
| **EMG acquisition and signal-processing foundation** (with audit fixes D-A … D-E and review corrections) | the commit that adds this file (see `git log`) | EMG tests 311/311 |

Verification at this milestone (`powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1`):

| Step | Result |
|---|---|
| Overall | 26/26 steps PASS, exit code 0 |
| C suite | 429/429 |
| Motor tests | 124/124 |
| EMG tests | 311/311 |
| Demo outputs (5 text + 2 CSV) | identical to captured output |
| ESP32-C6 objects | 24/24 compiled, 0 warnings |
| ESP32-CAM objects | 24/24 compiled, 0 warnings |
| Python behavioural models | 34/34 (**models, not C tests**) |
| Documentation links | 154 resolve |
| API names in docs | valid |

**No firmware has been linked, flashed or run on a board. No hardware has been tested.**

---

## D. EMG implementation details (what actually exists)

Code: `include/emg/`, `src/emg/`. Documentation: [modules/emg_processing/README.md](../modules/emg_processing/README.md).

| Area | Implemented |
|---|---|
| Acquisition (`emg_acq_*`) | Reads through `hal_emg_read_sample()` into a caller-owned ring buffer (oldest overwritten, overruns counted). Per-sample validation: HAL status, NaN/Inf, raw counts against the ADC bit range (signed/unsigned). Acquisition index; statistics. **One physical channel only**: `channel_count > 1` returns `HAL_ERR_NOT_SUPPORTED` because the HAL has no channel argument |
| Timestamps | Duplicate, out-of-order, early and gap detection (missing-sample estimate). Backward-jump recovery after `resync_samples` (2–255, must be set explicitly) consecutive consistently spaced samples; flag `RESYNC`, counter `timestamp_resyncs` |
| Biquad filters (`emg_biquad_*`) | RBJ high-pass, low-pass and notch; DF2T float; stability check; f0 ≥ fs/2 rejected; near-Nyquist warning (≥ 0.4·fs, the pipeline rejects unless explicitly accepted); low-frequency warning (< 0.001·fs, configurable through `emg_biquad_design_ex`); steady-state priming |
| Envelope (`emg_window_*`, `emg_rectify`) | Full-wave rectification; moving MAV and RMS with double sums and periodic exact resync; caller-owned storage |
| Signal quality (`emg_quality_*`) | HAL status, clipping, NaN/Inf, missing samples, timestamp faults, flat line. None of these is interpreted as electrode disconnection unless the HAL reports it |
| Pipeline (`emg_pipeline_*`) | RAW mode (HP → optional notch → LP → rectify → MAV/RMS) or PRECONDITIONED mode (pass-through; RAW settings rejected). Up to 8 independent DSP channels. Invalid samples leave the state untouched. Numeric-fault guard: a non-finite intermediate resets the channel and the output is all-zero, invalid, `numeric_fault = true` |
| Sampling-rate limit | `HAL_EMG_MAX_SAMPLING_RATE_HZ` = 1 MHz (software limit from µs timestamps), enforced in `hal_emg_init()`, the mock, acquisition, the pipeline and `system_config_validate()` |
| Mock (`src/mock/mock_emg.c`) | Timestamps `floor(i·1e6/fs)` with a 64-bit index and overflow-safe conversion (saturates at `UINT64_MAX`); injection and `mock_emg_skip_samples()` |
| Synthetic tools | `modules/emg_processing/simulation/`: deterministic generator in arbitrary units (bursts, 50/60 Hz, motion, HF noise, DC, clipping, gaps), demo program, SVG plot script (stdlib Python, visual aid only) |
| C tests | `modules/emg_processing/tests/test_emg_processing.c`, 311 checks in groups A–H, each runnable alone (`test_emg_processing.exe H`) |

---

## E. Known limitations (must stay visible)

1. **Replay ambiguity:** replayed old, evenly spaced samples can be mistaken for a timer restart. The replayed samples are rejected, but the false re-anchor distorts the gap and missing-sample statistics. Documented and pinned by test D-B5; **not fixed**. A remedy needs its own design review, preferably an explicit driver restart signal.
2. Acquisition indices and statistics counters are 32-bit and wrap after about 49.7 days at 1 kHz.
3. The mock waveform's phase precision degrades after 2²⁴ samples (`(float)index`).
4. Processing performance on the ESP32-C6 and ESP32-CAM has **not** been measured on target.
5. Double-precision maths runs per sample (window sums, MAV/RMS, timing check). The ESP32-C6 has no FPU and the ESP32 has a single-precision FPU only, so this needs a performance evaluation.
6. No EMG electrode calibration has been performed.
7. No real hardware validation has occurred.

Other limitations recorded in the module docs:
- Float filters are unsuitable at very low f0/fs.
- Motor mock speed and current values are synthetic.
- There is no dynamic simulation model.

---

## F. Hardware uncertainties (electronics team; do NOT invent answers)

Marked in the code and docs as `TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED`. Details: [HARDWARE_REFERENCE.md](HARDWARE_REFERENCE.md) EQ-1 … EQ-8, [modules/emg_processing/HARDWARE_CONNECTIONS.md](../modules/emg_processing/HARDWARE_CONNECTIONS.md) E-1 … E-10, and [ELECTRONICS_DECISION_SHEET.md](ELECTRONICS_DECISION_SHEET.md) D-1, D-3, D-4.

- EMG interface output type (raw, amplified or envelope) and voltage range.
- Channel interpretation of 6 electrodes + 1 reference (differential vs. single-ended, channel count).
- ADC used, resolution and reference voltage.
- Actual sustainable EMG sampling rate; existing analog filtering; notch need.
- Verified NPG Lite ESP32-C6 board revision, schematic, package and free-GPIO list.
- Motor-driver compatibility: N20 rated voltage and **measured stall current** vs. L293D ratings; PWM frequency (20 kHz is provisional).
- Encoder GPIO assignments and strategy (PCNT units vs. 5 encoders), encoder supply level.
- Battery topology (3S2P is unconfirmed) and validation of the power rails under load.
- Servo pulse-to-angle calibration and signal host board.
- ESP32-CAM variant and the inter-board UART pins (GPIO16/17 are the C6's UART0).

---

## G. Next development steps

**Remaining Phase 2 work** (each needs its own approval):
1. EMG calibration (baseline/noise; needs real or agreed synthetic reference data).
2. Baseline tracking and activation detection.
3. EMG-to-grip command mapping.
4. Real ESP-IDF EMG acquisition driver (hardware-timed sampling, driver queue, 64-bit timestamps; must never replay samples).
5. On-target timing and memory benchmarking (per-sample CPU cost; static allocation of `emg_pipeline_t`, about 1.6 KB on the C6).
6. Hardware integration and validation by the electronics teammate.

**Wider roadmap** (from [TASK_TRACKER.md](TASK_TRACKER.md)):
- FSR acquisition and calibration (ADS1115 + direct ADC).
- Grip thresholds and over-grip detection.
- Motor encoders and closed-loop control.
- Servo control.
- Camera integration and TinyML.
- Inter-board communication protocol.
- Emergency stop and fault supervision.
- Integrated firmware.
- Final system verification.

---

## H. Working rules for the next session

- All commits under `Ramanathans2 <ramdeepan2@gmail.com>` (repository-local identity); no AI attribution or co-author lines.
- The user approves every commit and push beforehand.
- No force-push, no history rewriting, no amending published commits.
- Keep `backup-before-rewrite` untouched and unpublished.
- Report software tests, simulations, compilation and hardware verification **separately**. Object compilation is not firmware execution; mock runs are not hardware tests.
- Never claim physical validation without recorded evidence.
- Follow the self-contained module documentation standard ([MODULE_DOCUMENTATION_TEMPLATE.md](MODULE_DOCUMENTATION_TEMPLATE.md)): 12 sections, captured expected output, native C tests.
- Never invent pin assignments or electrical specifications; use `TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED`.
- Python behavioural models are never evidence that the C code works.
- Run `tools/build_and_test.ps1` before every proposed commit.

---

## I. Completion estimates (engineering estimates, not measured metrics)

| Scope | Estimate | Includes / excludes |
|---|---|---|
| EMG acquisition/DSP foundation | about 98 % | Implementation, tests and docs done; excludes on-target benchmarking and the replay fix |
| Phase 2 | about 40 % | Excludes calibration, activation detection, command mapping, real driver, hardware validation |
| Overall software project | about 20 % | Phases 0–1 complete, Phase 2 partial, Phases 3–10 not started |
| Physical hardware verification | 0 % | No firmware run, no hardware measured |
