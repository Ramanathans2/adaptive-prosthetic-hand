# EMG Processing: Circuit Design Considerations

Part of the [emg_processing module](README.md).

> **No schematic is provided, deliberately.** The EMG front-end is part of the NPG Lite board, and its internals are unknown (EQ-2, E-1 … E-10 in [HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md)). Drawing one would imply a confirmed design. This page lists the electrical questions that decide how the software must be configured.

---

## 1. Questions the circuit must answer

| Topic | Question | Software consequence |
|---|---|---|
| Anti-aliasing | Is there an analog low-pass before the ADC, and at what cutoff relative to $f_s/2$? | If not, out-of-band noise aliases into the EMG band, and **no digital filter can remove it** (THEORY §4). The sampling rate must then be chosen around the analog design |
| Gain and range | What is the EMG amplitude at the ADC for rest and for maximum contraction? | Determines clipping thresholds and whether the ADC range is used well |
| DC bias | Is the signal biased to mid-rail? Is the bias stable? | The high-pass and priming handle a constant offset; a drifting bias is treated as low-frequency artefact |
| Analog high-pass | Is DC or motion already removed in hardware? | The digital high-pass may then be relaxed |
| Mains rejection | Driven-right-leg or reference circuit? Measured residual 50/60 Hz? | Whether `notch_enabled` is needed at all |
| Output type | Raw signal or hardware envelope? | `EMG_PROCESS_RAW` vs. `EMG_PROCESS_PRECONDITIONED` |
| ADC | Internal ESP32-C6 SAR ADC (with attenuation setting) or dedicated converter? Linearity and calibration? | Driver conversion; counts range; noise floor |
| Channels | How do 6 electrodes + 1 reference map to amplifier channels? | HAL multi-channel extension proposal |
| Isolation | How is the user isolated from mains-connected equipment during charging/programming? | Operating procedure; not a software setting |

## 2. Measurements requested from the electronics team

1. Oscilloscope capture of the EMG output (at the ADC pin) at rest and during maximum voluntary contraction: amplitude, DC level, visible mains component.
2. The same capture with the electrodes disconnected (what does "lead-off" look like?).
3. Frequency content: an FFT of a 5 s rest capture to see the mains frequency, harmonics and noise floor.
4. The sampling rate the board can sustain continuously, with timestamps (to check for gaps or jitter).
5. Confirmation of any on-board filtering (component values or vendor documentation).

The results set the configuration fields listed in [HARDWARE_CONNECTIONS.md §2](HARDWARE_CONNECTIONS.md). Until then, every filter setting in this module is a **demo choice**.

## 3. Design rules that already apply

- Motor power and EMG wiring are kept physically separate, and motor return currents are routed away from EMG/analog ground (project report; HIG §2.1).
- No battery or motor voltage may ever reach an EMG input (project report).
- Software never assumes clipping or a flat line means "electrode disconnected" (see [SIGNAL_PROCESSING.md §4](SIGNAL_PROCESSING.md)).
