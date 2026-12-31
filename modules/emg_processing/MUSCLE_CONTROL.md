# How Muscle Signals Control the Hand

[Back to EMG processing](README.md) · [Main guide](../../README.md)

This page describes what the code does today. It is tested with synthetic signals only, not with real muscle signals.

## From muscle to command

```mermaid
flowchart LR
    E["EMG pin<br/>1000 samples/s"] --> C["Check every sample"] --> F["20 Hz high-pass<br/>50 Hz notch<br/>350 Hz low-pass"] --> R["RMS over 100 ms"] --> A["Compare with<br/>resting level"] --> O["One command per<br/>contraction"]
```

| Step | What happens | Code |
|---|---|---|
| Read | Samples are taken by a timer and queued; bad or missing samples are marked | [emg_acquisition.c](../../src/emg/emg_acquisition.c) |
| Filter | Removes slow movement, mains hum and high-frequency noise | [emg_biquad.c](../../src/emg/emg_biquad.c), [emg_pipeline.c](../../src/emg/emg_pipeline.c) |
| Envelope | Turns the signal into one smooth strength value | [emg_envelope.c](../../src/emg/emg_envelope.c) |
| Detect | Decides whether the muscle is contracting | [emg_activation.c](../../src/emg/emg_activation.c) |
| Act | Closes or opens the hand | [hand_app.c](../../src/app/hand_app.c) |

If the board already outputs an envelope, `CONF_EMG_SIGNAL_TYPE` = 1 skips the filters.

## Calibration

At start-up the user relaxes. The program waits 0.5 s for the filters to settle, then measures the resting level and its variation for 2 s. If the signal is too unsteady, it repeats the measurement.

| Level | Rule |
|---|---|
| Contraction starts | resting level + 6 x variation, but at least 20 mV above rest |
| Contraction ends | halfway back to the resting level |
| Minimum duration | 80 ms, so short spikes are ignored |

The 20 mV value is a starting value (`CONF_EMG_MIN_RISE_MV`) and must be tuned on a real person.

## Commands

Each contraction counts once, however long it lasts.

| Hand state | A contraction causes |
|---|---|
| READY | closing |
| CLOSING or HOLDING | opening |
| calibrating, homing, opening, fault | nothing |

If no usable signal arrives for 0.5 s, the program shows `NO EMG` and keeps the current grip, so a loose electrode cannot drop an object.

## Limits

- **One EMG channel.** The hardware list has six electrodes and a reference, but the current driver reads one signal. The hand can tell "contracting" from "relaxed", not different gestures.
- Contraction strength does not control speed or force.
- Filter settings and thresholds have not been checked with real electrodes.

## Evidence

[test_emg_processing.c](tests/test_emg_processing.c) (311 checks) covers sampling and filtering. [test_hand_software.c](../../tests/test_hand_software.c) covers calibration, detection and the commands.
