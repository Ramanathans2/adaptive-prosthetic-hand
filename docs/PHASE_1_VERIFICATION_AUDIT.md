# Phase 1 Verification Audit: MOD-01 (HAL & Mocks) and MOD-02 (Configuration System)

**Audit date:** 2026-11-26
**Baseline:** commit `6519072`. This report covers the uncommitted corrections and the final verification run made on top of it.
**Method:** every result below comes from a command run in this session. A successful link is **not** counted as a passed test.

---

## 1. Toolchains

| Purpose | Tool | Version | How it was obtained |
|---|---|---|---|
| **Native Windows host C tests** | Zig `cc` (clang-based), invoked as `python -m ziglang cc` | **Zig 0.17.1** | `pip install ziglang`. Executable: `…\Python\pythoncore-3.14-64\Lib\site-packages\ziglang\zig.exe` |
| ESP32-C6 cross-compile (RISC-V) | `riscv32-esp-elf-gcc.exe` | crosstool-NG esp-14.2.0_20260121 (GCC 14.2.0) | Arduino15 ESP32 package |
| ESP32-CAM cross-compile (Xtensa) | `xtensa-esp32-elf-gcc.exe` | crosstool-NG esp-14.2.0_20260121 (GCC 14.2.0) | Arduino15 ESP32 package |
| Python behavioural tests | CPython | 3.14.3 | existing |

The native host build (`-target x86_64-windows-gnu`) and the ESP32 cross-builds are separate products. Only the host `.exe` was executed. The ESP32 ELFs were never run.

---

## 2. Native Windows C test execution (the authoritative C result)

```powershell
python -m ziglang cc -target x86_64-windows-gnu -std=c99 -O0 -g -Wall -Wextra -Wpedantic `
  -fsanitize=undefined -fsanitize-trap=undefined -Iinclude `
  tests\test_c_hal_suite.c src\hal\*.c src\mock\*.c src\config\*.c `
  -o build\host\test_c_hal_suite.exe
build\host\test_c_hal_suite.exe
```

| Item | Result |
|---|---|
| Compilation | exit 0, **0 warnings** (`-Wall -Wextra -Wpedantic`) |
| Linked sources | all 19 real `.c` files plus the test suite, in one native executable |
| Execution exit code | **0** |
| **Total assertions evaluated** | **429** |
| **Passed** | **429** |
| **Failed** | **0** |
| UB/bounds sanitizer traps | none |

**Original suite before any change, built with Zig:** 98/98 passed (exit 0). That run is the baseline.

### 2.1 Proof that the suite detects real defects
The final suite was also built against the **original `HEAD` sources** (exported with `git show`, before any correction):
- With the sanitizer on, the executable **trapped** (exit `0xC000001D`), meaning it hit undefined behaviour in the old code.
- With the sanitizer off, it ran to completion and reported dozens of failed assertions. Every failure maps to a defect in §4: channel error codes, NaN/Inf, unenforced motor duty limit, invalid direction enum, servo pulse bypass, camera init validation, duplicate/foreign/after-shutdown release, and config NaN.

The tests therefore exercise the C implementation. They do not mirror it.

### 2.2 Coverage added (the original 90 call sites are kept unchanged)
| Area | Cases added |
|---|---|
| All 9 HAL interfaces | calls with no driver registered; NULL and empty-vtable registration; calls after registration but before init; double deinit; use after deinit; fail-safe `is_estop_active()==true` when uninitialised |
| Configuration (MOD-02) | `NULL` arguments; boundaries for I2C 0x47/0x4B, duty 100/101, 0 Hz, baud 0, timeout 0, servo min==max (angle and pulse), grip 0 N, negative stall; **NaN/Inf** in EMG vref, servo limits and safety thresholds |
| EMG | NULL pointers, `get_status` per scenario, set_mode, 1 ms timestamp step, counts clamped under noise, custom DC waveform |
| ADS1115 | raw path, channel 3/255 bounds, NULL pointers, BUSY→`HAL_ERR_BUSY`, ERROR→`HAL_ERR_IO`, NACK status, recovery |
| Direct ADC | raw/mV clamping, NULL pointers, disconnect returns 0 |
| Motor | init validation; **duty limit 242/243 at 95 %**, 0 % limit, 4-bit resolution; invalid direction enums; channel 4/5/255 on every API; mock RPM, current, physics, stall; coast vs. brake; deinit/re-init |
| Encoder | INT32_MAX/MIN, add_ticks, quadrature bits, direction from velocity, motor-linked velocity, reset_all, bounds on every API |
| Servo | NaN/Inf/inverted limits, exact bounds 15/165, ±Inf, −NaN, rejected angles leave the servo where it was, **pulse envelope 499/2501/0**, pulse→angle |
| Camera | acquire/release, **duplicate release**, **NULL/foreign pointer release**, **release after shutdown** (HAL and mock layers), stale frame after re-init, 50 repeated lifecycles, drop does not leak ownership, oversize/zero/bad-format init, max-size checkerboard, pattern contents |
| Comm | TX path, NULL arguments and zero lengths, partial reads, `available`, timeout/corruption errors and status, flush, **ring-buffer wraparound**, RX overflow cap of 1023, TX partial write of 1024 |
| Safety | over-grip escalation, **E-stop priority over lesser faults**, `clear_fault` interlock, clearing a non-active code, FAULT_NONE, injection, motor-stop request |

---

## 3. Python test suite (reported separately)

`python tests/run_all_hal_tests.py`: **34 run, 34 passed, 0 failures, 0 errors** (exit 0).

These tests are **behavioural models written in Python**. They contain no `ctypes`, `CDLL` or `subprocess` calls and do **not** execute or verify the C implementation. They also do not reflect the behaviour changes in §4. For example, the Python safety model still allows `clear_fault` during an E-stop. Bringing them in line is a follow-up item (§7).

---

## 4. Source corrections

| # | File | Original defect | Correction | Regression risk |
|---|---|---|---|---|
| 1 | `src/hal/hal_motor.c` | A bad channel returned `NOT_INITIALIZED` instead of `INVALID_ARG` | Checks run in order: driver → channel/pointer → init state | Low. Error code changes only for invalid input |
| 2 | `src/hal/hal_encoder.c` | Same as #1 | Same as #1 | Low |
| 3 | `src/hal/hal_servo.c` | NaN angle passed the range check | Added an `isnan()` guard | Very low |
| 4 | `src/mock/mock_camera.c` | Released any non-NULL pointer | Checks pointer identity | Low |
| 5 | `src/mock/mock_camera.c` | **Duplicate release accepted**; release accepted after shutdown | Ownership state (`s_frame_in_use`, `s_initialized`): release allowed only for the lent frame, while it is lent, while initialised. Deinit reclaims the frame | Low. Interface unchanged. A second release now returns `HAL_ERR_INVALID_ARG` |
| 6 | `src/mock/mock_camera.c` | **Checkerboard buffer overrun**: it wrote `width*height` bytes into a 32 KiB buffer with no bound (e.g. 320×240). Oversize configs were silently truncated, so `length` disagreed with `width*height` | Init rejects zero size or a bad format (`INVALID_ARG`) and frames larger than the buffer (`NOT_SUPPORTED`). The fill loop is bounded | Low. A config that used to "work" while truncated now fails at init |
| 7 | `src/hal/hal_motor.c` | **`max_duty_percent` never enforced**: duty 255 was accepted with a 95 % limit. Invalid direction enum values were forwarded | Init validates resolution (1–8 bits), duty ≤ 100 % and frequency > 0. Stores `max_duty_raw = (2^bits−1)·pct/100`. `set_pwm`/`set_speed` return `OUT_OF_RANGE` above it; invalid directions return `INVALID_ARG` | Medium. Callers that relied on full-scale 255 at a 95 % limit now get `OUT_OF_RANGE`. This is the intended safety behaviour |
| 8 | `src/hal/hal_servo.c` | **`set_pulse_us` skipped all limits**. Init accepted NaN/Inf angle limits and min_pulse ≥ max_pulse | Init requires finite limits and min_pulse < max_pulse. `set_pulse_us` is bounded to [min_pulse, max_pulse] | Low |
| 9 | `src/config/system_config.c` | **NaN/Inf passed validation** (`NaN <= 0` is false) | Added `isfinite()` guards on EMG vref, servo angles and safety thresholds | Very low |
| 10 | `src/mock/mock_safety.c` | **A lesser fault during an E-stop downgraded the status to FAULT** while `is_estop_active()` stayed true. `clear_fault` could erase the E-stop reason | While an E-stop is latched, non-critical faults do not change the status or reason. `clear_fault` returns `HAL_ERR_SAFETY_INTERLOCK`. Only `reset_estop()` releases it | Low. This is a mock; the real adapter must follow the same rule |

The earlier draft's "Defect 2: duplicate code in `hal_motor_stop`" was not supported by the diff and is withdrawn.

---

## 5. ESP32 cross-compilation (re-run after all corrections)

Flags: `-std=c99 -Wall -Wextra -Wpedantic -Iinclude -c`. Every object was deleted before compiling, and both the exit code and the output file were checked.

| Target | Object compilation | Warnings | Test-suite link | Link exit | ELF size |
|---|---|---|---|---|---|
| ESP32-C6 (RISC-V) | **19/19**, exit 0 | 0 | `--specs=sys.qemu.specs -lm` | **0** | 511,392 B |
| ESP32-CAM (Xtensa) | **19/19**, exit 0 | 0 | `-lm -lc` | **0** | 580,848 B |

**Linking is a symbol-resolution check only.** Both links print 8 newlib warnings (`_write`, `_read`, `_close`, `_lseek`, `_fstat`, `_kill`, `_getpid`, `__getreent` *"is not implemented and will always fail"*). These ELFs have no ESP-IDF startup code, linker script or console. They are **not firmware**, they are not runnable test binaries, and they were not executed. No complete ESP-IDF/Arduino firmware image was built.

---

## 6. Git cleanup

- Added `.gitignore` covering `build/`, `__pycache__/`, `*.pyc`, `.pio/`, `.env`, `.env.*`, `*.log`.
- `git rm --cached` removed 38 tracked `.o` files (`build/riscv32`, `build/xtensa`) and 10 tracked `.pyc` files (`tests/__pycache__`) from the index. **The files are kept on disk.**
- Deleted `build/test_link.c`. It was a redundant smoke test (EMG plus config only, fully covered by `test_c_hal_suite.c`) and had never been tracked.
- The staged files were checked for credentials and environment files: none found.
- Nothing was pushed.

---

## 7. Remaining limitations

1. **No on-target execution.** All C runtime results come from the x86-64 Windows host. Differences between targets (32-bit `size_t`, soft-float on the C6, alignment) are covered only by warning-free cross-compilation.
2. **No full firmware build.** There is no ESP-IDF/Arduino project, linker script or startup code yet.
3. **Only mock adapters exist.** Real ESP32 driver adapters are not part of Phase 1. They must follow the same contracts: motor duty limit, E-stop priority, frame ownership.
4. **The servo pulse envelope is not the angle envelope.** `set_pulse_us` is bounded to [min_pulse, max_pulse] (500–2500 µs). In the mock's mapping that corresponds to 0–180°, which is wider than the 15–165° mechanical limits. Mapping pulse to angle is driver-specific and should be decided with the hardware team.
5. **Mock safety has a single fault slot.** Lesser faults raised during an E-stop are not recorded.
6. **The Python behavioural tests are out of date** relative to corrections #5–#10 and do not test the C code.
7. **Hardware facts are unconfirmed:** pinouts, ADC channels, stall current, encoder CPR and gear ratio, battery topology (`config/hardware_config_template.h`). Mock electrical values are assumptions.
8. **Line endings:** files are LF in the working tree and Git warns about CRLF conversion. `.gitattributes` is not yet configured.

---

## 8. Final completion status

| Module | Implemented | ESP32-C6 objects | ESP32-CAM objects | Links (symbols) | **Native C tests executed** | Python behavioural | Hardware tested |
|---|---|---|---|---|---|---|---|
| **MOD-01** HAL & Mocks | YES | 19/19, 0 warnings | 19/19, 0 warnings | YES / YES | **YES: 429/429 assertions pass (suite total)** | 34/34 (model only) | NO |
| **MOD-02** Config | YES | included | included | YES / YES | **YES: included in 429/429** | included | N/A |

**Verdict:** MOD-01 and MOD-02 are **implemented, cross-compiled for both targets, and software-tested at the C level on the host.** Ten source defects were found and corrected, including four with safety relevance (#6, #7, #8, #10). Hardware and on-target verification are outstanding by design.

Phase 2 has not been started.

---

## 9. Post-audit infrastructure maintenance fixes

Fixes to Phase 1 code found while building later modules. Each was reproduced with a failing test first and is guarded by regression tests.

| # | Date | File | Defect | Fix | Regression evidence |
|---|---|---|---|---|---|
| M-1 | 2026-11-26 | `src/mock/mock_motor.c` | `set_direction()` and clearing an injected stall updated status but not speed/current (RUNNING at 0 RPM; stale speed sign) | `mock_motor_update_derived()` recomputes derived fields after every command | `modules/motor_control/tests/test_motor_control.c` T05, T11 (4 checks failed on the old mock) |
| M-3 | 2026-11-26 | `src/mock/mock_emg.c`, `include/hal/hal_emg.h` (additive constant), `src/config/system_config.c` | EMG source audit D-C/D-D: the mock's 32-bit index wrapped after 2^32 samples (timestamps jumped to 0); rates above 1 MHz accepted although µs timestamps cannot resolve them | 64-bit index with overflow-safe `q*1e6 + floor(r*1e6/fs)`; `HAL_EMG_MAX_SAMPLING_RATE_HZ` (1 MHz) enforced in mock init, `emg_acq_init`, the EMG pipeline and `system_config_validate` (`HAL_ERR_OUT_OF_RANGE`). No HAL function or type changed | `modules/emg_processing/tests/test_emg_processing.c` group H (pre-fix probe: the D-C and D-D checks failed) |
| M-4 | 2026-11-26 | `src/hal/hal_emg.c` | Review of D-D: the HAL dispatcher passed rates above 1 MHz to drivers (only the mock rejected them) | `hal_emg_init()` returns `HAL_ERR_OUT_OF_RANGE` for `sampling_rate_hz > HAL_EMG_MAX_SAMPLING_RATE_HZ` before calling the driver. Signature unchanged; the only existing driver (mock) already rejected such rates | `test_emg_processing.c` group H (fake driver: 2 MHz and UINT32_MAX rejected, driver not called; 1 MHz passed through) |
| M-2 | 2026-11-26 | `src/mock/mock_emg.c` | Timestamps hard-coded to `index × 1000 µs` regardless of `sampling_rate_hz`; injected samples did not advance the index (duplicate timestamps); 0 Hz accepted | `timestamp = index × 1e6 / fs` (integer, drift-free) for generated and injected samples; every read advances the index; 0 Hz rejected; test-only `mock_emg_skip_samples()` added. HAL API unchanged | `modules/emg_processing/tests/test_emg_processing.c` group A + G (15 checks failed on the old mock) |
