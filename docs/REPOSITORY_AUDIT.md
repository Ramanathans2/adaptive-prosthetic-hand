# Repository Audit and Documentation Gap Analysis (Stage A)

**Date:** 2026-11-26
**Baseline commit:** `a958ab9` (`main`, in sync with `origin/main`)
**Scope:** read-only inspection. This stage changed no source, test or configuration file.

---

## 1. Original repository structure

```text
adaptive-prosthetic-hand/
├── README.md                         project overview, 11-phase roadmap, 4 test environments
├── .gitignore
├── config/
│   └── hardware_config_template.h    pin/threshold template; 40+ "TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED"
├── include/
│   ├── config/system_config.h        MOD-02 public API
│   ├── hal/  (10 headers)            hal_common + 9 subsystem interfaces
│   └── mock/ (9 headers)             mock adapter control APIs
├── src/
│   ├── config/system_config.c        MOD-02
│   ├── hal/  (9 .c)                  HAL dispatchers (validation + forwarding)
│   └── mock/ (9 .c)                  desktop mock adapters
├── tests/
│   ├── test_c_hal_suite.c            REAL C test suite, 429 assertions (native via Zig)
│   ├── test_hal_*.py, test_system_config.py, run_all_hal_tests.py
│   │                                 Python behavioural MODELS (do not call C)
└── docs/
    ├── PROJECT_SPECIFICATION.md, ARCHITECTURE.md, HARDWARE_REFERENCE.md,
    │   HARDWARE_INTEGRATION_GUIDE.md, CONFIGURATION_GUIDE.md, MOCK_TESTING_GUIDE.md,
    │   TASK_TRACKER.md, PHASE_1_VERIFICATION_AUDIT.md
    └── modules/ (10 short specs, 26–54 lines each)
```

Totals: 21 headers, 19 C sources, 1 C test suite, 11 Python files, 19 Markdown documents, 1 config template.
There is **no build system** (no Makefile, CMake, PlatformIO or ESP-IDF project), **no target firmware**, and **no real hardware adapters**.

---

## 2. Module inventory and verified status

The status columns use the standard six-status checklist. "YES" requires evidence in `docs/PHASE_1_VERIFICATION_AUDIT.md`.

| Roadmap module | Code in repository | IMPL | COMPILED (C6 / CAM objects) | SOFTWARE TESTED (native C) | SIMULATION TESTED | HW INTEGRATION PREPARED | HW TESTED |
|---|---|---|---|---|---|---|---|
| HAL common + 9 HAL interfaces (MOD-01) | `include/hal`, `src/hal` | YES | YES / YES | YES (part of 429) | Mock scenarios only (see §3, P6) | NO: no real adapters | NO |
| 9 mock adapters (MOD-01) | `include/mock`, `src/mock` | YES | YES / YES | YES | Mock scenarios only | n/a | n/a |
| Configuration system (MOD-02) | `include/config`, `src/config`, `config/` | YES | YES / YES | YES | n/a | PARTIAL: template only, pins unset | NO |
| EMG acquisition and processing (MOD-03) | none | NO | – | – | – | – | – |
| EMG calibration and activation (MOD-04) | none | NO | – | – | – | – | – |
| FSR acquisition (MOD-05) | HAL only (ADS1115 and direct ADC) | HAL only | HAL only | HAL only | – | – | – |
| Grip force and thresholds (MOD-06) | none | NO | – | – | – | – | – |
| Motor control (MOD-07) | HAL + mock only | HAL only | HAL only | HAL only | – | – | – |
| Encoder feedback (MOD-08) | HAL + mock only | HAL only | HAL only | HAL only | – | – | – |
| Closed-loop PID (MOD-09) | none | NO | – | – | – | – | – |
| Servo control (MOD-10) | HAL + mock. The "completed" servo code the docs mention is **not in the repository** | HAL only | HAL only | HAL only | – | – | – |
| Camera interface (MOD-11) | HAL + mock only | HAL only | HAL only | HAL only | – | – | – |
| ML classification (MOD-12) | none | NO | – | – | – | – | – |
| Communication (MOD-13) | HAL + mock only (no protocol) | HAL only | HAL only | HAL only | – | – | – |
| Emergency stop and safety (MOD-14) | HAL + mock only (no supervisor) | HAL only | HAL only | HAL only | – | – | – |
| Integrated firmware (MOD-15) | none | NO | – | – | – | – | – |

---

## 3. Problems identified

### 3.1 Documentation that contradicts the code (must fix)
| ID | Location | Problem |
|---|---|---|
| P1 | `docs/ARCHITECTURE.md` §2.1–2.10 | API names do not exist in the headers: `read_raw`/`set_sampling_rate` (EMG), `configure_gain` (ADS1115), `init(uint8_t pin)` (direct ADC), `reset_ticks` (encoder; real name `reset_count`), `set_angle(uint8_t)` (real: `float`), `send_packet`/`receive_packet` (real: `send_bytes`/`read_bytes`), `emergency_stop`/`is_fault_active`/`read_battery_voltage_mv` (safety), `get_frame_buffer` (camera), `hal_l293d_interface_t` / `hal_adc_direct_t` / `fsr_manager_t` (no such types). |
| P2 | `docs/modules/motor_interface.md` §4 | Claims to test "rejection of invalid duty cycle (>255)". Duty is `uint8_t`, so >255 cannot be passed. It cites the Python model as verification and does not mention the enforced `max_duty_percent` limit. |
| P3 | `docs/modules/*.md` (all) | Name the Python files as the "Test Verification" evidence. Under the project rules, only `tests/test_c_hal_suite.c` verifies C behaviour. |
| P4 | `docs/TASK_TRACKER.md` | Says "29 HAL tests + 5 config tests passed" (Python). Omits the 429-assertion native C result. Plans future tests as `tests/test_*.py`, which contradicts the rule against re-implementing C in Python. Uses only 4 statuses; the new standard has 6. |
| P5 | `docs/MOCK_TESTING_GUIDE.md` §2 | Presents the Python suite as "automated host unit tests". There are no instructions to build or run the C suite. The §3 cross-compile commands lack `-Wpedantic` and per-file `-o`. Example 4.1 is a fragment, not a runnable program. |
| P6 | `docs/modules/hal_overview.md`, TASK_TRACKER | Mark MOD-01 as "SIMULATION TESTED". Only individual mock scenarios exist; there is no dynamic simulation model (README Environment B). Recommendation: downgrade to "mock scenario tested". |
| P7 | `README.md` §2 | "Reads the 5th FSR channel via a **verified** free analog input" contradicts HARDWARE_REFERENCE EQ-3 (unresolved). "Integration interface wraps completed angle control logic": that code is not present. |
| P8 | `docs/CONFIGURATION_GUIDE.md` §3 | Does not mention the NaN/Inf rejection or the motor/servo init validation added in Phase 1 verification. |

### 3.2 Hardware assumptions requiring electronics-team confirmation
These are **not resolved by this repository**. Items marked ⚠ come from general ESP32-C6 / ESP32 knowledge and must be checked against the Espressif datasheet / TRM before anyone relies on them.

| ID | Issue |
|---|---|
| H1 | NPG Lite board revision, schematic and usable GPIO list unknown (EQ-1). All pins in `hardware_config_template.h` are `-1`. |
| H2 | GPIO budget: 26–32 signals required vs. ~22 usable (EQ-4). No expander or encoder co-processor has been decided. |
| H3 | Provisional UART pins GPIO16/GPIO17 are U0TXD/U0RXD (ESP32-C6 datasheet pin table), normally the programming/log port. Using them for the ESP32-CAM link may conflict with flashing and logging (D-1 item 1.6). |
| H4 ⚠ | Five quadrature encoders: the datasheet body describes **4 pulse-counter (PCNT) units** (*count from a summarised read; confirm in the TRM*). A fifth hardware-counted encoder may need GPIO-interrupt counting or external hardware (D-1 item 1.5). |
| H5 | LEDC: "LED PWM controller, up to 6 channels" (datasheet). 5 motor enables + 1 servo would use all of them. MCPWM is an alternative for the motors (ADR-001 §4). |
| H6 | N20 stall current vs. L293D 600 mA continuous rating (EQ-5). The motor voltage variant (6 V / 12 V) is unknown. The L293D's bipolar output stage drops roughly 1.4–2.6 V (datasheet), reducing motor voltage. |
| H7 | Encoder supply voltage and logic level (EQ-8). |
| H8 | EMG output type (raw vs. envelope) and voltage range (EQ-2). |
| H9 | Battery topology: 3S2P is assumed (EQ-7), not confirmed. |
| H10 | Servo signal host board and pulse-to-angle calibration (EQ-6). The HAL pulse envelope (500–2500 µs) corresponds to 0–180° in the mock, which is wider than the 15–165° mechanical limits. |
| H11 | ESP32-CAM variant (AI-Thinker or other) and its free UART pins are unknown. |
| H12 | Naming collision: on the N20, "EN1/EN2" are **encoder outputs**; on the L293D, "1,2EN/3,4EN" are **driver enables**. The documents use both, which risks miswiring. |
| H13 | The source report `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx` is cited as authoritative but is **not in the repository**. |

### 3.3 Organization gaps against the new standard
| ID | Gap |
|---|---|
| G1 | No module has theory, hardware requirements, circuit/wiring, dependencies, a runnable example, expected output, integration procedure, troubleshooting or a 6-status checklist in one place. Information is spread across 6+ documents. |
| G2 | No runnable per-module demo program (synthetic input → actual C → printed output). The C test suite is one monolithic file. |
| G3 | No build script. Build commands exist only as prose in the audit and guide documents. |
| G4 | No editable diagrams. All diagrams are ASCII art; there is no Mermaid and no schematic source (KiCad etc.). |
| G5 | Source headers have short `@file/@brief` banners. They lack responsibilities, dependencies, documentation links and hardware assumptions. |
| G6 | No dependency specification (toolchain versions and install commands appear only inside the audit report). |

### 3.4 Duplicate or misplaced content
- Hardware inventory is repeated in README, ARCHITECTURE, HARDWARE_REFERENCE and the config template header. HARDWARE_REFERENCE should be the single source; the others should link to it.
- Testing environments are described in both README and ARCHITECTURE.
- Build commands are scattered across MOCK_TESTING_GUIDE and PHASE_1_VERIFICATION_AUDIT.

---

## 4. Recommended approach (for approval; see `docs/MODULE_DOCUMENTATION_TEMPLATE.md`)

1. **Do not move `src/` and `include/`.** They are verified, cross-compiled and tested as they are. Moving them gains no function and risks breaking include paths and the audit evidence.
2. Add `modules/<module>/` **documentation and demo packages** that point to the real code paths, plus a runnable `examples/` demo per module that links the real `src/` files.
3. Add a single build/test script (`tools/build_and_test.ps1`) so every documented command is the command actually executed.
4. Fix P1–P8 in place. Keep HARDWARE_REFERENCE as the single hardware source of truth.
5. Relabel the Python tests as "behavioural specification models". Keep them; do not delete them.
6. Order of work: the Phase 1 HAL-backed modules (Stage C) first, then skeleton packages for unimplemented modules (Stage D) with every software section marked `NOT YET IMPLEMENTED`.
