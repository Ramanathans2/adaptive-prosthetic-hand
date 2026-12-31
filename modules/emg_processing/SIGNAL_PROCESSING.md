# EMG Processing: Signal-Processing Specification

Part of the [emg_processing module](README.md). Background: [THEORY.md](THEORY.md).
Every function named here is defined in `include/emg/` and `src/emg/`. The names are checked automatically against the code by `tools/build_and_test.ps1`.

---

## 1. Data flow

```mermaid
flowchart LR
    DRV["EMG driver<br/>(mock today; ESP-IDF later)"] -->|"hal_emg_read_sample()"| ACQ["Acquisition<br/>emg_acq_poll()"]
    ACQ -->|"validate + index + timestamp checks"| RB[("Ring buffer<br/>caller-owned")]
    RB -->|"emg_acq_pop()"| Q["Signal quality<br/>emg_quality_update()"]
    RB -->|"usable?"| P
    subgraph P["Pipeline emg_pipeline_process() (per channel)"]
      HP["High-pass"] --> NT["Notch (optional)"] --> LP["Low-pass"] --> RE["Rectify |x|"]
      LP --> W["MAV / RMS window"]
    end
    W --> ENV["Envelope + features<br/>(MAV, RMS)"]
```
*Figure S1: Data flow. "Feature extraction" in this stage means the MAV and RMS values. Classification and activation detection are later stages.*

| Stage | Source | Header |
|---|---|---|
| Acquisition, validation, buffering, indices, timestamps | [src/emg/emg_acquisition.c](../../src/emg/emg_acquisition.c) | [include/emg/emg_acquisition.h](../../include/emg/emg_acquisition.h) |
| Biquad filters | [src/emg/emg_biquad.c](../../src/emg/emg_biquad.c) | [include/emg/emg_biquad.h](../../include/emg/emg_biquad.h) |
| Rectification, MAV/RMS window | [src/emg/emg_envelope.c](../../src/emg/emg_envelope.c) | [include/emg/emg_envelope.h](../../include/emg/emg_envelope.h) |
| Signal quality | [src/emg/emg_quality.c](../../src/emg/emg_quality.c) | [include/emg/emg_quality.h](../../include/emg/emg_quality.h) |
| Pipeline | [src/emg/emg_pipeline.c](../../src/emg/emg_pipeline.c) | [include/emg/emg_pipeline.h](../../include/emg/emg_pipeline.h) |

All of it is portable C99 with **no dynamic memory**: buffers and instances are owned by the caller, and there is no hardware dependency. The only hardware contact is through `hal_emg_read_sample()`.

---

## 2. Biquad filters (`emg_biquad_*`)

### 2.1 Transfer function and structure

$$H(z) = \frac{b_0 + b_1 z^{-1} + b_2 z^{-2}}{1 + a_1 z^{-1} + a_2 z^{-2}}$$

**Direct Form II Transposed** (state $z_1, z_2$ in `float`):

$$y[n] = b_0 x[n] + z_1 \qquad z_1 \leftarrow b_1 x[n] - a_1 y[n] + z_2 \qquad z_2 \leftarrow b_2 x[n] - a_2 y[n]$$

**Why DF2T:** it needs only two state variables per section. Its internal states stay close to the signal's own magnitude, which suits single-precision floating point better than Direct Form I/II at the cutoffs used here.

### 2.2 Coefficients (RBJ Audio-EQ Cookbook)

$\omega_0 = 2\pi f_0/f_s$, $\alpha = \sin\omega_0/(2Q)$, $c = \cos\omega_0$. All values are divided by $a_0$; they are computed in `double` and stored as `float`.

| Type | $b_0$ | $b_1$ | $b_2$ | $a_0$ | $a_1$ | $a_2$ |
|---|---|---|---|---|---|---|
| Low-pass | $(1-c)/2$ | $1-c$ | $(1-c)/2$ | $1+\alpha$ | $-2c$ | $1-\alpha$ |
| High-pass | $(1+c)/2$ | $-(1+c)$ | $(1+c)/2$ | $1+\alpha$ | $-2c$ | $1-\alpha$ |
| Notch | $1$ | $-2c$ | $1$ | $1+\alpha$ | $-2c$ | $1-\alpha$ |

Properties used by the tests (exact, from the formulas):
- Low-pass: $H(1) = 1$ (unity DC gain) and $|H(f_0)| = Q$.
- High-pass: $b_0+b_1+b_2 = 0$, so the **DC gain is exactly 0**, and $|H(f_0)| = Q$.
- Notch: the numerator vanishes at $z = e^{j\omega_0}$, so $|H(f_0)| = 0$. The −3 dB bandwidth is about $f_0/Q$.
- $Q = 1/\sqrt2$ gives a 2nd-order **Butterworth** response (maximally flat, −3 dB at $f_0$).

**Why high-pass + low-pass instead of one band-pass biquad:** two sections give independently placed band edges with Butterworth flatness. A single band-pass biquad has a peaked response whose width is tied to one Q.

### 2.3 Initialisation, state, reset, priming

| Function | Effect |
|---|---|
| `emg_biquad_design(type, fs, f0, Q, &coeffs, &warn)` | Validates parameters, computes coefficients, checks stability |
| `emg_biquad_init(&f, &coeffs)` | Loads coefficients (rejects unstable ones) and zeroes the state |
| `emg_biquad_process(&f, x)` | One sample in, one sample out; state is retained between calls |
| `emg_biquad_reset(&f)` | Zeroes $z_1, z_2$: the filter behaves exactly like a fresh one (test C7) |
| `emg_biquad_prime(&f, x0)` | Sets the state to the steady state for a constant input $x_0$. The pipeline primes the high-pass with the first sample, so a large DC offset (e.g. a mid-rail ADC value) causes **no start-up transient** (test F, demo §1) |
| `emg_biquad_magnitude(&c, fs, f)` | Analytic $\lvert H(e^{j2\pi f/f_s})\rvert$, used to derive test expectations |

Priming equations: $y_{ss} = H(1)\,x_0$, $z_2 = b_2 x_0 - a_2 y_{ss}$, $z_1 = b_1 x_0 - a_1 y_{ss} + z_2$.

### 2.4 Valid parameter ranges

| Parameter | Valid | Otherwise |
|---|---|---|
| $f_s$ | finite, > 0 (pipeline and acquisition additionally ≤ 1 MHz, `HAL_EMG_MAX_SAMPLING_RATE_HZ`) | `HAL_ERR_OUT_OF_RANGE` (or `INVALID_ARG` if non-finite) |
| $f_0$ | finite, $0 < f_0 < f_s/2$ | `HAL_ERR_OUT_OF_RANGE`: **at or above Nyquist is always rejected** |
| $Q$ | 0.1 … 100 | `HAL_ERR_OUT_OF_RANGE` |
| Coefficients | finite, $\lvert a_2\rvert < 1$, $\lvert a_1\rvert < 1 + a_2$ (poles inside the unit circle) | `HAL_ERR_OUT_OF_RANGE` |

### 2.5 Near-Nyquist warning and the provisional 450 Hz setting

If $f_0 \ge 0.4\,f_s$, the design succeeds but sets `EMG_BIQUAD_WARN_NEAR_NYQUIST`. The pipeline **refuses** such a design (`HAL_ERR_OUT_OF_RANGE`) unless `accept_near_nyquist = true` is set explicitly. The warning is still recorded in `design_warnings`.

The project template's provisional band of **20–450 Hz at 1000 Hz** triggers this: 450 Hz = 0.45 $f_s$. It is **not silently accepted** (test F). Using it requires a deliberate, documented decision; the better options are a higher sampling rate or a lower low-pass cutoff. **This is a provisional reference, not a hardware decision.** The demos use 20–350 Hz, which is labelled as a demo choice.

### 2.6 Numerical limitations

- **Single precision and low frequencies (warning `EMG_BIQUAD_WARN_LOW_FREQUENCY`, audit D-E):** small $f_0/f_s$ puts both poles very close to $z=1$. There the response depends on coefficient differences far smaller than float resolution (about $6\times10^{-8}$). The design warns when $f_0 < 0.001\,f_s$; the threshold is configurable through `emg_biquad_design_ex()`, and 0 disables it. The warning **never changes the coefficients** and is not an error. Independently verified (bilinear-transform reference evaluated in double on the exact float32 coefficients):

  | Design at $f_s$ = 1 kHz | $\lvert H(f_0)\rvert$ (float coefficients) | Ideal | Error | Warned |
  |---|---|---|---|---|
  | HP 20 Hz, Q 0.707 | 0.707107 | 0.707107 | 1.4·10⁻⁷ | no |
  | HP 1 Hz, Q 0.5 | 0.500000 | 0.5 | 4.7·10⁻⁷ | no (boundary) |
  | HP 0.05 Hz, Q 0.707 | 0.699597 | 0.707107 | 1.1 % | **yes** |
  | HP 0.001 Hz, Q 100 | 0.000663 | 100 | response destroyed | **yes** |

  Some designs at even lower ratios fail the stability check after float rounding and are then **rejected** (`HAL_ERR_OUT_OF_RANGE`). Example verified by test H (review 2026-11-26): at $f_s$ = 1 MHz, the **50 Hz notch with Q = 10** ($f_0/f_s = 5\times10^{-5}$) is rejected, while the **20 Hz high-pass** ($f_0/f_s = 2\times10^{-5}$) still designs successfully, with a low-frequency warning. Whether a design passes depends on type and Q, not only on $f_0/f_s$. If such a filter is genuinely needed, implement that stage in double precision or decimate first.
- **High Q** notches settle slowly. The time constant is about $Q f_s/(\pi f_0)$ samples: Q = 10 at 50 Hz/1 kHz ≈ 64 samples; Q = 100 ≈ 640 samples (test C8 checks the decay).
- **Denormals:** after long silence, states may decay to subnormal floats, which is slower on some CPUs. Correctness is not affected.
- **Target CPU:** the ESP32-C6 core (RV32IMAC) has **no hardware FPU**, so float DSP runs in software emulation there. The cost per sample is 3 biquads (about 15 multiply-adds) plus O(1) window work. It must be **measured on the board** before relying on 1 kHz × N channels. The ESP32 (ESP32-CAM) has a single-precision FPU.

---

## 3. Rectification and envelope (`emg_rectify`, `emg_window_*`)

- `emg_rectify(x)` returns $|x|$ (full-wave rectification).
- `emg_window_t` keeps the last $N$ samples in **caller-owned** storage and updates two running sums per push, in O(1):
  $S_{|x|} \mathrel{+}= |x_{new}| - |x_{old}|$ and $S_{x^2} \mathrel{+}= x_{new}^2 - x_{old}^2$, accumulated in **double**.
- `emg_window_mav()` returns $S_{|x|}/n$ and `emg_window_rms()` returns $\sqrt{S_{x^2}/n}$, where $n$ = samples held ($n < N$ while filling; `emg_window_is_full()` tells the caller when $n = N$).
- **Drift control:** every `resync_interval` pushes, `emg_window_resync()` recomputes both sums exactly from the stored samples. Test D4 checks relative error below $10^{-6}$ after 200 000 pushes of ±1000 values.
- **Negative residue guard:** after cancellation (e.g. huge values followed by zeros) a sum can be a tiny negative number. MAV and RMS clamp it to 0 before division or square root (test D5).
- NaN and Inf are rejected with `HAL_ERR_INVALID_ARG` and leave the window unchanged (test D3).
- Window length range: 1 … 65535.

**Analytic test values (test D1):** a full period of $N = 20$ samples of $A\sin(2\pi k/N)$ gives:
- RMS $= A/\sqrt2$ exactly, since the mean of $\sin^2$ over a full period is 1/2 for $N \ge 3$.
- MAV $= A \cdot 2\cot(\pi/N)/N$, because $\sum_{k=0}^{N-1}|\sin(2\pi k/N)| = 2\cot(\pi/N)$ for even $N$. This is 0.6314 A at $N=20$, approaching the continuous $2A/\pi$ only as $N\to\infty$.

**Not implemented: a separate exponential smoother.** The windowed MAV/RMS already provides the smoothing, and the pipeline's low-pass handles noise. No engineering need for a third smoother has been shown, so none was added.

---

## 4. Signal quality (`emg_quality_*`)

`emg_quality_update(&q, &record)` returns a bitmask per sample. Thresholds are configurable (`emg_quality_config_t`).

| Flag | Raised when | Can prove | Cannot prove |
|---|---|---|---|
| `EMG_QUALITY_HAL_STATUS` | driver status ≠ `EMG_STATUS_OK` | the driver **reported** a problem | that the report is correct. The real driver's detection is TODO (EQ-2) |
| `EMG_QUALITY_CLIPPED` | raw counts ≤ `clip_low_counts` or ≥ `clip_high_counts` | the ADC range was reached | the cause (strong contraction, offset drift, lead-off pulling to a rail, gain too high) |
| `EMG_QUALITY_NON_FINITE` | voltage is NaN or Inf | a software/driver fault upstream | anything about the electrode |
| `EMG_QUALITY_MISSING` | acquisition detected a timestamp gap | samples were lost between driver and software, as seen by timestamps | where they were lost (ADC, DMA, queue, task scheduling) |
| `EMG_QUALITY_TIMESTAMP` | duplicate or out-of-order timestamp | the timing data is inconsistent | which of the two samples is wrong |
| `EMG_QUALITY_FLATLINE` | value changed ≤ ε for ≥ N consecutive samples | the signal is (nearly) constant | **electrode disconnection.** It is equally consistent with a stuck ADC, saturation, a rail-held input, or a quiet signal with coarse quantisation |

No flag is interpreted as "electrode disconnected" unless the hardware interface itself reports it through the HAL status.

---

## 5. Acquisition timing and validation (`emg_acq_*`)

Period $T = 10^6/f_s$ µs, tolerance `tol` (0 < tol < 1), interval $\Delta t = t_{now} - t_{prev}$:

| Condition | Flag | Effect |
|---|---|---|
| $\Delta t = 0$ | `EMG_ACQ_FLAG_DUPLICATE_TS` | sample not usable |
| $t_{now} < t_{prev}$ | `EMG_ACQ_FLAG_OUT_OF_ORDER_TS` | sample not usable; the reference time is **not** moved back |
| $\Delta t > (1+tol)T$ | `EMG_ACQ_FLAG_GAP_BEFORE` | `missing_before` $= \mathrm{round}(\Delta t/T) - 1$ (at least 1); the sample itself is usable |
| $0 < \Delta t < (1-tol)T$ | `EMG_ACQ_FLAG_EARLY` | timing jitter noted; the sample is usable |
| HAL status ≠ OK | `EMG_ACQ_FLAG_STATUS_NOT_OK` | not usable |
| voltage NaN or Inf | `EMG_ACQ_FLAG_NON_FINITE` | not usable |
| counts outside $[0, 2^b-1]$ (or signed range) | `EMG_ACQ_FLAG_COUNTS_RANGE` | not usable |

When the ring buffer is full, **the oldest record is overwritten** and `buffer_overruns` increments. The newest data matters most for real-time control. Every read sample receives an acquisition `index` (0, 1, 2, …).

**Sampling-rate limit (audit D-D):** `timestamp_us` has 1 µs resolution, so rates above `HAL_EMG_MAX_SAMPLING_RATE_HZ` = 1 000 000 Hz are rejected with `HAL_ERR_OUT_OF_RANGE`. This is enforced, and tested, in:
- `hal_emg_init()`, before any driver is called (the driver is never invoked for a rejected rate);
- the mock driver;
- `emg_acq_init()`;
- the pipeline;
- `system_config_validate()`.

Error codes for 0 Hz differ by component: `HAL_ERR_INVALID_ARG` in the mock and in acquisition, `HAL_ERR_OUT_OF_RANGE` in the pipeline and system configuration. This is a **software** limit that follows from the timestamp resolution. It is not a hardware capability or a measured performance figure.

**Timestamp saturation (mock, audit D-C):** the mock's timestamps saturate at `UINT64_MAX` after about 5.8·10⁵ years of samples. The step onto `UINT64_MAX` appears as one gap, and every later identical timestamp is rejected as `DUPLICATE_TS` (test H).

### 5.1 Backward-timestamp re-synchronisation (audit D-B)

A timer restart or wrap makes every later timestamp "earlier" than the reference. Without recovery, all later samples would be rejected forever. Policy:

1. Every backward sample is flagged `OUT_OF_ORDER_TS`, counted, and **not usable**. Nothing is accepted immediately.
2. Backward samples form a recovery *candidate* only while each one is $T(1 \pm tol)$ after the previous backward sample. Any other spacing restarts the candidate count at 1.
3. When `resync_samples` (configurable, 2–255) consecutive consistent backward samples have arrived, the reference is re-anchored to the last of them. That sample is flagged `OUT_OF_ORDER_TS | RESYNC` and `timestamp_resyncs` increments. Normal validation applies from the next sample on.
4. An in-order sample, or a duplicate of the reference, cancels a pending recovery: the backward samples were isolated glitches.
5. **Indices** keep counting reads (unaffected). **Missing samples across the discontinuity are not estimated**, because the timestamps carry no information about them. Gaps on the new timeline are detected normally.

**What timestamp-only recovery cannot determine:**
- How many samples were lost during a restart.
- Whether a backward jump was a restart, a wrap, or a corrupted timer that happens to count evenly.
- The relative timing of the old and new timelines.

A *forward* jump of any size is treated as a gap with an estimated missing count, which can be very large for a forward timer jump. Recovery costs `resync_samples` rejected samples. A large `timing_tolerance` also weakens the "consistent spacing" test: at tol = 0.95, samples only 0.05 T apart count as consistent.

**Known limitation: replayed samples (review 2026-11-26; documented, NOT fixed).** A driver that re-delivers an old block of evenly spaced samples (for example a re-sent DMA buffer) produces exactly the pattern of a timer restart. Reproduced in test H (D-B5):

| Samples | Result |
|---|---|
| live 0, 1000, …, 9000 µs | normal |
| replayed 5000, 6000 | `OUT_OF_ORDER`, rejected |
| replayed 7000 | `OUT_OF_ORDER + RESYNC`: the reference is **falsely re-anchored in the past** |
| live 10000 | usable, but flagged `GAP_BEFORE` with **2 invented missing samples** |

The replayed samples themselves are never accepted. The false re-anchor does, however, distort the gap statistics and the `EMG_QUALITY_MISSING` flag until the stream moves on. Timestamps alone cannot tell a replay from a restart. Any improvement needs a separate design review, preferably using an **explicit restart indication from the driver** instead of a timestamp heuristic.

---

## 6. Pipeline (`emg_pipeline_*`)

| Mode | Chain | Rejected settings |
|---|---|---|
| `EMG_PROCESS_RAW` | HP → [notch] → LP → rectify → MAV/RMS window; envelope = selected MAV or RMS | HP ≥ LP; any frequency ≥ Nyquist; near-Nyquist without explicit acceptance; missing or too-small window storage |
| `EMG_PROCESS_PRECONDITIONED` | input passed through unchanged as the envelope (**no filtering, no rectification, no window**) | any HP/LP/notch/window setting, which returns `HAL_ERR_INVALID_ARG` rather than being silently applied |

- **Channels:** 1 … 8 (`EMG_PIPELINE_MAX_CHANNELS`). Each has its own filter states and window (test F: two channels with a 1:3 amplitude ratio give a 1:3 envelope ratio, and activity on one does not disturb the other).
- **Numeric faults (audit D-A):** a *finite* but extreme input (e.g. near `FLT_MAX`) can overflow float arithmetic inside the filters. After every stage, the output and the filter state are checked for finiteness, and so are the MAV/RMS values, before anything is reported. On a fault: the channel's filters and window are reset, `numeric_faults` increments, and the output is all-zero with `valid = false` and `numeric_fault = true`. No stale envelope is ever returned as valid. The next usable sample restarts the channel as its first sample (re-primed). Other channels are unaffected (test H: bit-identical to an unaffected pipeline). Values that do not overflow, such as 1e30, are processed normally.
- **Invalid samples:** if `usable == false` or $x$ is not finite, **no state changes**. The output repeats the previous values with `valid = false`, and `skipped` increments. Feeding a substitute value would create an artificial step in the filters. After a long gap, call `emg_pipeline_reset_channel()`.
- **Start-up:** with `prime_on_first_sample`, the high-pass starts in the steady state of the first sample, so a large DC offset never produces a transient.
- **Units:** the pipeline processes whatever the driver puts in `voltage_mv`. **No ADC conversion formula is coded here.** With the mock, values are synthetic; with the real driver, the conversion is the driver's responsibility and is unverified (EQ-2).

### 6.1 Why each algorithm was chosen

| Algorithm | Selected because | Considered and not selected |
|---|---|---|
| 2nd-order IIR (biquad) HP/LP | Low cost per sample, stable in float as DF2T, well-understood response | FIR band-pass: dozens to hundreds of taps for the same edges, too costly on a CPU without an FPU |
| IIR notch (optional) | Mains interference is narrow-band; a notch removes it with little effect elsewhere | Always-on notch: it may be unnecessary if the analog front-end already rejects mains well. Hence optional and configurable |
| Moving MAV and RMS | Standard sEMG amplitude estimators; O(1) per sample | Moving average of raw samples (gives ~0 for zero-mean EMG); exponential smoother (no demonstrated need) |
