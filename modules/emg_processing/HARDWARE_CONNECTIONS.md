# EMG Processing: Hardware, Connections and Driver Interface

Part of the [emg_processing module](README.md).

> **Status: almost every EMG hardware characteristic is UNCONFIRMED (EQ-2).**
> Sources checked: [docs/HARDWARE_REFERENCE.md](../../docs/HARDWARE_REFERENCE.md) and the project report `Smart_Adaptive_Prosthetic_Hand_Complete_Project_Report.docx` (EMG-related paragraphs read on 2026-11-26; the file is outside this repository). The report states only the facts in §1.

---

## 1. What is known

| Fact | Source | Tag |
|---|---|---|
| The NPG Lite ESP32-C6 is the "main controller and EMG acquisition platform" | report, component table | CONFIRMED (as documented, not inspected) |
| "Six EMG electrode inputs and one reference electrode connected to the NPG Lite EMG interface" | report; HR §2-A5 | REPORTED as completed by the project owner, not electrically verified |
| Firmware task: "Configure EMG sampling from the NPG Lite's dedicated EMG inputs" and "Implement filtering and baseline/noise calibration" | report, firmware plan | CONFIRMED requirement |
| "Never connect battery voltage to … EMG inputs"; keep motor wiring separated from EMG wiring; route motor return currents away from EMG grounds | report, safety notes; HIG §2.1 | CONFIRMED rule |

## 2. What is not known (blocking real integration)

| # | Unknown | Why it matters to software | Config field |
|---|---|---|---|
| E-1 | Output type: raw amplified biopotential, band-limited, or envelope | Selects `EMG_PROCESS_RAW` vs. `EMG_PROCESS_PRECONDITIONED` | `emg_config_t.mode`, pipeline `mode` |
| E-2 | Number of independent EMG channels (3 differential? 6 single-ended? other?) | Acquisition is limited to 1 channel until the HAL is extended | `emg_acq_config_t.channel_count` |
| E-3 | Output voltage range and DC offset at the ADC | Clip thresholds; whether gain or offset adjustment is needed | `emg_quality_config_t.clip_*` |
| E-4 | ADC used (ESP32-C6 internal SAR ADC or a dedicated front-end ADC), resolution, reference, attenuation | Counts range check; driver's counts→mV conversion | `adc_resolution_bits`, `reference_voltage_mv` |
| E-5 | Sampling frequency the hardware/driver can sustain | Every filter design; timestamp checks | `sampling_rate_hz`, pipeline `fs_hz` |
| E-6 | Analog filtering already present (anti-aliasing cutoff, high-pass, notch) | Avoids double filtering; aliasing cannot be fixed in software | pipeline filter settings |
| E-7 | Whether a mains notch is needed (50 Hz or 60 Hz, harmonic content) | `notch_enabled`, `notch_hz` | pipeline |
| E-8 | Electrode / reference configuration and placement | Signal amplitude, common-mode rejection | – |
| E-9 | GPIO / ADC pins used by the EMG interface | Real driver; overall pin budget (D-1) | `CONF_EMG_INPUT_PIN` |
| E-10 | Lead-off detection available in hardware? | Whether `EMG_STATUS_DISCONNECTED` can ever be reported truthfully | driver status |

Every one of these is **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED**. Values used in this module's demos and tests (1000 Hz, 12-bit, 20–350 Hz band, 50 Hz notch) are **synthetic test settings, not hardware facts**.

## 3. Conceptual signal path

```mermaid
flowchart LR
    subgraph BODY["Forearm"]
        E1["Electrodes 1-6"]
        REF["Reference electrode"]
    end
    subgraph NPG["NPG Lite EMG interface (internals TODO)"]
        AMP["Amplifier(s) / filters<br/>channel count TODO"]
        ADC["ADC<br/>type, bits, range TODO"]
    end
    E1 --> AMP
    REF --> AMP
    AMP --> ADC
    ADC --> DRV["ESP-IDF EMG driver<br/>(NOT YET WRITTEN)"]
    DRV -->|"emg_sample_t via<br/>hal_emg_read_sample()"| SW["src/emg/ (this module)"]
```
*Figure H1: Conceptual path from electrodes to this module. **Not a circuit diagram**; channel structure and internals are unconfirmed.*

## 4. How the real ESP32-C6 driver will supply samples (planned, ESP-IDF; ADR-001)

The portable layer only calls `hal_emg_read_sample()`. A future ESP-IDF driver (planned at `firmware/esp32c6/drivers/`) must implement `hal_emg_interface_t` and fill each `emg_sample_t`:

| Field | Driver responsibility |
|---|---|
| `raw_counts` | the ADC conversion result, unmodified |
| `voltage_mv` | conversion using the ESP-IDF ADC calibration API (or the front-end's documented transfer function), **in the driver, never in `src/emg/`** |
| `timestamp_us` | time of conversion, e.g. from `esp_timer_get_time()` or a sample counter × period, taken as close to the conversion as possible |
| `status` | `EMG_STATUS_OK` unless the hardware truly detects a condition (lead-off, saturation). Do not guess |

Recommended structure, to be decided at implementation:
1. Hardware-timed sampling (ESP-IDF ADC continuous/DMA mode, or a timer-triggered conversion) at the configured rate. **Not** software polling, which produces jitter.
2. The driver pushes samples into its own queue from the ISR/DMA callback.
3. `read_sample()` pops from that queue (non-blocking; returns `HAL_ERR_TIMEOUT` if empty).
4. A control task calls `emg_acq_poll()` periodically (e.g. every 10 ms for about 10 samples at 1 kHz), then runs the pipeline.
5. Queue overflows must show up as timestamp gaps, so the acquisition layer reports them as `MISSING`.
6. Timestamps should come from a 64-bit monotonic source (`esp_timer_get_time()` is 64-bit). If the driver restarts its timeline, acquisition re-anchors after `resync_samples` consistent samples, rejecting those samples ([SIGNAL_PROCESSING.md §5.1](SIGNAL_PROCESSING.md)).
7. The sampling rate must not exceed 1 MHz (`HAL_EMG_MAX_SAMPLING_RATE_HZ`). `hal_emg_init()` already rejects higher rates before calling the driver; a driver should still validate its own hardware limits. `voltage_mv` must be a sane, finite value.
8. The driver must **never re-deliver old samples**. A replayed block can be mistaken for a timer restart (known limitation, [SIGNAL_PROCESSING.md §5.1](SIGNAL_PROCESSING.md)). If the driver restarts its timeline, a future explicit restart indication is the preferred signal (not yet designed). Absurdly large values trigger the pipeline's numeric-fault recovery rather than being processed.

Only the driver-registration line changes between PC and board:
```c
hal_emg_register_driver(mock_emg_get_interface());        /* PC (today)            */
/* hal_emg_register_driver(esp32c6_emg_get_interface());     ESP32-C6 (future driver) */
```

## 5. Electrical safety (person connected to electrodes)

1. While electrodes are on a person, the electronics must be **battery-powered**. Do not connect the hand to a mains-powered PC (USB) or a bench supply while electrodes are attached, unless the electronics team confirms appropriate isolation. *General biomedical-safety practice; the project's isolation design is TODO.*
2. Never connect battery voltage, motor supply or any GPIO output to an EMG input (project report).
3. Keep motor power wiring physically separate from EMG wiring (project report).
4. Use only electrodes intended for skin contact. Stop if skin irritation occurs.
