# EMG Processing: Theory and Working Principle

Part of the [emg_processing module](README.md). The algorithms themselves are specified in [SIGNAL_PROCESSING.md](SIGNAL_PROCESSING.md).

> General facts about surface EMG below come from the biomedical literature (see README §12). They are **not** measurements of this project's hardware. Nothing on this page states what the NPG Lite EMG interface actually outputs (EQ-2).

---

## 1. What EMG is

When a muscle contracts, its fibres are activated by electrical impulses. The sum of these impulses, picked up through the skin by **surface electrodes**, is the **surface electromyogram (sEMG)**. A prosthetic hand uses it as the user's command: more muscle effort gives a larger EMG amplitude.

Properties commonly reported in the literature for sEMG at the electrode, before any amplification:

| Property | Typical literature description | Consequence for software |
|---|---|---|
| Amplitude | tens of µV up to a few mV | Must be amplified before an ADC. The project's amplification is unknown (EQ-2) |
| Useful bandwidth | roughly 20 Hz to 450–500 Hz | Sampling must be well above twice the highest frequency kept |
| Character | Noise-like, roughly Gaussian, zero-mean | Information is in the **amplitude (envelope)**, not in individual samples |

```mermaid
flowchart LR
    M["Muscle fibres<br/>(electrical activity)"] --> E["Skin + electrodes<br/>(differential pair + reference)"]
    E --> A["Amplifier / analog filters<br/>(NPG Lite EMG interface; TODO EQ-2)"]
    A --> ADC["ADC<br/>(resolution, range TODO)"]
    ADC --> SW["This module:<br/>acquisition -> filtering -> envelope"]
```
*Figure T1: Signal chain from muscle to software. Everything left of "This module" is hardware whose characteristics are unconfirmed.*

## 2. Electrodes, differential measurement and reference

An EMG channel is normally measured **differentially**: the amplifier outputs the difference between two electrodes over the muscle. A third **reference** electrode, usually over bone, ties the body to the amplifier's ground. Interference that appears equally on both electrodes, such as mains hum coupled into the body, cancels in the difference; this is common-mode rejection.

The project has **six electrode inputs and one reference electrode** (project report). That could mean three differential channels, six single-ended channels, or another arrangement. **It is not known**, so this module does not assume a channel count (see [HARDWARE_CONNECTIONS.md](HARDWARE_CONNECTIONS.md)).

## 3. Noise and interference

| Source | Frequency content | How this module handles it |
|---|---|---|
| DC offset (amplifier bias, half-cell potentials, ADC mid-rail) | 0 Hz | High-pass filter |
| Motion artefact (cable or electrode movement) | mostly below ~20 Hz | High-pass filter |
| Mains interference | 50 Hz or 60 Hz (and harmonics) | Optional notch filter; frequency configurable |
| Broadband / high-frequency noise | up to Nyquist | Low-pass filter |
| Saturation and clipping | n/a | Detected (quality flags); cannot be undone |
| Lost samples | n/a | Detected from timestamps; not interpolated |

## 4. Sampling and aliasing

The sampling frequency $f_s$ must satisfy **Nyquist**: only frequencies below $f_s/2$ can be represented. Any signal content above $f_s/2$ that reaches the ADC **folds back (aliases)** into the band below and can no longer be separated from it.

> **Digital filters cannot remove aliasing.** Removing content above $f_s/2$ must happen in **analog**, before the ADC (an anti-aliasing filter). Whether the NPG Lite interface has one, and at what cutoff, is **TODO: ELECTRONICS TEAM CONFIRMATION REQUIRED** (see [CIRCUIT_DESIGN.md](CIRCUIT_DESIGN.md)).

This is also why the provisional "20–450 Hz" band is a problem at $f_s = 1000$ Hz. 450 Hz is 90 % of the Nyquist frequency (500 Hz), where a digital second-order filter's response is strongly distorted ("warped"). The module refuses this setting unless it is explicitly accepted ([SIGNAL_PROCESSING.md §2.5](SIGNAL_PROCESSING.md)).

## 5. From raw EMG to an amplitude envelope

Because the raw signal is zero-mean noise, its plain average is about 0 whatever the effort. The useful quantity is its **amplitude**, estimated in three steps:

1. **Filter**: keep only the EMG band, removing DC, motion and mains interference.
2. **Rectify**: $|x|$ makes every sample non-negative (for MAV); RMS squares instead.
3. **Smooth over a window** of $N$ samples:

$$\mathrm{MAV} = \frac{1}{N}\sum_{i=1}^{N} |x_i| \qquad \mathrm{RMS} = \sqrt{\frac{1}{N}\sum_{i=1}^{N} x_i^2}$$

| | MAV (mean absolute value) | RMS (root mean square) |
|---|---|---|
| Measures | average magnitude | square root of average power |
| Cost | add/subtract only | multiply per sample + one square root per output |
| Sensitivity to large spikes | lower | higher (squared) |
| For a sine of amplitude A | $2A/\pi \approx 0.637A$ | $A/\sqrt{2} \approx 0.707A$ |
| For zero-mean Gaussian noise of std σ | $\sigma\sqrt{2/\pi} \approx 0.798\sigma$ | $\sigma$ |
| Typical use | simple, robust activation indicator | estimate tied to signal power/energy |

The ratio MAV/RMS is about 0.80 for Gaussian-like EMG and about 0.90 for a pure sine. The demo measures 0.79–0.81 on synthetic bursts ([README §8](README.md#8-expected-output)).

**Window length** trades responsiveness for smoothness. A window of $N$ samples spans $N/f_s$ seconds and delays the envelope by about $N/(2f_s)$; for example, 100 samples at 1 kHz gives 100 ms of span and about 50 ms of delay. The right value depends on the control task and is decided later, with calibration (not in this stage).

## 6. Glossary

| Term | Meaning |
|---|---|
| sEMG | surface electromyography: muscle electrical activity measured through the skin |
| Differential amplifier | amplifies the difference between two inputs and rejects what they share |
| Reference electrode | electrode defining the body's potential relative to the amplifier |
| Aliasing | frequencies above $f_s/2$ appearing as false lower frequencies after sampling |
| Nyquist frequency | $f_s/2$, the highest frequency a sampled signal can represent |
| Biquad | second-order recursive (IIR) digital filter section |
| Notch filter | removes a narrow band around one frequency (e.g. 50 Hz) |
| Rectification | taking the absolute value |
| Envelope | slowly varying amplitude of a fast-varying signal |
| a.u. | arbitrary units: the synthetic data's scale, with no physical meaning |
