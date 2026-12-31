/**
 * @file    emg_demo.c
 * @module  EMG Processing (MOD-03): demonstration program
 * @brief   Runs SYNTHETIC EMG through the REAL chain:
 *            emg_synth -> mock_emg_inject_sample() -> hal_emg (real HAL)
 *            -> emg_acq (acquisition) -> emg_quality -> emg_pipeline (DSP)
 *          and prints a summary for six demonstrations:
 *            1 resting signal        4 rectified signal
 *            2 activation bursts     5 smoothed envelope
 *            3 noisy vs filtered     6 MAV vs RMS
 *          plus a fault-injection record (clipping + missing samples).
 *
 * ALL VALUES ARE ARBITRARY SYNTHETIC UNITS (a.u.), NOT human measurements.
 *
 * Usage: emg_demo.exe [output_dir]
 *   If output_dir is given, writes emg_demo_rest.csv and emg_demo_activity.csv
 *   there (one row per sample) for plotting.
 * Expected output: modules/emg_processing/expected_output/
 */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "hal/hal_emg.h"
#include "mock/mock_emg.h"
#include "emg/emg_acquisition.h"
#include "emg/emg_quality.h"
#include "emg/emg_pipeline.h"
#include "emg_synth.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT1_2
#define M_SQRT1_2 0.70710678118654752440
#endif

#define FS        1000.0
#define N_REST    1000
#define N_ACT     3000
#define WINDOW    100   /* 100 ms MAV/RMS window */

typedef struct {
    float raw[N_ACT], filt[N_ACT], rect[N_ACT], mav[N_ACT], rms[N_ACT];
    uint8_t valid[N_ACT], qflags[N_ACT];
    uint32_t n;
    emg_acq_stats_t acq;
    emg_quality_counters_t q;
} record_t;

static float s_window[WINDOW];
static emg_acq_record_t s_ring[8];
static record_t s_rest, s_act, s_fault;

static emg_pipeline_config_t pipeline_cfg(void) {
    emg_pipeline_config_t c; memset(&c, 0, sizeof c);
    c.mode = EMG_PROCESS_RAW; c.channel_count = 1; c.fs_hz = FS;
    c.highpass_hz = 20.0; c.highpass_q = M_SQRT1_2;
    c.notch_enabled = true; c.notch_hz = 50.0; c.notch_q = 10.0;
    c.lowpass_hz = 350.0; c.lowpass_q = M_SQRT1_2;
    c.accept_near_nyquist = false; c.prime_on_first_sample = true;
    c.envelope_method = EMG_ENVELOPE_RMS; c.window_len = WINDOW; c.resync_interval = 1000;
    c.window_storage = s_window; c.window_storage_len = WINDOW;
    return c;
}

/* Run one synthetic record through mock -> HAL -> acquisition -> quality -> pipeline. */
static int run(const emg_synth_config_t *sc, uint32_t n_samples, record_t *out) {
    emg_synth_t gen;
    emg_acq_t acq; memset(&acq, 0, sizeof acq);
    emg_acq_config_t ac; memset(&ac, 0, sizeof ac);
    emg_quality_t q; emg_quality_config_t qc = { 0, 4095, 0.0f, 50 };
    emg_pipeline_t p; emg_pipeline_config_t pc = pipeline_cfg();
    emg_pipeline_output_t o; memset(&o, 0, sizeof o);

    if (!emg_synth_init(&gen, sc)) return 1;
    mock_emg_reset();
    ac.hal_config.mode = EMG_MODE_RAW_DIFFERENTIAL; ac.hal_config.sampling_rate_hz = (uint32_t)FS;
    ac.hal_config.adc_resolution_bits = 12; ac.hal_config.reference_voltage_mv = 3300.0f;
    ac.channel_count = 1; ac.timing_tolerance = 0.5f; ac.resync_samples = 3; ac.buffer = s_ring; ac.buffer_capacity = 8;
    if (emg_acq_init(&acq, &ac) != HAL_OK) return 2;
    if (emg_quality_init(&q, &qc) != HAL_OK) return 3;
    if (emg_pipeline_init(&p, &pc) != HAL_OK) return 4;

    memset(out, 0, sizeof *out);
    for (uint32_t i = 0; i < n_samples; i++) {
        emg_synth_sample_t s;
        emg_synth_next(&gen, &s);
        if (s.missing) {                 /* lost before reaching the driver */
            mock_emg_skip_samples(1);
            out->raw[i] = NAN; out->valid[i] = 0;
            out->filt[i] = o.filtered; out->rect[i] = o.rectified; out->mav[i] = o.mav; out->rms[i] = o.rms;
            continue;
        }
        mock_emg_inject_sample(s.counts, s.value, EMG_STATUS_OK);
        uint32_t got = 0;
        emg_acq_poll(&acq, 1, &got);
        emg_acq_record_t rec;
        emg_acq_pop(&acq, &rec);
        out->qflags[i] = emg_quality_update(&q, &rec);
        bool usable = emg_acq_record_is_usable(&rec);
        emg_pipeline_process(&p, 0, rec.sample.voltage_mv, usable, &o);
        out->raw[i] = rec.sample.voltage_mv;
        out->filt[i] = o.filtered; out->rect[i] = o.rectified; out->mav[i] = o.mav; out->rms[i] = o.rms;
        out->valid[i] = o.valid;
    }
    out->n = n_samples;
    emg_acq_get_stats(&acq, &out->acq);
    out->q = q.counters;
    emg_acq_deinit(&acq);
    return 0;
}

/* Statistics over [a, b) of valid samples. */
static double seg_mean(const float *x, const uint8_t *v, uint32_t a, uint32_t b) {
    double s = 0; uint32_t n = 0;
    for (uint32_t i = a; i < b; i++) if (v[i]) { s += x[i]; n++; }
    return n ? s / n : 0.0;
}
static double seg_std(const float *x, const uint8_t *v, uint32_t a, uint32_t b) {
    double m = seg_mean(x, v, a, b), s = 0; uint32_t n = 0;
    for (uint32_t i = a; i < b; i++) if (v[i]) { s += (x[i] - m) * (x[i] - m); n++; }
    return n ? sqrt(s / n) : 0.0;
}
/* Amplitude of the f-Hz component over [a, b) by a single-bin DFT
 * (b - a must hold an integer number of periods). Analysis only. */
static double tone_amp(const float *x, uint32_t a, uint32_t b, double f) {
    double re = 0, im = 0, m = 0;
    for (uint32_t i = a; i < b; i++) m += x[i];
    m /= (double)(b - a);
    for (uint32_t i = a; i < b; i++) {
        double ph = 2.0 * M_PI * f * i / FS;
        re += (x[i] - m) * cos(ph); im += (x[i] - m) * sin(ph);
    }
    return 2.0 * sqrt(re * re + im * im) / (double)(b - a);
}

static void write_csv(const char *dir, const char *name, const record_t *r) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "w");
    if (!f) { printf("cannot write %s\n", name); return; }
    fprintf(f, "t_s,raw_au,filtered_au,rectified_au,mav_au,rms_au,valid,quality_flags\n");
    for (uint32_t i = 0; i < r->n; i++) {
        if (r->valid[i]) {
            fprintf(f, "%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,1,%u\n", i / FS, r->raw[i], r->filt[i], r->rect[i],
                    r->mav[i], r->rms[i], (unsigned)r->qflags[i]);
        } else {
            fprintf(f, "%.3f,,,,,,0,%u\n", i / FS, (unsigned)r->qflags[i]);
        }
    }
    fclose(f);
}

int main(int argc, char **argv) {
    static const emg_synth_burst_t bursts[2] = { { 0.8, 0.6, 40.0f }, { 2.0, 0.6, 80.0f } };
    static const emg_synth_gap_t gaps[2] = { { 400, 10 }, { 1500, 3 } };
    emg_synth_config_t rest, act, fault;
    const char *dir = (argc > 1) ? argv[1] : NULL;

    hal_emg_register_driver(mock_emg_get_interface());

    /* Record R: resting baseline only. */
    memset(&rest, 0, sizeof rest);
    rest.fs_hz = FS; rest.seed = 1001u; rest.dc_offset = 500.0f; rest.rest_noise_std = 2.0f;
    rest.counts_per_unit = 4.095f; rest.counts_max = 4095;
    /* Record A: two bursts of different strength + 50 Hz + motion + HF noise + DC. */
    act = rest; act.seed = 2002u;
    act.bursts = bursts; act.burst_count = 2; act.ramp_s = 0.05;
    act.mains_hz = 50.0; act.mains_amp = 30.0f; act.motion_hz = 1.0; act.motion_amp = 20.0f; act.hf_noise_std = 1.0f;
    /* Record F: record A with a narrow input range that saturates the
     * (synthetic) ADC, plus two sample gaps. The quantiser maps the clip
     * limits 380..620 a.u. exactly onto counts 0..4095, as a real ADC
     * would report saturation at its rails. */
    fault = act; fault.seed = 3003u;
    fault.clip_enabled = true; fault.clip_low = 380.0f; fault.clip_high = 620.0f;
    fault.counts_per_unit = 4095.0f / 240.0f; fault.counts_offset = -380.0f * 4095.0f / 240.0f;
    fault.gaps = gaps; fault.gap_count = 2;

    int e = run(&rest, N_REST, &s_rest);
    if (!e) e = run(&act, N_ACT, &s_act);
    if (!e) e = run(&fault, N_ACT, &s_fault);
    if (e) { printf("demo setup failed (%d)\n", e); return 1; }

    printf("=== EMG PROCESSING DEMO: SYNTHETIC DATA, ARBITRARY UNITS (a.u.) ===\n");
    printf("Path: emg_synth -> mock_emg_inject_sample -> HAL -> acquisition -> quality -> pipeline\n");
    printf("fs = %.0f Hz | HP 20 Hz Q 0.707 | notch 50 Hz Q 10 | LP 350 Hz Q 0.707 | RMS/MAV window %d samples (%.0f ms)\n",
           FS, WINDOW, WINDOW * 1000.0 / FS);
    printf("Filter settings are DEMO choices, not confirmed hardware settings.\n");

    printf("\n[1] Resting signal (record R: DC 500 + noise sd 2, 1 s)\n");
    printf("  raw mean %.2f  raw sd %.3f | filtered mean %.4f  filtered sd %.3f | RMS envelope (0.5-1.0 s) %.3f\n",
           seg_mean(s_rest.raw, s_rest.valid, 0, N_REST), seg_std(s_rest.raw, s_rest.valid, 0, N_REST),
           seg_mean(s_rest.filt, s_rest.valid, 100, N_REST), seg_std(s_rest.filt, s_rest.valid, 100, N_REST),
           seg_mean(s_rest.rms, s_rest.valid, 500, N_REST));
    printf("  -> DC offset removed by the high-pass; band-limited noise remains.\n");

    printf("\n[2] Activation bursts (record A: burst 1 at 0.8-1.4 s sd 40, burst 2 at 2.0-2.6 s sd 80)\n");
    printf("  segment            raw sd    filtered sd\n");
    {
        const uint32_t seg[4][2] = { { 200, 700 }, { 900, 1300 }, { 1500, 1900 }, { 2100, 2500 } };
        const char *nm[4] = { "rest 0.2-0.7 s", "burst1 0.9-1.3 s", "rest 1.5-1.9 s", "burst2 2.1-2.5 s" };
        for (int k = 0; k < 4; k++) {
            printf("  %-17s %8.3f  %10.3f\n", nm[k], seg_std(s_act.raw, s_act.valid, seg[k][0], seg[k][1]),
                   seg_std(s_act.filt, s_act.valid, seg[k][0], seg[k][1]));
        }
    }

    printf("\n[3] Noisy signal before and after filtering (rest segment 0.2-0.7 s, 25 periods of 50 Hz)\n");
    printf("  50 Hz component amplitude: raw %.3f -> filtered %.3f\n",
           tone_amp(s_act.raw, 200, 700, 50.0), tone_amp(s_act.filt, 200, 700, 50.0));
    printf("  1 Hz motion artefact (0-3 s, 3 periods): raw %.3f -> filtered %.3f\n",
           tone_amp(s_act.raw, 0, N_ACT, 1.0), tone_amp(s_act.filt, 0, N_ACT, 1.0));
    printf("  raw mean (DC) %.2f -> filtered mean %.4f\n",
           seg_mean(s_act.raw, s_act.valid, 0, N_ACT), seg_mean(s_act.filt, s_act.valid, 100, N_ACT));

    printf("\n[4] Rectified signal (full-wave |filtered|)\n");
    printf("  mean rectified: rest %.3f, burst1 %.3f, burst2 %.3f\n",
           seg_mean(s_act.rect, s_act.valid, 200, 700), seg_mean(s_act.rect, s_act.valid, 900, 1300),
           seg_mean(s_act.rect, s_act.valid, 2100, 2500));
    {
        float mn = 1e30f;
        for (uint32_t i = 0; i < N_ACT; i++) if (s_act.valid[i] && s_act.rect[i] < mn) mn = s_act.rect[i];
        printf("  check: smallest rectified sample = %.4f\n", mn);
    }

    printf("\n[5] Smoothed envelope (%d-sample RMS), sampled every 250 ms\n", WINDOW);
    printf("  t[s]   RMS env   MAV env\n");
    for (uint32_t i = 250; i < N_ACT; i += 250) printf("  %4.2f %9.3f %9.3f\n", i / FS, s_act.rms[i], s_act.mav[i]);

    printf("\n[6] MAV vs RMS (window means)\n");
    printf("  segment            MAV       RMS      MAV/RMS   (Gaussian theory sqrt(2/pi) = 0.798)\n");
    {
        const uint32_t seg[3][2] = { { 300, 700 }, { 1000, 1300 }, { 2200, 2500 } };
        const char *nm[3] = { "rest", "burst1", "burst2" };
        for (int k = 0; k < 3; k++) {
            double m = seg_mean(s_act.mav, s_act.valid, seg[k][0], seg[k][1]);
            double r = seg_mean(s_act.rms, s_act.valid, seg[k][0], seg[k][1]);
            printf("  %-17s %8.3f  %8.3f  %8.3f\n", nm[k], m, r, r > 0 ? m / r : 0.0);
        }
    }

    printf("\n[7] Fault injection (record F: input clipped to 380..620 a.u., gaps of 10 and 3 samples)\n");
    printf("  acquisition: read %u, valid %u, gaps %u, missing estimated %u, duplicates %u, out-of-order %u\n",
           (unsigned)s_fault.acq.samples_read, (unsigned)s_fault.acq.samples_valid, (unsigned)s_fault.acq.gaps,
           (unsigned)s_fault.acq.missing_estimated, (unsigned)s_fault.acq.duplicate_timestamps,
           (unsigned)s_fault.acq.out_of_order_timestamps);
    printf("  quality: clipped %u, missing events %u, timestamp faults %u, non-finite %u, flat-line samples %u\n",
           (unsigned)s_fault.q.clipped, (unsigned)s_fault.q.missing_events, (unsigned)s_fault.q.timestamp_faults,
           (unsigned)s_fault.q.non_finite, (unsigned)s_fault.q.flatline_samples);
    printf("  note: synthetic quantiser maps 380..620 a.u. onto 0..4095 counts, so saturation appears\n");
    printf("        as counts at the rails (CLIPPED). Gap samples never reach the HAL (MISSING).\n");

    if (dir) {
        write_csv(dir, "emg_demo_rest.csv", &s_rest);
        write_csv(dir, "emg_demo_activity.csv", &s_act);
        printf("\nCSV written: emg_demo_rest.csv, emg_demo_activity.csv\n");
    }
    printf("\n=== DEMO COMPLETE ===\n");
    return 0;
}
