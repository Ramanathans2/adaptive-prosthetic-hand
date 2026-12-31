/**
 * @file    basic_emg_usage.c
 * @module  EMG Processing (MOD-03): minimal usage example
 * @brief   Smallest correct program: acquisition on top of the HAL, one
 *          processing channel, every return code checked, clean shutdown.
 *
 * Input: the mock's built-in RESTING then CONTRACTION scenarios (SYNTHETIC,
 * deterministic sinusoids in the mock's assumed mV domain; see mock_emg.h).
 * On the ESP32-C6 only the driver registration line changes (real ESP-IDF
 * driver NOT YET WRITTEN).
 *
 * Expected output: modules/emg_processing/expected_output/basic_emg_usage.txt
 */
#include <stdio.h>
#include <string.h>
#include "mock/mock_emg.h"
#include "emg/emg_acquisition.h"
#include "emg/emg_pipeline.h"

#define WINDOW 50

#define TRY(call) do { hal_status_t _r = (call); \
    if (_r != HAL_OK) { printf("FAILED: %s -> %d\n", #call, (int)_r); return 1; } } while (0)

int main(void) {
    static emg_acq_record_t ring[32];
    static float window[WINDOW];
    emg_acq_t acq = {0};
    emg_pipeline_t pipe;
    emg_acq_config_t ac;
    emg_pipeline_config_t pc;

    /* 1. Choose the driver (mock on PC). */
    TRY(hal_emg_register_driver(mock_emg_get_interface()));

    /* 2. Acquisition: 1 channel, 1 kHz, 12-bit counts, +/-50 % timing tolerance. */
    memset(&ac, 0, sizeof ac);
    ac.hal_config.mode = EMG_MODE_RAW_DIFFERENTIAL;
    ac.hal_config.sampling_rate_hz = 1000;   /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
    ac.hal_config.adc_resolution_bits = 12;  /* TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED */
    ac.hal_config.reference_voltage_mv = 3300.0f;
    ac.channel_count = 1;
    ac.timing_tolerance = 0.5f;
    ac.resync_samples = 3;                   /* consistent backward samples before re-anchoring */
    ac.buffer = ring;
    ac.buffer_capacity = 32;
    TRY(emg_acq_init(&acq, &ac));

    /* 3. Pipeline: RAW mode, 20-350 Hz band, 50 Hz notch, 50-sample RMS envelope. */
    memset(&pc, 0, sizeof pc);
    pc.mode = EMG_PROCESS_RAW; pc.channel_count = 1; pc.fs_hz = 1000.0;
    pc.highpass_hz = 20.0;  pc.highpass_q = 0.7071;
    pc.notch_enabled = true; pc.notch_hz = 50.0; pc.notch_q = 10.0;
    pc.lowpass_hz = 350.0;  pc.lowpass_q = 0.7071;
    pc.prime_on_first_sample = true;
    pc.envelope_method = EMG_ENVELOPE_RMS; pc.window_len = WINDOW; pc.resync_interval = 1000;
    pc.window_storage = window; pc.window_storage_len = WINDOW;
    TRY(emg_pipeline_init(&pipe, &pc));

    /* 4. Run 0.3 s resting, then 0.3 s contraction; print the envelope every 50 ms. */
    printf("t[ms] scenario     envelope(RMS)\n");
    for (int block = 0; block < 12; block++) {
        mock_emg_set_scenario(block < 6 ? MOCK_EMG_SCENARIO_RESTING : MOCK_EMG_SCENARIO_CONTRACTION);
        uint32_t got = 0;
        TRY(emg_acq_poll(&acq, 50, &got));
        emg_acq_record_t rec;
        emg_pipeline_output_t out;
        memset(&out, 0, sizeof out);
        while (emg_acq_pop(&acq, &rec) == HAL_OK) {
            TRY(emg_pipeline_process(&pipe, 0, rec.sample.voltage_mv, emg_acq_record_is_usable(&rec), &out));
        }
        printf("%5u %-12s %10.3f\n", (unsigned)((block + 1) * 50), block < 6 ? "RESTING" : "CONTRACTION", out.envelope);
    }

    /* 5. Shut down. */
    emg_pipeline_deinit(&pipe);
    TRY(emg_acq_deinit(&acq));
    printf("shutdown ok\n");
    return 0;
}
