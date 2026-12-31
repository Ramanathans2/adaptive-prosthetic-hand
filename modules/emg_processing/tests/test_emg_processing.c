/**
 * @file    test_emg_processing.c
 * @module  EMG Processing (MOD-03): native C tests
 * @brief   Executes the REAL C code: src/emg/ (all files), src/hal/hal_emg.c,
 *          src/mock/mock_emg.c and the synthetic generator. No logic is
 *          re-implemented here; expected values are derived analytically
 *          (derivations in the comments next to each check).
 *
 * Groups:
 *   A  mock timestamp regression (Phase 1 maintenance fix)
 *   B  acquisition (scripted driver + real mock)
 *   C  biquad design / response / stability / state
 *   D  rectification and MAV/RMS window
 *   E  signal quality
 *   F  pipeline
 *   G  end-to-end: synthetic -> mock_emg_inject_sample -> HAL -> acquisition -> DSP
 *
 * Exit code 0 = all checks passed.
 */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "hal/hal_emg.h"
#include "mock/mock_emg.h"
#include "emg/emg_acquisition.h"
#include "emg/emg_biquad.h"
#include "emg/emg_envelope.h"
#include "emg/emg_quality.h"
#include "emg/emg_pipeline.h"
#include "config/system_config.h"
#include "../simulation/emg_synth.h"
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT1_2
#define M_SQRT1_2 0.70710678118654752440
#endif

static int s_pass = 0, s_fail = 0;
#define CHECK(cond, msg) do { if (cond) s_pass++; else { s_fail++; printf("  [FAIL] line %d: %s\n", __LINE__, msg); } } while (0)
#define CHECK_EQ(a, b, msg) CHECK((a) == (b), msg)
#define CHECK_NEAR(a, b, tol, msg) CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg)

static emg_config_t hal_cfg(uint32_t fs) {
    emg_config_t c = { EMG_MODE_RAW_DIFFERENTIAL, fs, 12, 3300.0f };
    return c;
}

/* ------------------------------------------------------------------ */
/* Scripted fake driver: returns predefined samples, then HAL_ERR_IO.  */
static emg_sample_t s_script[64];
static uint32_t s_script_len = 0, s_script_pos = 0;
static uint32_t s_fake_init_calls = 0;
static hal_status_t fake_init(const emg_config_t *c) { (void)c; s_script_pos = 0; s_fake_init_calls++; return HAL_OK; }
static hal_status_t fake_read(emg_sample_t *o) {
    if (s_script_pos >= s_script_len) return HAL_ERR_IO;
    *o = s_script[s_script_pos++];
    return HAL_OK;
}
static hal_status_t fake_deinit(void) { return HAL_OK; }
static const hal_emg_interface_t FAKE = { fake_init, fake_read, NULL, NULL, fake_deinit };
static void script_add(uint64_t ts, int32_t counts, float v, emg_status_t st) {
    emg_sample_t s = { counts, v, ts, st };
    s_script[s_script_len++] = s;
}

static emg_acq_record_t s_ring[64];
static emg_acq_config_t acq_cfg(uint32_t fs, uint32_t cap) {
    emg_acq_config_t c;
    memset(&c, 0, sizeof c);
    c.hal_config = hal_cfg(fs);
    c.channel_count = 1;
    c.signed_counts = false;
    c.timing_tolerance = 0.5f;
    c.resync_samples = 3;
    c.buffer = s_ring;
    c.buffer_capacity = cap;
    return c;
}

/* ================================================================== */
static void group_a_mock_timestamps(void) {
    printf("[A] Mock timestamp regression (Phase 1 maintenance fix)\n");
    emg_sample_t s;
    emg_config_t c;
    hal_emg_register_driver(mock_emg_get_interface());
    mock_emg_reset();

    /* T(n) = n * 1e6 / fs. Before the fix the step was always 1000 us. */
    const uint32_t rates[4] = { 1000, 500, 250, 333 };
    for (int r = 0; r < 4; r++) {
        c = hal_cfg(rates[r]);
        CHECK_EQ(hal_emg_init(&c), HAL_OK, "init at rate");
        int ok = 1;
        for (uint32_t n = 0; n < 10; n++) {
            hal_emg_read_sample(&s);
            if (s.timestamp_us != ((uint64_t)n * 1000000ULL) / rates[r]) ok = 0;
        }
        CHECK(ok, "consecutive generated timestamps = n*1e6/fs (1000/500/250/333 Hz)");
        hal_emg_deinit();
    }
    /* 333 Hz: integer formula has no drift: sample 333 lands exactly on 1 s. */
    c = hal_cfg(333); hal_emg_init(&c);
    for (int n = 0; n < 333; n++) hal_emg_read_sample(&s);
    hal_emg_read_sample(&s);
    CHECK_EQ(s.timestamp_us, 1000000ULL, "333 Hz: sample 333 at exactly 1 000 000 us (no drift)");
    hal_emg_deinit();

    /* Injected samples advance the index like generated ones. */
    c = hal_cfg(500); hal_emg_init(&c);
    hal_emg_read_sample(&s);                                     /* n=0 */
    mock_emg_inject_sample(1234, 42.0f, EMG_STATUS_OK);
    hal_emg_read_sample(&s);                                     /* n=1 injected */
    CHECK(s.raw_counts == 1234 && s.voltage_mv == 42.0f, "injected values returned");
    CHECK_EQ(s.timestamp_us, 2000ULL, "injected sample timestamp = 1 * 2000 us");
    hal_emg_read_sample(&s);                                     /* n=2 */
    CHECK_EQ(s.timestamp_us, 4000ULL, "sample after injection continues at n=2");
    mock_emg_inject_sample(1, 1.0f, EMG_STATUS_OK);
    hal_emg_read_sample(&s);                                     /* n=3 */
    mock_emg_inject_sample(2, 2.0f, EMG_STATUS_OK);
    hal_emg_read_sample(&s);                                     /* n=4 */
    CHECK_EQ(s.timestamp_us, 8000ULL, "consecutive injected samples never share a timestamp");

    /* Simulated sample loss. */
    mock_emg_skip_samples(3);                                    /* n=5,6,7 lost */
    hal_emg_read_sample(&s);
    CHECK_EQ(s.timestamp_us, 16000ULL, "skip_samples(3): next sample is n=8");

    /* Reset and re-initialisation restart the timeline. */
    hal_emg_deinit();
    c = hal_cfg(1000); hal_emg_init(&c);
    hal_emg_read_sample(&s);
    CHECK_EQ(s.timestamp_us, 0ULL, "re-init restarts at t=0");
    hal_emg_read_sample(&s);
    mock_emg_reset();
    hal_emg_read_sample(&s);
    CHECK_EQ(s.timestamp_us, 0ULL, "mock_emg_reset restarts at t=0");
    hal_emg_deinit();

    c = hal_cfg(0);
    CHECK_EQ(hal_emg_init(&c), HAL_ERR_INVALID_ARG, "mock rejects 0 Hz (would divide by zero)");
}

/* ================================================================== */
static void group_b_acquisition(void) {
    printf("[B] Acquisition\n");
    emg_acq_t acq; memset(&acq, 0, sizeof acq);
    emg_acq_config_t c;
    emg_acq_record_t r;
    emg_acq_stats_t st;
    uint32_t n;

    hal_emg_register_driver(&FAKE);
    /* B1 configuration validation */
    CHECK_EQ(emg_acq_init(NULL, NULL), HAL_ERR_INVALID_ARG, "NULL");
    c = acq_cfg(1000, 8); c.channel_count = 0;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "channel_count 0");
    c = acq_cfg(1000, 8); c.channel_count = 2;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_NOT_SUPPORTED, "channel_count 2 -> NOT_SUPPORTED (HAL is single-channel)");
    c = acq_cfg(1000, 8); c.channel_count = 6;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_NOT_SUPPORTED, "six electrodes != six channels");
    c = acq_cfg(1000, 0);
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "capacity 0");
    c = acq_cfg(1000, 8); c.buffer = NULL;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "NULL buffer");
    c = acq_cfg(0, 8);
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "rate 0");
    c = acq_cfg(1000, 8); c.hal_config.adc_resolution_bits = 0;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "0-bit ADC");
    c = acq_cfg(1000, 8); c.hal_config.adc_resolution_bits = 25;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "25-bit ADC");
    c = acq_cfg(1000, 8); c.timing_tolerance = 0.0f;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "tolerance 0");
    c = acq_cfg(1000, 8); c.timing_tolerance = 1.0f;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "tolerance 1");
    c = acq_cfg(1000, 8); c.timing_tolerance = NAN;
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "tolerance NaN");
    CHECK_EQ(emg_acq_poll(&acq, 1, &n), HAL_ERR_NOT_INITIALIZED, "poll before init");

    /* B2 timing faults (T = 1000 us, tol 0.5: gap if dt > 1500, early if dt < 500) */
    s_script_len = 0;
    script_add(0,    100, 1.0f, EMG_STATUS_OK);   /* 0 first                         */
    script_add(1000, 100, 1.0f, EMG_STATUS_OK);   /* 1 ok                            */
    script_add(1000, 100, 1.0f, EMG_STATUS_OK);   /* 2 duplicate                     */
    script_add(3000, 100, 1.0f, EMG_STATUS_OK);   /* 3 dt=2000 -> round(2)-1 = 1 missing */
    script_add(2500, 100, 1.0f, EMG_STATUS_OK);   /* 4 out of order                  */
    script_add(4000, 100, 1.0f, EMG_STATUS_OK);   /* 5 dt=1000 from 3000 -> ok       */
    script_add(4200, 100, 1.0f, EMG_STATUS_OK);   /* 6 dt=200 -> early               */
    script_add(9000, 100, 1.0f, EMG_STATUS_OK);   /* 7 dt=4800 -> round(4.8)-1 = 4 missing */
    c = acq_cfg(1000, 16);
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_OK, "init with fake driver");
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_ALREADY_INIT, "second init rejected");
    CHECK_EQ(emg_acq_poll(&acq, 8, &n), HAL_OK, "poll 8");
    CHECK_EQ(n, 8u, "8 read");
    {
        const uint8_t expect[8] = { 0, 0, EMG_ACQ_FLAG_DUPLICATE_TS, EMG_ACQ_FLAG_GAP_BEFORE,
                                    EMG_ACQ_FLAG_OUT_OF_ORDER_TS, 0, EMG_ACQ_FLAG_EARLY, EMG_ACQ_FLAG_GAP_BEFORE };
        const uint32_t missing[8] = { 0, 0, 0, 1, 0, 0, 0, 4 };
        int ok_flags = 1, ok_idx = 1, ok_miss = 1;
        for (uint32_t i = 0; i < 8; i++) {
            emg_acq_pop(&acq, &r);
            if (r.flags != expect[i]) ok_flags = 0;
            if (r.index != i) ok_idx = 0;
            if (r.missing_before != missing[i]) ok_miss = 0;
        }
        CHECK(ok_flags, "timing flags: dup / gap / out-of-order / early as scripted");
        CHECK(ok_idx, "acquisition indices 0..7");
        CHECK(ok_miss, "missing estimates 1 and 4");
    }
    emg_acq_get_stats(&acq, &st);
    CHECK(st.duplicate_timestamps == 1 && st.out_of_order_timestamps == 1 && st.gaps == 2 &&
          st.missing_estimated == 5 && st.early_samples == 1, "timing statistics");
    CHECK_EQ(st.samples_valid, 6u, "valid = 8 - duplicate - out-of-order");
    CHECK_EQ(emg_acq_pop(&acq, &r), HAL_ERR_TIMEOUT, "pop on empty buffer");
    CHECK_EQ(emg_acq_poll(&acq, 1, &n), HAL_ERR_IO, "HAL error propagated when script exhausted");
    emg_acq_get_stats(&acq, &st);
    CHECK_EQ(st.hal_errors, 1u, "hal_errors counted");
    emg_acq_deinit(&acq);

    /* B3 value validation (12-bit unsigned: 0..4095) */
    s_script_len = 0;
    script_add(0,    4095, 1.0f, EMG_STATUS_OK);            /* max valid */
    script_add(1000, 4096, 1.0f, EMG_STATUS_OK);            /* range     */
    script_add(2000, -1,   1.0f, EMG_STATUS_OK);            /* range     */
    script_add(3000, 10,   NAN,  EMG_STATUS_OK);            /* non-finite */
    script_add(4000, 10,   INFINITY, EMG_STATUS_OK);        /* non-finite */
    script_add(5000, 10,   1.0f, EMG_STATUS_DISCONNECTED);  /* status    */
    c = acq_cfg(1000, 16);
    emg_acq_init(&acq, &c);
    emg_acq_poll(&acq, 6, &n);
    {
        const uint8_t expect[6] = { 0, EMG_ACQ_FLAG_COUNTS_RANGE, EMG_ACQ_FLAG_COUNTS_RANGE,
                                    EMG_ACQ_FLAG_NON_FINITE, EMG_ACQ_FLAG_NON_FINITE, EMG_ACQ_FLAG_STATUS_NOT_OK };
        int ok = 1, usable_ok = 1;
        for (int i = 0; i < 6; i++) {
            emg_acq_pop(&acq, &r);
            if (r.flags != expect[i]) ok = 0;
            if (emg_acq_record_is_usable(&r) != (i == 0)) usable_ok = 0;
        }
        CHECK(ok, "value flags: counts range, NaN, Inf, HAL status");
        CHECK(usable_ok, "only the clean sample is usable");
    }
    emg_acq_deinit(&acq);
    s_script_len = 0;
    script_add(0, -2048, 1.0f, EMG_STATUS_OK);
    script_add(1000, 2048, 1.0f, EMG_STATUS_OK);
    c = acq_cfg(1000, 16); c.signed_counts = true;
    emg_acq_init(&acq, &c);
    emg_acq_poll(&acq, 2, &n);
    emg_acq_pop(&acq, &r); CHECK_EQ(r.flags, 0, "signed 12-bit: -2048 valid");
    emg_acq_pop(&acq, &r); CHECK_EQ(r.flags, EMG_ACQ_FLAG_COUNTS_RANGE, "signed 12-bit: +2048 out of range");
    emg_acq_deinit(&acq);

    /* B4 ring buffer wrap-around with the real mock */
    hal_emg_register_driver(mock_emg_get_interface());
    mock_emg_reset();
    c = acq_cfg(1000, 4);
    CHECK_EQ(emg_acq_init(&acq, &c), HAL_OK, "init with mock");
    emg_acq_poll(&acq, 10, &n);
    emg_acq_get_stats(&acq, &st);
    CHECK_EQ(st.buffer_overruns, 6u, "capacity 4, 10 reads -> 6 overruns");
    CHECK_EQ(emg_acq_available(&acq), 4u, "4 stored");
    {
        int ok = 1;
        for (uint32_t i = 6; i < 10; i++) { emg_acq_pop(&acq, &r); if (r.index != i) ok = 0; }
        CHECK(ok, "oldest-first: indices 6..9 survive the wrap");
    }
    emg_acq_poll(&acq, 3, &n);
    emg_acq_pop(&acq, &r);
    CHECK_EQ(r.index, 10u, "indices continue after wrap");

    /* B5 gap from the mock (skip) */
    mock_emg_skip_samples(3);
    emg_acq_poll(&acq, 1, &n);
    while (emg_acq_available(&acq) > 1) emg_acq_pop(&acq, &r);
    emg_acq_pop(&acq, &r);
    CHECK(r.flags == EMG_ACQ_FLAG_GAP_BEFORE && r.missing_before == 3, "mock skip(3) detected as 3 missing");

    /* B6 shutdown and repeated init/shutdown */
    CHECK_EQ(emg_acq_deinit(&acq), HAL_OK, "deinit");
    CHECK_EQ(emg_acq_deinit(&acq), HAL_ERR_NOT_INITIALIZED, "double deinit");
    CHECK_EQ(emg_acq_poll(&acq, 1, &n), HAL_ERR_NOT_INITIALIZED, "poll after deinit");
    CHECK_EQ(emg_acq_available(&acq), 0u, "available after deinit");
    {
        int ok = 1;
        for (int k = 0; k < 20; k++) {
            c = acq_cfg(500, 8);
            if (emg_acq_init(&acq, &c) != HAL_OK) ok = 0;
            emg_acq_poll(&acq, 5, &n);
            emg_acq_pop(&acq, &r);
            if (r.index != 0 || r.sample.timestamp_us != 0) ok = 0;
            emg_acq_get_stats(&acq, &st);
            if (st.gaps != 0 || st.samples_valid != 5) ok = 0;
            if (emg_acq_deinit(&acq) != HAL_OK) ok = 0;
        }
        CHECK(ok, "20 init/poll/deinit cycles at 500 Hz: clean restart each time");
    }
}

/* ================================================================== */
/* Measure the steady-state gain of a filter for a sine of frequency f:
 * run `settle` samples, then compute the RMS of the output over exactly
 * `periods` signal periods and divide by the input RMS (A/sqrt(2)). */
static double measure_gain(const emg_biquad_coeffs_t *co, double fs, double f, int settle, int periods) {
    emg_biquad_t b; emg_biquad_init(&b, co);
    int n_meas = (int)floor(periods * fs / f + 0.5);
    double ss = 0.0;
    for (int n = 0; n < settle + n_meas; n++) {
        float y = emg_biquad_process(&b, (float)sin(2.0 * M_PI * f * n / fs));
        if (n >= settle) ss += (double)y * y;
    }
    return sqrt(ss / n_meas) / sqrt(0.5);
}

static void group_c_biquad(void) {
    printf("[C] Biquad filters\n");
    emg_biquad_coeffs_t co, bad;
    emg_biquad_t f;
    uint8_t w;

    /* C1 parameter validation */
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 100, 0.707, NULL, &w), HAL_ERR_INVALID_ARG, "NULL out");
    CHECK_EQ(emg_biquad_design((emg_biquad_type_t)9, 1000, 100, 0.707, &co, &w), HAL_ERR_INVALID_ARG, "unknown type");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 0, 100, 0.707, &co, &w), HAL_ERR_OUT_OF_RANGE, "fs 0");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 0, 0.707, &co, &w), HAL_ERR_OUT_OF_RANGE, "f0 0");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 500, 0.707, &co, &w), HAL_ERR_OUT_OF_RANGE, "f0 = Nyquist rejected");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 600, 0.707, &co, &w), HAL_ERR_OUT_OF_RANGE, "f0 > Nyquist rejected");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_NOTCH, 1000, 500, 10, &co, &w), HAL_ERR_OUT_OF_RANGE, "notch at Nyquist rejected");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, NAN, 0.707, &co, &w), HAL_ERR_INVALID_ARG, "f0 NaN");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, INFINITY, 100, 0.707, &co, &w), HAL_ERR_INVALID_ARG, "fs Inf");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 100, 0.05, &co, &w), HAL_ERR_OUT_OF_RANGE, "Q below 0.1");
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 100, 101, &co, &w), HAL_ERR_OUT_OF_RANGE, "Q above 100");

    /* C2 near-Nyquist warning: 0.4*fs threshold */
    CHECK_EQ(emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 450, 0.707, &co, &w), HAL_OK, "450 Hz @ 1 kHz designs...");
    CHECK_EQ(w, EMG_BIQUAD_WARN_NEAR_NYQUIST, "...but is flagged near-Nyquist");
    emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 400, 0.707, &co, &w);
    CHECK_EQ(w, EMG_BIQUAD_WARN_NEAR_NYQUIST, "400 Hz = 0.4 fs flagged");
    emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 399, 0.707, &co, &w);
    CHECK_EQ(w, EMG_BIQUAD_WARN_NONE, "399 Hz not flagged");

    /* C3 stability */
    bad.b0 = 1; bad.b1 = 0; bad.b2 = 0; bad.a1 = 0; bad.a2 = 1.0f;
    CHECK(!emg_biquad_coeffs_are_stable(&bad), "a2 = 1 (pole on unit circle) unstable");
    bad.a2 = 0.5f; bad.a1 = 1.6f;
    CHECK(!emg_biquad_coeffs_are_stable(&bad), "|a1| >= 1 + a2 unstable");
    bad.a1 = 0.0f; bad.b0 = NAN;
    CHECK(!emg_biquad_coeffs_are_stable(&bad), "NaN coefficient rejected");
    CHECK_EQ(emg_biquad_init(&f, &bad), HAL_ERR_OUT_OF_RANGE, "init rejects unstable/non-finite coefficients");
    {
        int all = 1;
        const double qs[3] = { 0.5, 0.7071, 30.0 };
        for (int t = 0; t < 3; t++) for (int qi = 0; qi < 3; qi++) for (int f0 = 1; f0 < 500; f0 += 7) {
            if (emg_biquad_design((emg_biquad_type_t)t, 1000, f0, qs[qi], &co, NULL) != HAL_OK) all = 0;
            else if (!emg_biquad_coeffs_are_stable(&co)) all = 0;
        }
        CHECK(all, "every valid design (3 types x 3 Q x 72 freqs) is stable");
    }

    /* C4 analytic: RBJ LPF/HPF have |H(f0)| = Q exactly (at w0 the response
     * reduces to (1-c)/2 / (alpha) * ... = 1/(2*alpha/sin w0) = Q). Q = 1/sqrt2 -> -3.01 dB. */
    emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 100, M_SQRT1_2, &co, NULL);
    CHECK_NEAR(emg_biquad_magnitude(&co, 1000, 100), M_SQRT1_2, 1e-6, "LP |H(f0)| = Q = 0.7071 (-3 dB)");
    CHECK_NEAR(emg_biquad_magnitude(&co, 1000, 0.0), 1.0, 1e-6, "LP DC gain = 1");
    /* Butterworth (Q = 1/sqrt2) is maximally flat: at f0/10 deviation ~ (0.1)^4 / 2 = 5e-5. */
    CHECK_NEAR(measure_gain(&co, 1000, 10, 2000, 10), 1.0, 0.01, "LP passband (10 Hz) gain = 1 +/- 1 % (measured)");
    CHECK_NEAR(measure_gain(&co, 1000, 250, 2000, 50), emg_biquad_magnitude(&co, 1000, 250), 0.01,
               "LP 250 Hz measured gain matches analytic |H| within 0.01");
    CHECK(emg_biquad_magnitude(&co, 1000, 250) < 0.25, "LP attenuates 250 Hz (2.5 x f0)");

    /* C5 high-pass: DC gain exactly 0 (b0+b1+b2 = 0), unity in passband */
    emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 20, M_SQRT1_2, &co, NULL);
    CHECK_NEAR(emg_biquad_magnitude(&co, 1000, 20), M_SQRT1_2, 1e-6, "HP |H(f0)| = Q");
    CHECK_NEAR(measure_gain(&co, 1000, 200, 2000, 20), 1.0, 0.01, "HP passband (200 Hz) gain = 1 +/- 1 %");
    emg_biquad_init(&f, &co);
    {
        float y = 0.0f;
        for (int n = 0; n < 3000; n++) y = emg_biquad_process(&f, 1650.0f);
        /* Without priming the step response decays with tau ~ 1/(2*pi*20 Hz) ~ 8 ms; after 3 s: e^-375. */
        CHECK_NEAR(y, 0.0, 1e-3, "DC rejection: constant 1650 -> 0 after 3 s");
    }

    /* C6 notch: H(e^{j w0}) = 0 exactly; pole radius ~ 1 - pi*f0/(Q*fs) = 0.984 ->
     * time constant ~ 64 samples; 2000 settling samples = 31 time constants. */
    emg_biquad_design(EMG_BIQUAD_NOTCH, 1000, 50, 10, &co, NULL);
    CHECK_NEAR(emg_biquad_magnitude(&co, 1000, 50), 0.0, 1e-5, "notch analytic |H(50 Hz)| = 0");
    {
        double g = measure_gain(&co, 1000, 50, 2000, 20);
        CHECK(g < 0.01, "notch measured attenuation at 50 Hz >= 40 dB (gain < 0.01)");
        CHECK_NEAR(measure_gain(&co, 1000, 150, 2000, 30), emg_biquad_magnitude(&co, 1000, 150), 0.01,
                   "notch passes 150 Hz as predicted");
        CHECK(emg_biquad_magnitude(&co, 1000, 150) > 0.98, "notch |H(150 Hz)| > 0.98");
    }
    emg_biquad_design(EMG_BIQUAD_NOTCH, 1000, 60, 10, &co, NULL);
    CHECK(measure_gain(&co, 1000, 60, 2000, 24) < 0.01, "60 Hz notch: >= 40 dB at 60 Hz");

    /* C7 state continuity, reset, priming */
    emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 100, M_SQRT1_2, &co, NULL);
    {
        emg_biquad_t a, b; emg_biquad_init(&a, &co); emg_biquad_init(&b, &co);
        float ya = 0, yb = 0; int same = 1;
        for (int n = 0; n < 500; n++) { float x = (float)sin(0.1 * n); ya = emg_biquad_process(&a, x); yb = emg_biquad_process(&b, x); }
        emg_biquad_t c2 = a;                    /* snapshot of state at n = 500 */
        for (int n = 500; n < 1000; n++) {
            float x = (float)sin(0.1 * n);
            ya = emg_biquad_process(&a, x);
            yb = emg_biquad_process(&c2, x);
            if (ya != yb) same = 0;
        }
        CHECK(same, "state continuity: resuming from a state copy is bit-identical");
        (void)yb;
        emg_biquad_reset(&a);
        emg_biquad_init(&b, &co);
        same = 1;
        for (int n = 0; n < 200; n++) {
            float x = (n == 0) ? 1.0f : 0.0f;
            if (emg_biquad_process(&a, x) != emg_biquad_process(&b, x)) same = 0;
        }
        CHECK(same, "reset filter behaves exactly like a fresh one");
    }
    emg_biquad_init(&f, &co);
    emg_biquad_prime(&f, 5.0f);
    CHECK_NEAR(emg_biquad_process(&f, 5.0f), 5.0, 1e-4, "primed LP: first output = H(1)*x0 = 5");
    emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 20, M_SQRT1_2, &co, NULL);
    emg_biquad_init(&f, &co);
    emg_biquad_prime(&f, 1650.0f);
    CHECK_NEAR(emg_biquad_process(&f, 1650.0f), 0.0, 1e-2, "primed HP: no start-up step from a 1650 offset");

    /* C8 impulse response decays for the sharpest allowed notch (Q = 100) */
    emg_biquad_design(EMG_BIQUAD_NOTCH, 1000, 50, 100, &co, NULL);
    emg_biquad_init(&f, &co);
    {
        float y = emg_biquad_process(&f, 1.0f);
        for (int n = 1; n < 20000; n++) y = emg_biquad_process(&f, 0.0f);
        /* pole radius ~ 1 - pi*50/(100*1000) = 0.99843 -> 0.99843^20000 ~ 2e-14 */
        CHECK(fabsf(y) < 1e-6f, "Q=100 notch impulse response decays (< 1e-6 after 20 s)");
    }
    {
        emg_biquad_t u; memset(&u, 0, sizeof u);
        CHECK_EQ(emg_biquad_process(&u, 3.0f), 0.0f, "uninitialised filter outputs 0");
        CHECK_EQ(emg_biquad_init(NULL, &co), HAL_ERR_INVALID_ARG, "init NULL");
    }
}

/* ================================================================== */
static void group_d_envelope(void) {
    printf("[D] Rectification and MAV / RMS window\n");
    float buf[64];
    emg_window_t w;

    CHECK(emg_rectify(-3.0f) == 3.0f && emg_rectify(2.0f) == 2.0f && emg_rectify(0.0f) == 0.0f, "full-wave rectification");
    CHECK_EQ(emg_window_init(&w, NULL, 8, 8), HAL_ERR_INVALID_ARG, "NULL storage");
    CHECK_EQ(emg_window_init(&w, buf, 0, 8), HAL_ERR_INVALID_ARG, "length 0");
    CHECK_EQ(emg_window_init(&w, buf, 65536, 8), HAL_ERR_INVALID_ARG, "length > 65535");
    CHECK_EQ(emg_window_init(&w, buf, 8, 0), HAL_ERR_INVALID_ARG, "resync interval 0");

    /* D1 sine over exactly one period: N = 20 samples of A*sin(2*pi*k/20).
     *  RMS: mean of sin^2 over a full period = 1/2 exactly (N >= 3) -> A/sqrt(2).
     *  MAV: sum_{k=0}^{N-1} |sin(2*pi*k/N)| = 2*cot(pi/N) (N even), so
     *       MAV = A * 2*cot(pi/N)/N = 2*0.631375... (-> 2A/pi only as N -> inf). */
    const double A = 2.0; const int N = 20;
    emg_window_init(&w, buf, N, 1000);
    for (int k = 0; k < 3 * N; k++) emg_window_push(&w, (float)(A * sin(2.0 * M_PI * k / N)));
    CHECK_NEAR(emg_window_rms(&w), A / sqrt(2.0), 1e-5, "sine RMS = A/sqrt(2)");
    CHECK_NEAR(emg_window_mav(&w), A * 2.0 / tan(M_PI / N) / N, 1e-5, "sine MAV = A*2cot(pi/N)/N (discrete)");
    CHECK_NEAR(emg_window_mav(&w) / emg_window_rms(&w), (2.0 / tan(M_PI / N) / N) * sqrt(2.0), 1e-5,
               "MAV/RMS ratio for a sine (~0.893 at N=20; 0.900 in the continuous limit)");

    /* D2 filling behaviour and step response: the envelope reaches a new level
     * after exactly N samples (moving average of a step). */
    emg_window_init(&w, buf, 10, 1000);
    emg_window_push(&w, -3.0f);
    CHECK(emg_window_mav(&w) == 3.0f && !emg_window_is_full(&w), "1 sample: MAV = |x|, not full");
    emg_window_reset(&w);
    for (int k = 0; k < 10; k++) emg_window_push(&w, 1.0f);
    CHECK(emg_window_is_full(&w) && emg_window_mav(&w) == 1.0f, "full window of 1s");
    for (int k = 0; k < 5; k++) emg_window_push(&w, 3.0f);
    CHECK_NEAR(emg_window_mav(&w), 2.0, 1e-6, "half-way through a 1 -> 3 step: MAV = 2");
    CHECK_NEAR(emg_window_rms(&w), sqrt((5 * 1.0 + 5 * 9.0) / 10.0), 1e-6, "half-way RMS = sqrt(5)");
    for (int k = 0; k < 5; k++) emg_window_push(&w, 3.0f);
    CHECK_NEAR(emg_window_mav(&w), 3.0, 1e-6, "after N samples the step is fully reflected");

    /* D3 non-finite input rejected without corrupting the state */
    CHECK_EQ(emg_window_push(&w, NAN), HAL_ERR_INVALID_ARG, "NaN rejected");
    CHECK_EQ(emg_window_push(&w, INFINITY), HAL_ERR_INVALID_ARG, "Inf rejected");
    CHECK_NEAR(emg_window_mav(&w), 3.0, 1e-6, "state unchanged after rejected input");

    /* D4 long-run accuracy with periodic resync: 200 000 pseudo-random values
     * of magnitude up to 1000. Compare against an exact recomputation. */
    emg_window_init(&w, buf, 64, 4096);
    {
        uint32_t s = 12345u;
        for (int k = 0; k < 200000; k++) {
            s = s * 1664525u + 1013904223u;
            emg_window_push(&w, (float)((double)(s >> 8) / 16777216.0 * 2000.0 - 1000.0));
        }
        double exact = 0.0;
        for (int i = 0; i < 64; i++) exact += fabs((double)buf[i]);
        exact /= 64.0;
        CHECK_NEAR(emg_window_mav(&w), exact, exact * 1e-6, "MAV after 200k pushes within 1e-6 relative of exact");
    }
    /* D5 cancellation guard: huge values then zeros -> sums return to ~0, never negative */
    emg_window_init(&w, buf, 16, 1000000);
    for (int k = 0; k < 16; k++) emg_window_push(&w, 1.0e8f);
    for (int k = 0; k < 16; k++) emg_window_push(&w, 0.0f);
    CHECK(emg_window_mav(&w) >= 0.0f && emg_window_mav(&w) < 1e-3f, "MAV returns to 0, never negative");
    CHECK(emg_window_rms(&w) >= 0.0f && emg_window_rms(&w) < 1.0f, "RMS returns to ~0 (no sqrt of negative)");
    emg_window_reset(&w);
    CHECK(emg_window_mav(&w) == 0.0f && emg_window_rms(&w) == 0.0f, "reset empties the window");
}

/* ================================================================== */
static emg_acq_record_t rec_of(int32_t counts, float v, uint8_t flags) {
    emg_acq_record_t r; memset(&r, 0, sizeof r);
    r.sample.raw_counts = counts; r.sample.voltage_mv = v; r.flags = flags;
    if (flags & EMG_ACQ_FLAG_STATUS_NOT_OK) r.sample.status = EMG_STATUS_DISCONNECTED;
    return r;
}

static void group_e_quality(void) {
    printf("[E] Signal quality\n");
    emg_quality_t q;
    emg_quality_config_t c = { 0, 4095, 0.5f, 5 };
    emg_acq_record_t r;

    emg_quality_config_t b = c; b.clip_low_counts = 4095;
    CHECK_EQ(emg_quality_init(&q, &b), HAL_ERR_INVALID_ARG, "clip_low >= clip_high");
    b = c; b.flatline_epsilon = -1.0f;
    CHECK_EQ(emg_quality_init(&q, &b), HAL_ERR_INVALID_ARG, "negative epsilon");
    b = c; b.flatline_samples = 1;
    CHECK_EQ(emg_quality_init(&q, &b), HAL_ERR_INVALID_ARG, "flatline_samples < 2");
    CHECK_EQ(emg_quality_init(&q, &c), HAL_OK, "init");

    r = rec_of(2000, 1.0f, 0);            CHECK_EQ(emg_quality_update(&q, &r), 0, "clean sample: no flags");
    r = rec_of(4095, 2.0f, 0);            CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_CLIPPED, "upper clip");
    r = rec_of(0, 3.0f, 0);               CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_CLIPPED, "lower clip");
    r = rec_of(2000, 4.0f, EMG_ACQ_FLAG_STATUS_NOT_OK);
    CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_HAL_STATUS, "HAL status reported");
    r = rec_of(2000, 5.0f, EMG_ACQ_FLAG_GAP_BEFORE);
    CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_MISSING, "missing samples");
    r = rec_of(2000, 6.0f, EMG_ACQ_FLAG_DUPLICATE_TS);
    CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_TIMESTAMP, "duplicate timestamp");
    r = rec_of(2000, 7.0f, EMG_ACQ_FLAG_OUT_OF_ORDER_TS);
    CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_TIMESTAMP, "out-of-order timestamp");
    r = rec_of(2000, NAN, EMG_ACQ_FLAG_NON_FINITE);
    CHECK_EQ(emg_quality_update(&q, &r), EMG_QUALITY_NON_FINITE, "NaN");

    /* Flat line: run length counts the first sample, so the 5th equal value triggers. */
    {
        uint8_t f[7];
        for (int k = 0; k < 7; k++) { r = rec_of(2000, 10.0f + 0.1f * (k % 2), 0); f[k] = emg_quality_update(&q, &r); }
        CHECK(f[3] == 0 && f[4] == EMG_QUALITY_FLATLINE && f[6] == EMG_QUALITY_FLATLINE,
              "flat line after 5 samples within epsilon 0.5");
        r = rec_of(2000, 20.0f, 0);
        CHECK_EQ(emg_quality_update(&q, &r), 0, "a real change ends the flat line");
        for (int k = 0; k < 3; k++) { r = rec_of(2000, 20.0f, 0); emg_quality_update(&q, &r); }
        r = rec_of(2000, INFINITY, EMG_ACQ_FLAG_NON_FINITE); emg_quality_update(&q, &r);
        r = rec_of(2000, 20.0f, 0);
        CHECK_EQ(emg_quality_update(&q, &r), 0, "a non-finite sample breaks the flat run");
    }
    CHECK(q.counters.clipped == 2 && q.counters.hal_status == 1 && q.counters.missing_events == 1 &&
          q.counters.timestamp_faults == 2 && q.counters.non_finite == 2, "counters");
    emg_quality_reset(&q);
    CHECK(q.counters.clipped == 0 && q.flat_run == 0, "reset clears counters and history");
}

/* ================================================================== */
static float s_wstore[EMG_PIPELINE_MAX_CHANNELS * 64];
static emg_pipeline_config_t raw_cfg(uint8_t channels) {
    emg_pipeline_config_t c; memset(&c, 0, sizeof c);
    c.mode = EMG_PROCESS_RAW; c.channel_count = channels; c.fs_hz = 1000.0;
    c.highpass_hz = 20.0; c.highpass_q = M_SQRT1_2;
    c.notch_enabled = true; c.notch_hz = 50.0; c.notch_q = 10.0;
    c.lowpass_hz = 350.0; c.lowpass_q = M_SQRT1_2;
    c.accept_near_nyquist = false; c.prime_on_first_sample = true;
    c.envelope_method = EMG_ENVELOPE_RMS; c.window_len = 50; c.resync_interval = 1000;
    c.window_storage = s_wstore; c.window_storage_len = (uint32_t)(sizeof s_wstore / sizeof s_wstore[0]);
    return c;
}

static void group_f_pipeline(void) {
    printf("[F] Pipeline\n");
    emg_pipeline_t p;
    emg_pipeline_config_t c;
    emg_pipeline_output_t o;

    c = raw_cfg(1); c.channel_count = 0;   CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "0 channels");
    c = raw_cfg(1); c.channel_count = 9;   CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_NOT_SUPPORTED, "9 channels");
    c = raw_cfg(1); c.mode = (emg_process_mode_t)7; CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "unknown mode");
    c = raw_cfg(1); c.fs_hz = 0;           CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_OUT_OF_RANGE, "fs 0");
    c = raw_cfg(1); c.highpass_hz = 400; c.lowpass_hz = 300;
    CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "highpass >= lowpass (empty band)");
    c = raw_cfg(1); c.window_len = 0;      CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "window 0");
    c = raw_cfg(8); c.window_storage_len = 8 * 50 - 1;
    CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "window storage too small");
    c = raw_cfg(1); c.notch_hz = 500;      CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_OUT_OF_RANGE, "notch at Nyquist");

    /* The provisional 20-450 Hz band at 1 kHz is NOT silently accepted. */
    c = raw_cfg(1); c.lowpass_hz = 450;
    CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_OUT_OF_RANGE, "450 Hz @ 1 kHz rejected without explicit acceptance");
    CHECK(p.design_warnings & EMG_BIQUAD_WARN_NEAR_NYQUIST, "rejection reports the near-Nyquist warning");
    c.accept_near_nyquist = true;
    CHECK_EQ(emg_pipeline_init(&p, &c), HAL_OK, "450 Hz accepted only with accept_near_nyquist = true");

    /* PRECONDITIONED must not carry RAW settings */
    memset(&c, 0, sizeof c); c.mode = EMG_PROCESS_PRECONDITIONED; c.channel_count = 1; c.fs_hz = 1000;
    CHECK_EQ(emg_pipeline_init(&p, &c), HAL_OK, "preconditioned minimal config");
    c.highpass_hz = 20;                    CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "preconditioned + high-pass rejected");
    c.highpass_hz = 0; c.notch_enabled = true; CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "preconditioned + notch rejected");
    c.notch_enabled = false; c.window_len = 50; CHECK_EQ(emg_pipeline_init(&p, &c), HAL_ERR_INVALID_ARG, "preconditioned + window rejected");
    c.window_len = 0;
    emg_pipeline_init(&p, &c);
    emg_pipeline_process(&p, 0, -0.5f, true, &o);
    CHECK(o.envelope == -0.5f && o.rectified == -0.5f && o.mav == 0.0f, "preconditioned: pass-through, NOT rectified");

    /* RAW: DC offset removed from the first sample thanks to priming */
    c = raw_cfg(1);
    emg_pipeline_init(&p, &c);
    emg_pipeline_process(&p, 0, 1650.0f, true, &o);
    CHECK_NEAR(o.filtered, 0.0, 1e-2, "primed: 1650 offset gives ~0 on the first sample");
    {
        float maxabs = 0;
        for (int n = 1; n < 1000; n++) { emg_pipeline_process(&p, 0, 1650.0f, true, &o); if (fabsf(o.filtered) > maxabs) maxabs = fabsf(o.filtered); }
        CHECK(maxabs < 1e-2f, "constant offset never leaks through (|y| < 0.01 for 1 s)");
    }

    /* RAW frequency behaviour: 100 Hz tone + 50 Hz interference + DC.
     * Expected steady RMS of a 100 Hz sine of amplitude 1 through HP*notch*LP:
     *   |H(100)| = |H_hp(100)| * |H_notch(100)| * |H_lp(100)|  (analytic), RMS = |H|/sqrt2.
     * The 50 Hz part is removed by the notch (|H_notch(50)| = 0). */
    {
        emg_biquad_coeffs_t hp, nt, lp;
        emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 20, M_SQRT1_2, &hp, NULL);
        emg_biquad_design(EMG_BIQUAD_NOTCH, 1000, 50, 10, &nt, NULL);
        emg_biquad_design(EMG_BIQUAD_LOWPASS, 1000, 350, M_SQRT1_2, &lp, NULL);
        double h = emg_biquad_magnitude(&hp, 1000, 100) * emg_biquad_magnitude(&nt, 1000, 100) * emg_biquad_magnitude(&lp, 1000, 100);
        emg_pipeline_init(&p, &c);
        for (int n = 0; n < 3000; n++) {
            float x = (float)(1650.0 + sin(2 * M_PI * 100 * n / 1000.0) + 0.5 * sin(2 * M_PI * 50 * n / 1000.0));
            emg_pipeline_process(&p, 0, x, true, &o);
        }
        /* window = 50 samples = exactly 5 periods of 100 Hz and 2.5 of 50 Hz */
        CHECK_NEAR(o.rms, h / sqrt(2.0), 0.01, "RAW: envelope RMS = |H(100 Hz)|/sqrt2; 50 Hz removed");
        CHECK(o.window_full && o.envelope == o.rms, "RMS envelope selected, window full");
    }

    /* Multi-channel independence: same tone, amplitudes 1 and 3 */
    c = raw_cfg(2);
    emg_pipeline_init(&p, &c);
    {
        emg_pipeline_output_t o0, o1;
        for (int n = 0; n < 3000; n++) {
            float s = (float)sin(2 * M_PI * 100 * n / 1000.0);
            emg_pipeline_process(&p, 0, s, true, &o0);
            emg_pipeline_process(&p, 1, 3.0f * s, true, &o1);
        }
        CHECK_NEAR(o1.rms / o0.rms, 3.0, 1e-3, "channel envelopes scale independently (ratio 3)");
        CHECK_EQ(emg_pipeline_process(&p, 2, 0.0f, true, &o0), HAL_ERR_INVALID_ARG, "channel index out of range");
        float before = o0.rms;
        for (int n = 0; n < 100; n++) emg_pipeline_process(&p, 1, 100.0f * (n % 2), true, &o1);
        emg_pipeline_process(&p, 0, (float)sin(2 * M_PI * 100 * 3000 / 1000.0), true, &o0);
        CHECK_NEAR(o0.rms, before, 0.02, "activity on channel 1 does not disturb channel 0");
    }

    /* Invalid samples are not processed */
    c = raw_cfg(1);
    emg_pipeline_init(&p, &c);
    for (int n = 0; n < 100; n++) emg_pipeline_process(&p, 0, (float)sin(n * 0.6), true, &o);
    {
        emg_pipeline_output_t last = o;
        emg_pipeline_process(&p, 0, 99.0f, false, &o);
        CHECK(!o.valid && o.filtered == last.filtered && o.envelope == last.envelope, "unusable sample: previous output held");
        emg_pipeline_process(&p, 0, NAN, true, &o);
        CHECK(!o.valid, "NaN rejected even if marked usable");
        CHECK(p.ch[0].skipped == 2 && p.ch[0].processed == 100, "processed / skipped counters");
    }
    /* Reset channel = fresh pipeline */
    {
        emg_pipeline_t fresh; emg_pipeline_output_t of;
        static float st2[64];
        emg_pipeline_config_t c2 = raw_cfg(1); c2.window_storage = st2; c2.window_storage_len = 64;
        emg_pipeline_init(&fresh, &c2);
        emg_pipeline_reset_channel(&p, 0);
        int same = 1;
        for (int n = 0; n < 300; n++) {
            float x = (float)(10.0 + sin(n * 0.3));
            emg_pipeline_process(&p, 0, x, true, &o);
            emg_pipeline_process(&fresh, 0, x, true, &of);
            if (o.filtered != of.filtered || o.envelope != of.envelope) same = 0;
        }
        CHECK(same, "reset_channel makes the channel identical to a fresh pipeline");
    }
    emg_pipeline_deinit(&p);
    CHECK_EQ(emg_pipeline_process(&p, 0, 1.0f, true, &o), HAL_ERR_NOT_INITIALIZED, "process after deinit");
    CHECK_EQ(emg_pipeline_reset_channel(&p, 0), HAL_ERR_NOT_INITIALIZED, "reset after deinit");
}

/* ================================================================== */
static void group_g_end_to_end(void) {
    printf("[G] End-to-end: synthetic -> mock -> HAL -> acquisition -> quality -> DSP\n");
    static const emg_synth_burst_t bursts[2] = { { 0.5, 0.5, 40.0f }, { 1.4, 0.4, 80.0f } };
    static const emg_synth_gap_t gaps[2] = { { 700, 5 }, { 1600, 2 } };
    emg_synth_config_t sc; memset(&sc, 0, sizeof sc);
    sc.fs_hz = 1000; sc.seed = 2026u; sc.dc_offset = 500.0f; sc.rest_noise_std = 2.0f;
    sc.bursts = bursts; sc.burst_count = 2; sc.ramp_s = 0.05;
    sc.mains_hz = 50; sc.mains_amp = 30.0f; sc.motion_hz = 1.0; sc.motion_amp = 20.0f; sc.hf_noise_std = 1.0f;
    sc.clip_enabled = true; sc.clip_low = 300.0f; sc.clip_high = 700.0f;
    sc.counts_offset = 0.0f; sc.counts_per_unit = 4095.0f / 1000.0f; sc.counts_max = 4095;
    sc.gaps = gaps; sc.gap_count = 2;

    /* Generator determinism and statistics */
    {
        emg_synth_t a, b; emg_synth_sample_t sa, sb; int same = 1;
        emg_synth_init(&a, &sc); emg_synth_init(&b, &sc);
        for (int n = 0; n < 2000; n++) { emg_synth_next(&a, &sa); emg_synth_next(&b, &sb); if (sa.value != sb.value) same = 0; }
        CHECK(same, "same seed -> identical sequence");
        emg_synth_config_t s2 = sc; s2.seed = 7u;
        emg_synth_init(&a, &sc); emg_synth_init(&b, &s2);
        emg_synth_next(&a, &sa); emg_synth_next(&b, &sb);
        CHECK(sa.value != sb.value, "different seed -> different sequence");
        emg_synth_config_t z = sc; z.seed = 0;
        CHECK(!emg_synth_init(&a, &z), "seed 0 rejected (xorshift fixed point)");
        /* Pure resting noise: std estimate error ~ sigma/sqrt(2n) = 0.5 % for n = 20000. */
        emg_synth_config_t r; memset(&r, 0, sizeof r);
        r.fs_hz = 1000; r.seed = 99u; r.rest_noise_std = 5.0f; r.counts_per_unit = 1; r.counts_max = 1000000;
        emg_synth_init(&a, &r);
        double s1 = 0, s2s = 0; const int n = 20000;
        for (int k = 0; k < n; k++) { emg_synth_next(&a, &sa); s1 += sa.value; s2s += (double)sa.value * sa.value; }
        double mean = s1 / n, sd = sqrt(s2s / n - mean * mean);
        CHECK_NEAR(sd, 5.0, 5.0 * 0.03, "resting noise std = 5 a.u. within 3 % (6 standard errors)");
        CHECK_NEAR(mean, 0.0, 0.2, "resting noise mean ~ 0 (6 standard errors = 0.21)");
    }

    /* Full path */
    emg_synth_t gen; emg_synth_init(&gen, &sc);
    hal_emg_register_driver(mock_emg_get_interface());
    mock_emg_reset();
    emg_acq_t acq; memset(&acq, 0, sizeof acq);
    static emg_acq_record_t ring[16];
    emg_acq_config_t ac; memset(&ac, 0, sizeof ac);
    ac.hal_config = hal_cfg(1000); ac.channel_count = 1; ac.timing_tolerance = 0.5f; ac.resync_samples = 3;
    ac.buffer = ring; ac.buffer_capacity = 16;
    CHECK_EQ(emg_acq_init(&acq, &ac), HAL_OK, "acquisition on mock");
    emg_quality_t q; emg_quality_config_t qc = { 0, 4095, 0.0f, 50 };
    emg_quality_init(&q, &qc);
    emg_pipeline_t p; emg_pipeline_config_t pc = raw_cfg(1);
    CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_OK, "pipeline");

    uint32_t generated = 0, missing = 0, clipped_gen = 0, usable = 0;
    float env_rest = 0, env_b1 = 0, env_b2 = 0;
    for (int n = 0; n < 2000; n++) {
        emg_synth_sample_t s; emg_synth_next(&gen, &s);
        if (s.missing) { mock_emg_skip_samples(1); missing++; continue; }
        mock_emg_inject_sample(s.counts, s.value, EMG_STATUS_OK);
        generated++; if (s.counts == 0 || s.counts == 4095) clipped_gen++;
        uint32_t got; emg_acq_poll(&acq, 1, &got);
        emg_acq_record_t rec; emg_acq_pop(&acq, &rec);
        emg_quality_update(&q, &rec);
        emg_pipeline_output_t o;
        bool ok = emg_acq_record_is_usable(&rec);
        if (ok) usable++;
        emg_pipeline_process(&p, 0, rec.sample.voltage_mv, ok, &o);
        if (n == 450) env_rest = o.envelope;   /* before burst 1 */
        if (n == 800) env_b1 = o.envelope;     /* inside burst 1 (flat part) */
        if (n == 1650) env_b2 = o.envelope;    /* inside burst 2 */
    }
    emg_acq_stats_t st; emg_acq_get_stats(&acq, &st);
    CHECK_EQ(st.samples_read, generated, "every injected sample read once");
    CHECK_EQ(st.missing_estimated, missing, "acquisition detected exactly the configured 7 missing samples");
    CHECK_EQ(st.gaps, 2u, "2 gaps detected");
    CHECK(st.duplicate_timestamps == 0 && st.out_of_order_timestamps == 0, "no timestamp faults from the fixed mock");
    CHECK_EQ(q.counters.clipped, clipped_gen, "quality CLIPPED count = generator clipping count");
    CHECK_EQ(usable, generated, "all delivered samples usable (status OK, finite, in range)");
    CHECK(env_b1 > 5.0f * env_rest && env_b2 > env_b1, "envelope: rest << burst 1 < burst 2");
    emg_acq_deinit(&acq);
}

/* ================================================================== */
/* H: regression tests for audit defects D-A .. D-E (2026-11-26).      */
/* Each failed against the pre-correction code (pre-fix probe: 12/12   */
/* behavioural checks failed); see docs/PHASE_1_VERIFICATION_AUDIT.md. */
/* Run the current script through a FRESH acquisition instance and pop every
 * record. All outputs are first filled with sentinel values (flags 0xFF,
 * index 0xFFFFFFFF, every statistic 0xFFFFFFFF), so a failed init/poll/pop
 * can never leave earlier state that satisfies a later assertion. Every
 * return code is asserted. Returns 1 only if init, poll (exactly `expect`
 * records), each pop, the final empty-pop and get_stats all behaved. */
static int acq_run_script(uint32_t fs, uint32_t expect, emg_acq_record_t *recs, emg_acq_stats_t *st, const char *what) {
    emg_acq_t acq; emg_acq_config_t c; uint32_t n = 0xFFFFFFFFu; int ok = 1;
    memset(&acq, 0, sizeof acq);
    memset(recs, 0xFF, sizeof(emg_acq_record_t) * expect);
    memset(st, 0xFF, sizeof *st);
    c = acq_cfg(fs, 64);
    if (emg_acq_init(&acq, &c) != HAL_OK) { ok = 0; printf("  [info] %s: init failed\n", what); }
    if (ok && (emg_acq_poll(&acq, expect, &n) != HAL_OK || n != expect)) { ok = 0; printf("  [info] %s: poll failed\n", what); }
    for (uint32_t i = 0; ok && i < expect; i++) if (emg_acq_pop(&acq, &recs[i]) != HAL_OK) ok = 0;
    if (ok) { emg_acq_record_t extra; if (emg_acq_pop(&acq, &extra) != HAL_ERR_TIMEOUT) ok = 0; }
    if (ok && emg_acq_get_stats(&acq, st) != HAL_OK) ok = 0;
    if (acq.initialized) emg_acq_deinit(&acq);
    CHECK(ok, what);
    return ok;
}

/* ================================================================== */
static void group_h_audit_regressions(void) {
    printf("[H] Audit regressions D-A .. D-E\n");

    /* ---------------- D-A: numeric overflow in the pipeline ------------ */
    {
        const float extreme[4] = { FLT_MAX, 3.0e38f, -FLT_MAX, -3.0e38f };
        for (int k = 0; k < 4; k++) {
            emg_pipeline_t p; emg_pipeline_output_t o; emg_pipeline_config_t c = raw_cfg(1);
            memset(&o, 0xFF, sizeof o);
            CHECK_EQ(emg_pipeline_init(&p, &c), HAL_OK, "D-A: pipeline init");
            for (int n = 0; n < 100; n++) emg_pipeline_process(&p, 0, (float)sin(n * 0.3), true, &o);
            CHECK(o.valid && p.ch[0].numeric_faults == 0u, "D-A: healthy before the extreme sample");
            CHECK_EQ(emg_pipeline_process(&p, 0, extreme[k], true, &o), HAL_OK, "D-A: process returns HAL_OK on a numeric fault");
            CHECK(!o.valid && o.numeric_fault, "D-A: extreme finite input -> invalid + numeric_fault");
            CHECK(o.filtered == 0.0f && o.envelope == 0.0f && o.mav == 0.0f && o.rms == 0.0f,
                  "D-A: no stale value returned on a numeric fault");
            CHECK_EQ(p.ch[0].numeric_faults, 1u, "D-A: numeric fault counted");
            emg_pipeline_process(&p, 0, 0.0f, false, &o);
            CHECK(!o.valid && o.envelope == 0.0f, "D-A: later invalid sample does not resurrect a stale envelope");
            emg_pipeline_process(&p, 0, 0.5f, true, &o);
            CHECK(o.valid && p.ch[0].window.count == 1u, "D-A: next usable sample restarts the channel (window count 1)");
            int lie = 0;
            for (int n = 0; n < 2000; n++) {
                emg_pipeline_process(&p, 0, (float)sin(n * 0.3), true, &o);
                if (o.valid && (!isfinite(o.filtered) || !isfinite(o.envelope))) lie = 1;
            }
            CHECK(!lie, "D-A: no non-finite value is ever reported as valid");
            CHECK(o.valid && isfinite(o.filtered) && o.envelope > 0.1f && o.envelope < 2.0f,
                  "D-A: channel returns to normal finite output (unit sine envelope)");
        }
        /* Unrelated channel: bit-identical to a channel that never saw the fault. */
        {
            emg_pipeline_t p2, ref; emg_pipeline_output_t o0, o1, orf;
            static float s2[128], sr[64];
            emg_pipeline_config_t c2 = raw_cfg(2); c2.window_storage = s2; c2.window_storage_len = 128;
            emg_pipeline_config_t cr = raw_cfg(1); cr.window_storage = sr; cr.window_storage_len = 64;
            CHECK_EQ(emg_pipeline_init(&p2, &c2), HAL_OK, "D-A: 2-channel pipeline init");
            CHECK_EQ(emg_pipeline_init(&ref, &cr), HAL_OK, "D-A: reference pipeline init");
            int same = 1;
            for (int n = 0; n < 3000; n++) {
                float x = (float)(10.0 + sin(n * 0.37));
                emg_pipeline_process(&p2, 0, (n % 500 == 250) ? FLT_MAX : x, true, &o0);
                emg_pipeline_process(&p2, 1, x, true, &o1);
                emg_pipeline_process(&ref, 0, x, true, &orf);
                if (o1.filtered != orf.filtered || o1.envelope != orf.envelope || !o1.valid) same = 0;
            }
            CHECK(same, "D-A: faults on channel 0 leave channel 1 bit-identical to an unaffected pipeline");
            CHECK(p2.ch[0].numeric_faults == 6u && p2.ch[1].numeric_faults == 0u, "D-A: 6 faults on ch0, none on ch1");
        }
        /* Large values that do not overflow are processed normally. */
        {
            emg_pipeline_t p; emg_pipeline_output_t o; emg_pipeline_config_t c = raw_cfg(1);
            memset(&o, 0, sizeof o);
            CHECK_EQ(emg_pipeline_init(&p, &c), HAL_OK, "D-A: pipeline init (1e30 case)");
            for (int n = 0; n < 100; n++) emg_pipeline_process(&p, 0, (float)sin(n * 0.3), true, &o);
            memset(&o, 0, sizeof o);   /* valid must come from this call, not from earlier output */
            emg_pipeline_process(&p, 0, 1.0e30f, true, &o);
            CHECK(o.valid && !o.numeric_fault && p.ch[0].numeric_faults == 0u, "D-A: 1e30 processed without a false fault");
        }
    }

    /* ---------------- D-B: timestamp re-synchronisation ---------------- */
    {
        emg_acq_t acq; emg_acq_config_t c; emg_acq_record_t R[16]; emg_acq_stats_t st;
        hal_emg_register_driver(&FAKE);

        /* configuration range (each init on a fresh, zeroed instance) */
        memset(&acq, 0, sizeof acq);
        c = acq_cfg(1000, 64); c.resync_samples = 0; CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "D-B: resync_samples 0 rejected");
        CHECK(!acq.initialized, "D-B: rejected init leaves the instance uninitialised");
        c.resync_samples = 1; CHECK_EQ(emg_acq_init(&acq, &c), HAL_ERR_INVALID_ARG, "D-B: resync_samples 1 rejected (never accept a single backward sample)");
        c.resync_samples = 2; s_script_len = 0;
        CHECK_EQ(emg_acq_init(&acq, &c), HAL_OK, "D-B: resync_samples 2 (minimum) accepted");
        CHECK_EQ(emg_acq_deinit(&acq), HAL_OK, "D-B: deinit");
        c.resync_samples = 255;
        CHECK_EQ(emg_acq_init(&acq, &c), HAL_OK, "D-B: resync_samples 255 accepted");
        CHECK_EQ(emg_acq_deinit(&acq), HAL_OK, "D-B: deinit");

        /* 1. single backward glitch: rejected, no resync, stream continues */
        s_script_len = 0;
        script_add(0, 1, 1, EMG_STATUS_OK); script_add(1000, 1, 1, EMG_STATUS_OK); script_add(2000, 1, 1, EMG_STATUS_OK);
        script_add(1500, 1, 1, EMG_STATUS_OK);
        script_add(3000, 1, 1, EMG_STATUS_OK); script_add(4000, 1, 1, EMG_STATUS_OK);
        if (acq_run_script(1000, 6, R, &st, "D-B1: init/poll/pop/stats all succeed")) {
            CHECK(R[3].flags == EMG_ACQ_FLAG_OUT_OF_ORDER_TS && R[4].flags == 0 && R[5].flags == 0 && st.timestamp_resyncs == 0,
                  "D-B: single backward sample rejected; no resync; stream continues");
        }

        /* 2. several backward samples with inconsistent spacing: never resync */
        s_script_len = 0;
        for (uint64_t i = 0; i < 5; i++) script_add(10000 + 1000 * i, 1, 1, EMG_STATUS_OK);
        script_add(100, 1, 1, EMG_STATUS_OK); script_add(700, 1, 1, EMG_STATUS_OK); script_add(250, 1, 1, EMG_STATUS_OK);
        script_add(2900, 1, 1, EMG_STATUS_OK); script_add(3000, 1, 1, EMG_STATUS_OK); script_add(50, 1, 1, EMG_STATUS_OK);
        if (acq_run_script(1000, 11, R, &st, "D-B2: init/poll/pop/stats all succeed")) {
            CHECK(st.timestamp_resyncs == 0 && st.out_of_order_timestamps == 6, "D-B: inconsistent backward samples never resync");
        }

        /* 3. genuine timer restart to 0, then normal acquisition and a real gap */
        s_script_len = 0;
        for (uint64_t i = 0; i < 5; i++) script_add(100000 + 1000 * i, 1, 1, EMG_STATUS_OK);
        for (uint64_t i = 0; i < 10; i++) script_add(1000 * i, 1, 1, EMG_STATUS_OK);   /* restart */
        script_add(11000, 1, 1, EMG_STATUS_OK);                                        /* one sample lost */
        if (acq_run_script(1000, 16, R, &st, "D-B3: init/poll/pop/stats all succeed")) {
            int ok_idx = 1, usable_after = 0;
            for (uint32_t i = 0; i < 16; i++) { if (R[i].index != i) ok_idx = 0; if (i >= 8 && emg_acq_record_is_usable(&R[i])) usable_after++; }
            CHECK(R[5].flags == EMG_ACQ_FLAG_OUT_OF_ORDER_TS && R[6].flags == EMG_ACQ_FLAG_OUT_OF_ORDER_TS,
                  "D-B: first 2 samples after restart rejected (not accepted immediately)");
            CHECK_EQ(R[7].flags, EMG_ACQ_FLAG_OUT_OF_ORDER_TS | EMG_ACQ_FLAG_RESYNC, "D-B: 3rd consistent sample re-anchors (RESYNC flag)");
            CHECK(usable_after == 8 && st.timestamp_resyncs == 1, "D-B: acquisition resumes after re-anchoring");
            CHECK(R[15].flags == EMG_ACQ_FLAG_GAP_BEFORE && R[15].missing_before == 1, "D-B: gaps on the new timeline still detected");
            CHECK(st.missing_estimated == 1u, "D-B: discontinuity itself not counted as missing samples");
            CHECK(ok_idx, "D-B: acquisition indices continuous through recovery");
        }

        /* 4. 32-bit microsecond timer wrap-around reported by a driver */
        s_script_len = 0;
        {
            const uint64_t base = 4294967296ULL - 2500ULL;
            for (uint64_t i = 0; i < 3; i++) script_add(base + 1000 * i, 1, 1, EMG_STATUS_OK);
            for (uint64_t i = 3; i < 9; i++) script_add((base + 1000 * i) & 0xFFFFFFFFULL, 1, 1, EMG_STATUS_OK);
        }
        if (acq_run_script(1000, 9, R, &st, "D-B4: init/poll/pop/stats all succeed")) {
            int usable = 0; for (int i = 6; i < 9; i++) usable += emg_acq_record_is_usable(&R[i]);
            CHECK(st.timestamp_resyncs == 1 && usable == 3 && R[5].flags == (EMG_ACQ_FLAG_OUT_OF_ORDER_TS | EMG_ACQ_FLAG_RESYNC),
                  "D-B: 32-bit timer wrap recovered after 3 consistent samples");
        }

        /* 5. KNOWN LIMITATION (review 2026-11-26), NOT a fix: a replayed block of
         * old, evenly spaced samples is indistinguishable from a timer restart by
         * timestamps alone. The replayed samples are rejected (OUT_OF_ORDER), but
         * the 3rd one re-anchors the timeline in the past, so the next LIVE sample
         * (10000) is reported as a gap with 2 INVENTED missing samples. This test
         * pins the current behaviour so that any change is noticed; it does not
         * claim the ambiguity is solved (see SIGNAL_PROCESSING.md 5.1). */
        s_script_len = 0;
        for (uint64_t i = 0; i < 10; i++) script_add(1000 * i, 1, 1, EMG_STATUS_OK);   /* live 0..9000 */
        script_add(5000, 1, 1, EMG_STATUS_OK); script_add(6000, 1, 1, EMG_STATUS_OK); script_add(7000, 1, 1, EMG_STATUS_OK);
        script_add(10000, 1, 1, EMG_STATUS_OK);                                          /* next live */
        if (acq_run_script(1000, 14, R, &st, "D-B5 (replay limitation): init/poll/pop/stats all succeed")) {
            CHECK(R[10].flags == EMG_ACQ_FLAG_OUT_OF_ORDER_TS && R[11].flags == EMG_ACQ_FLAG_OUT_OF_ORDER_TS &&
                  R[12].flags == (EMG_ACQ_FLAG_OUT_OF_ORDER_TS | EMG_ACQ_FLAG_RESYNC),
                  "D-B limitation: replayed samples rejected; 3rd replayed sample falsely re-anchors");
            CHECK(R[13].flags == EMG_ACQ_FLAG_GAP_BEFORE && R[13].missing_before == 2 && emg_acq_record_is_usable(&R[13]),
                  "D-B limitation: next live sample usable but reported with 2 invented missing samples");
            CHECK(st.timestamp_resyncs == 1 && st.gaps == 1 && st.missing_estimated == 2 && st.samples_valid == 11,
                  "D-B limitation: statistics distorted by the false re-anchor (documented)");
        }
    }

    /* ---------------- D-C: 64-bit mock index ---------------------------- */
    {
        emg_config_t c; emg_sample_t s;
        hal_emg_register_driver(mock_emg_get_interface());
        mock_emg_reset();
        c = hal_cfg(1000); CHECK_EQ(hal_emg_init(&c), HAL_OK, "D-C: HAL init 1 kHz");
        mock_emg_skip_samples(4294967295u);                        /* index 2^32 - 1 */
        hal_emg_read_sample(&s); CHECK_EQ(s.timestamp_us, 4294967295000ULL, "D-C: index 2^32-1 -> 4294967295000 us");
        hal_emg_read_sample(&s); CHECK_EQ(s.timestamp_us, 4294967296000ULL, "D-C: index 2^32 does not wrap");
        mock_emg_inject_sample(7, 7.0f, EMG_STATUS_OK);
        hal_emg_read_sample(&s); CHECK(s.timestamp_us == 4294967297000ULL && s.raw_counts == 7, "D-C: injected sample sequenced past 2^32");
        hal_emg_deinit();

        /* Long run at 333 Hz: index = 333 * 2^40 -> exactly 2^40 seconds (q*1e6 path).
         * Next sample: + floor(1e6/333) = + 3003 us (remainder path). */
        mock_emg_reset(); c = hal_cfg(333); CHECK_EQ(hal_emg_init(&c), HAL_OK, "D-C: HAL init 333 Hz");
        {
            uint64_t remaining = 333ULL << 40;
            while (remaining > 0) {
                uint32_t step = remaining > 0xFFFFFFFFULL ? 0xFFFFFFFFu : (uint32_t)remaining;
                mock_emg_skip_samples(step); remaining -= step;
            }
        }
        hal_emg_read_sample(&s); CHECK_EQ(s.timestamp_us, 1099511627776000000ULL, "D-C: 333 Hz index 333*2^40 -> 2^40 s exactly");
        hal_emg_read_sample(&s); CHECK_EQ(s.timestamp_us, 1099511627776003003ULL, "D-C: next sample +3003 us, no overflow");
        hal_emg_deinit();

        /* Acquisition across the old 2^32 boundary: no lock-out (D-B + D-C). */
        {
            emg_acq_t acq; memset(&acq, 0, sizeof acq); emg_acq_stats_t st; uint32_t n = 0;
            memset(&st, 0xFF, sizeof st);
            emg_acq_config_t ac = acq_cfg(1000, 64);
            mock_emg_reset(); CHECK_EQ(emg_acq_init(&acq, &ac), HAL_OK, "D-C: acquisition init");
            mock_emg_skip_samples(4294967290u);
            CHECK(emg_acq_poll(&acq, 40, &n) == HAL_OK && n == 40u, "D-C: 40 samples read across 2^32");
            CHECK_EQ(emg_acq_get_stats(&acq, &st), HAL_OK, "D-C: stats read");
            /* The skip happens before the first read, so the first sample simply anchors: no gap. */
            CHECK(st.out_of_order_timestamps == 0 && st.samples_valid == 40 && st.gaps == 0 && st.timestamp_resyncs == 0,
                  "D-C: acquisition across index 2^32 stays in order (no backward jump, no resync)");
            emg_acq_deinit(&acq);
        }

        /* Saturation at UINT64_MAX (1 Hz so the boundary is reachable quickly).
         * q = index/fs; the conversion saturates once q*1e6 + 1e6 would exceed
         * UINT64_MAX, i.e. q > (UINT64_MAX - 1e6) / 1e6 = 18446744073708 (integer).
         * Index ...707 -> ...707 000 000 us; ...708 -> ...708 000 000 us (last exact);
         * ...709 -> UINT64_MAX (saturated); every later sample -> UINT64_MAX. */
        {
            emg_acq_t acq; memset(&acq, 0, sizeof acq); emg_acq_stats_t st; uint32_t n = 0;
            emg_acq_record_t R[4]; memset(R, 0xFF, sizeof R); memset(&st, 0xFF, sizeof st);
            emg_acq_config_t ac = acq_cfg(1, 64);
            hal_emg_register_driver(mock_emg_get_interface());
            mock_emg_reset();
            CHECK_EQ(emg_acq_init(&acq, &ac), HAL_OK, "D-C: acquisition init at 1 Hz");
            uint64_t remaining = 18446744073707ULL;
            while (remaining > 0) {
                uint32_t step = remaining > 0xFFFFFFFFULL ? 0xFFFFFFFFu : (uint32_t)remaining;
                mock_emg_skip_samples(step); remaining -= step;
            }
            CHECK(emg_acq_poll(&acq, 4, &n) == HAL_OK && n == 4u, "D-C: 4 samples read at the saturation boundary");
            int pops = 1; for (int i = 0; i < 4; i++) if (emg_acq_pop(&acq, &R[i]) != HAL_OK) pops = 0;
            CHECK(pops && emg_acq_get_stats(&acq, &st) == HAL_OK, "D-C: records and stats read");
            CHECK(R[0].sample.timestamp_us == 18446744073707000000ULL && R[1].sample.timestamp_us == 18446744073708000000ULL,
                  "D-C: last exact timestamps before saturation");
            CHECK(R[2].sample.timestamp_us == UINT64_MAX && R[3].sample.timestamp_us == UINT64_MAX, "D-C: saturates at UINT64_MAX");
            /* Existing acquisition contract: the saturating step is a forward jump of
             * 1 551 615 us (> 1.5 periods) -> GAP; identical later timestamps -> DUPLICATE (rejected). */
            CHECK(R[1].flags == 0 && R[2].flags == EMG_ACQ_FLAG_GAP_BEFORE && R[3].flags == EMG_ACQ_FLAG_DUPLICATE_TS &&
                  !emg_acq_record_is_usable(&R[3]), "D-C: after saturation, repeated UINT64_MAX is rejected as DUPLICATE");
            emg_acq_deinit(&acq);
        }
    }

    /* ---------------- D-D: sampling-rate limit -------------------------- */
    {
        emg_config_t c; emg_sample_t s;
        hal_emg_register_driver(mock_emg_get_interface());
        c = hal_cfg(1000000); CHECK_EQ(hal_emg_init(&c), HAL_OK, "D-D: mock accepts exactly 1 MHz");
        {
            int dup = 0; uint64_t prev = 0;
            for (int i = 0; i < 1000; i++) { hal_emg_read_sample(&s); if (i && s.timestamp_us == prev) dup++; prev = s.timestamp_us; }
            CHECK_EQ(dup, 0, "D-D: 1 MHz has distinct microsecond timestamps");
        }
        hal_emg_deinit();
        c = hal_cfg(1000001);    CHECK_EQ(hal_emg_init(&c), HAL_ERR_OUT_OF_RANGE, "D-D: mock rejects 1 000 001 Hz");
        c = hal_cfg(0xFFFFFFFFu); CHECK_EQ(hal_emg_init(&c), HAL_ERR_OUT_OF_RANGE, "D-D: mock rejects UINT32_MAX Hz");
        c = hal_cfg(0);          CHECK_EQ(hal_emg_init(&c), HAL_ERR_INVALID_ARG, "D-D: mock rejects 0 Hz");

        emg_acq_t acq; memset(&acq, 0, sizeof acq); emg_acq_config_t ac;
        ac = acq_cfg(1000000, 8); CHECK_EQ(emg_acq_init(&acq, &ac), HAL_OK, "D-D: acquisition accepts 1 MHz");
        CHECK_EQ(emg_acq_deinit(&acq), HAL_OK, "D-D: deinit");
        ac = acq_cfg(1000001, 8);     CHECK_EQ(emg_acq_init(&acq, &ac), HAL_ERR_OUT_OF_RANGE, "D-D: acquisition rejects 1 000 001 Hz");
        ac = acq_cfg(0xFFFFFFFFu, 8); CHECK_EQ(emg_acq_init(&acq, &ac), HAL_ERR_OUT_OF_RANGE, "D-D: acquisition rejects UINT32_MAX Hz");
        ac = acq_cfg(0, 8);           CHECK_EQ(emg_acq_init(&acq, &ac), HAL_ERR_INVALID_ARG, "D-D: acquisition rejects 0 Hz");
        CHECK(!acq.initialized, "D-D: rejected acquisition configs leave the instance uninitialised");

        /* HAL dispatcher (review follow-up): rejects > 1 MHz BEFORE the driver is called. */
        {
            uint32_t calls;
            hal_emg_register_driver(&FAKE);
            calls = s_fake_init_calls; c = hal_cfg(2000000);
            CHECK_EQ(hal_emg_init(&c), HAL_ERR_OUT_OF_RANGE, "D-D: hal_emg_init rejects 2 MHz");
            CHECK_EQ(s_fake_init_calls, calls, "D-D: rejected rate never reaches the driver");
            c = hal_cfg(0xFFFFFFFFu);
            CHECK_EQ(hal_emg_init(&c), HAL_ERR_OUT_OF_RANGE, "D-D: hal_emg_init rejects UINT32_MAX");
            c = hal_cfg(1000000);
            CHECK_EQ(hal_emg_init(&c), HAL_OK, "D-D: hal_emg_init passes exactly 1 MHz to the driver");
            CHECK_EQ(s_fake_init_calls, calls + 1u, "D-D: driver called once for the accepted rate");
            hal_emg_deinit();
            hal_emg_register_driver(mock_emg_get_interface());
        }

        emg_pipeline_t p; emg_pipeline_config_t pc;
        /* Band edges scaled to 1 MHz. With the demo band, the 50 Hz notch with Q = 10
         * (f0/fs = 5e-5) fails the stability check after float rounding (the D-E effect)
         * and is rejected; the 20 Hz high-pass at 1 MHz designs successfully. So the
         * notch is disabled and the edges are scaled to 2 kHz / 300 kHz here. */
        pc = raw_cfg(1); pc.fs_hz = 1000000.0; pc.highpass_hz = 2000.0; pc.lowpass_hz = 300000.0; pc.notch_enabled = false;
        CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_OK, "D-D: pipeline accepts 1 MHz");
        {
            emg_biquad_coeffs_t co;
            CHECK_EQ(emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000000.0, 20.0, M_SQRT1_2, &co, NULL), HAL_OK,
                     "D-D/D-E: HP 20 Hz at 1 MHz designs (stable)");
            CHECK_EQ(emg_biquad_design(EMG_BIQUAD_NOTCH, 1000000.0, 50.0, 10.0, &co, NULL), HAL_ERR_OUT_OF_RANGE,
                     "D-D/D-E: notch 50 Hz Q10 at 1 MHz fails the stability check");
            pc = raw_cfg(1); pc.fs_hz = 1000000.0;
            CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D/D-E: demo band at 1 MHz rejected (notch stage)");
        }
        pc = raw_cfg(1); pc.fs_hz = 1000001.0; CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D: pipeline rejects > 1 MHz");
        pc = raw_cfg(1); pc.fs_hz = NAN;       CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D: pipeline rejects NaN fs");
        pc = raw_cfg(1); pc.fs_hz = INFINITY;  CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D: pipeline rejects +Inf fs");
        pc = raw_cfg(1); pc.fs_hz = -INFINITY; CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D: pipeline rejects -Inf fs");
        pc = raw_cfg(1); pc.fs_hz = 0.0;       CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D: pipeline rejects 0 fs");
        pc = raw_cfg(1); pc.fs_hz = -1000.0;   CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_ERR_OUT_OF_RANGE, "D-D: pipeline rejects negative fs");

        system_config_t sc;
        CHECK_EQ(system_config_get_default(&sc), HAL_OK, "D-D: default system config");
        sc.emg.sampling_rate_hz = 1000000;     CHECK_EQ(system_config_validate(&sc), HAL_OK, "D-D: system config accepts 1 MHz");
        sc.emg.sampling_rate_hz = 1000001;     CHECK_EQ(system_config_validate(&sc), HAL_ERR_OUT_OF_RANGE, "D-D: system config rejects > 1 MHz");
        sc.emg.sampling_rate_hz = 0xFFFFFFFFu; CHECK_EQ(system_config_validate(&sc), HAL_ERR_OUT_OF_RANGE, "D-D: system config rejects UINT32_MAX");
        sc.emg.sampling_rate_hz = 0;           CHECK_EQ(system_config_validate(&sc), HAL_ERR_OUT_OF_RANGE, "D-D: system config rejects 0 Hz");
    }

    /* ---------------- D-E: low-frequency warning ------------------------ */
    {
        emg_biquad_coeffs_t a, b; uint8_t w = 0;
        CHECK_EQ(emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 0.05, M_SQRT1_2, &a, &w), HAL_OK, "D-E: 0.05 Hz still designs (warning, not error)");
        CHECK(w & EMG_BIQUAD_WARN_LOW_FREQUENCY, "D-E: 0.05 Hz @ 1 kHz warned");
        emg_biquad_design_ex(EMG_BIQUAD_HIGHPASS, 1000, 0.05, M_SQRT1_2, 0.0, &b, &w);
        CHECK(memcmp(&a, &b, sizeof a) == 0 && w == 0, "D-E: warning never changes coefficients; fraction 0 disables it");
        CHECK_EQ(emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 0.001, M_SQRT1_2, &a, &w), HAL_OK, "D-E: 0.001 Hz designs");
        CHECK(w & EMG_BIQUAD_WARN_LOW_FREQUENCY, "D-E: 0.001 Hz @ 1 kHz warned");
        emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 1.0, M_SQRT1_2, &a, &w);
        CHECK(!(w & EMG_BIQUAD_WARN_LOW_FREQUENCY), "D-E: 1 Hz = 0.001 fs exactly: not warned (strict <)");
        emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 0.999, M_SQRT1_2, &a, &w);
        CHECK(w & EMG_BIQUAD_WARN_LOW_FREQUENCY, "D-E: 0.999 Hz warned");
        emg_biquad_design_ex(EMG_BIQUAD_HIGHPASS, 1000, 5.0, M_SQRT1_2, 0.01, &a, &w);
        CHECK(w & EMG_BIQUAD_WARN_LOW_FREQUENCY, "D-E: configurable threshold (0.01 fs) warns at 5 Hz");
        CHECK_EQ(emg_biquad_design_ex(EMG_BIQUAD_HIGHPASS, 1000, 5.0, M_SQRT1_2, -0.1, &a, &w), HAL_ERR_INVALID_ARG, "D-E: negative fraction rejected");
        CHECK_EQ(emg_biquad_design_ex(EMG_BIQUAD_HIGHPASS, 1000, 5.0, M_SQRT1_2, 0.5, &a, &w), HAL_ERR_INVALID_ARG, "D-E: fraction 0.5 rejected");
        CHECK_EQ(emg_biquad_design_ex(EMG_BIQUAD_HIGHPASS, 1000, 5.0, M_SQRT1_2, NAN, &a, &w), HAL_ERR_INVALID_ARG, "D-E: NaN fraction rejected");
        /* Independent accuracy (bilinear-transform reference evaluated in double on the
         * exact float32 coefficients, audit run 2026-11-26):
         *   0.05 Hz, Q 0.7071: |H(f0)| = 0.699597 vs ideal 0.707107 (1.06 % off)
         *   0.001 Hz, Q 100 : |H(f0)| = 0.000663 vs ideal 100 (response destroyed)
         *   20 Hz           : error 1.4e-7.  The warning marks exactly this degradation. */
        emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 0.05, M_SQRT1_2, &a, NULL);
        CHECK_NEAR(emg_biquad_magnitude(&a, 1000, 0.05), 0.699597, 2e-6, "D-E: 0.05 Hz |H(f0)| = 0.699597 (independent reference), not 0.7071");
        emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 0.001, 100.0, &a, NULL);
        CHECK(emg_biquad_magnitude(&a, 1000, 0.001) < 1.0, "D-E: 0.001 Hz Q=100 float design misses its ideal peak of 100 (numerically unsuitable)");
        emg_biquad_design(EMG_BIQUAD_HIGHPASS, 1000, 20.0, M_SQRT1_2, &a, NULL);
        CHECK_NEAR(emg_biquad_magnitude(&a, 1000, 20.0), M_SQRT1_2, 1e-6, "D-E: 20 Hz (no warning) accurate to 1e-6");
        /* Pipeline: warning recorded, design not rejected. */
        emg_pipeline_t p; emg_pipeline_config_t pc = raw_cfg(1); pc.highpass_hz = 0.05;
        CHECK_EQ(emg_pipeline_init(&p, &pc), HAL_OK, "D-E: pipeline accepts a low-frequency high-pass");
        CHECK(p.design_warnings & EMG_BIQUAD_WARN_LOW_FREQUENCY, "D-E: pipeline records the low-frequency warning");
    }
}

/* Usage: test_emg_processing.exe [GROUPS]   e.g. "H" or "ADH"; default: all groups.
 * Running a single group demonstrates that it does not depend on state left
 * by earlier groups. */
int main(int argc, char **argv) {
    const char *sel = (argc > 1) ? argv[1] : "ABCDEFGH";
    printf("EMG PROCESSING MODULE TESTS (real C implementation)\n");
    if (strchr(sel, 'A')) group_a_mock_timestamps();
    if (strchr(sel, 'B')) group_b_acquisition();
    if (strchr(sel, 'C')) group_c_biquad();
    if (strchr(sel, 'D')) group_d_envelope();
    if (strchr(sel, 'E')) group_e_quality();
    if (strchr(sel, 'F')) group_f_pipeline();
    if (strchr(sel, 'G')) group_g_end_to_end();
    if (strchr(sel, 'H')) group_h_audit_regressions();
    printf("CHECKS: %d  PASSED: %d  FAILED: %d\n", s_pass + s_fail, s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
