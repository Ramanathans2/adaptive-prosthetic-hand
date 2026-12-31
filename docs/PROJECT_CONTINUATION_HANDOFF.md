# Project Continuation Handoff

**Purpose:** let a future development session resume work without re-deriving context. Read this first, then the module READMEs.
**Recorded:** 2026-12-31, at the software-complete milestone. For connecting the hardware, read [HANDOVER_GUIDE.md](HANDOVER_GUIDE.md) instead.

---

## A. Project identity

| Item | Value |
|---|---|
| Project | Adaptive Prosthetic Hand |
| Repository | <https://github.com/Ramanathans2/adaptive-prosthetic-hand> |
| Main branch | `main` (only published branch) |
| Local-only branch | `backup-before-rewrite`: original pre-identity-rewrite history; keep it, never push it |
| Current milestone | Software written and tested with synthetic data; hardware connection, calibration and validation are with the rest of the team |

---

## B. Current architecture (implemented vs. planned)

```text
examples/main_controller, camera_node .... firmware, starts in simulation; NOT RUN on hardware
src/app/ ................................. hand state machine and grips
src/emg/ grip/ motion/ vision/ comm/ safety/  processing and control, host-tested
src/hal/ ................................. 9 interfaces
src/drivers/ ............................. real ESP32 drivers; compile and link, NOT RUN on hardware
src/mock/ src/sim/ ....................... simulated drivers and virtual hand
tests/, modules/*/tests/ ................. native C tests, 1018 checks
tests/*.py ............................... behavioural MODELS, not C tests
tools/build_and_test.ps1 ................. runs everything
diagnostics/ ............................. 9 bench sketches; NOT RUN on hardware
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

| User guide: per-part circuits, demos, bench sketches | `3d9fde2` | [TEST_RESULTS.md](TEST_RESULTS.md) |
| **Complete software:** logic, vision, virtual hand, drivers, firmware, Arduino library | see `git log` | [TEST_RESULTS.md](TEST_RESULTS.md) |

Verification at the EMG milestone; for current numbers see [TEST_RESULTS.md](TEST_RESULTS.md) (`powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1`):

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

**Firmware now links for both boards and its simulation mode ran in an ESP32 emulator. Nothing has run on a real board. No hardware has been tested.**

---

## D. EMG implementation details (what actually exists)

Code: `src/emg/`. Documentation: [modules/emg_processing/README.md](../modules/emg_processing/README.md).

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
- The virtual hand is a simple model, not calibrated against a real hand.
- The vision model was trained on drawn shapes only.
- Encoder interrupts, EMG timer jitter and control-loop time on the ESP32-C6 are unmeasured.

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

1. Hardware team: follow [HANDOVER_GUIDE.md](HANDOVER_GUIDE.md) and record results.
2. Retrain object recognition with real photos.
3. Measure on the real ESP32-C6: control-step time, EMG timing jitter, encoder counts at full speed.
4. Tune finger control, grip forces and EMG thresholds; fix what the hardware tests reveal.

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
| Software that can be written without hardware | complete | Excludes fixes and tuning that hardware tests will require |
| Physical hardware verification | 0 % | No firmware run on a board, no hardware measured |
