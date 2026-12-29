# NoiseRemover (DSP) in 4.5.6

Choose **Add Plugin → Built-in → NoiseRemover (DSP)**. New instances start in
**Auto**. Previously saved processors keep their mode, noise estimate from Learn
and reduction setting. The separate AUTO preset still adds Filter, RNNoise and
Auto Gain. The DSP processor first shipped in [4.5.2](RELEASE_4_5_2.md).
Earlier builds through 4.5.4 used the name Realtime and a fixed two-second Learn.

## Simple

- **Auto** tracks changing background noise without a training step. Allow
  time for it to settle. The meter compares the normal output with the
  delay-aligned input across both channels. The display expires if audio stops.
- **Learn** uses a fixed estimate for a steady fan, air conditioner or similar
  sound. When only that sound is audible, choose **Start Learning**. Stay
  quiet, then choose **Finish Learning** once you have captured a representative
  interval. The elapsed time counts processed audio, with no preset time limit.
  If it does not advance, check the input, audio engine and bypass state.
- **Relearn** starts a replacement capture. Switching to Auto or closing the
  window before Finish discards the unfinished capture. The previous completed
  result survives. Switching back to Learn uses it again. You can expand or
  collapse the controls during capture.
- **Finish Learning** makes the last complete estimate immediately available
  to Save, even if audio callbacks have paused. After 750 ms without new
  samples the editor shows **Waiting for audio**. Check the input and bypass
  state. You can still finish using the audio captured so far. Digital
  silence, invalid input or an interval without a complete FFT frame cannot
  replace a usable result. Start again after checking the input. A compatible
  result requires the same sample rate and FFT size. During learning or without
  a matching result, Learn passes delayed audio.
- **Advanced** opens the detailed controls. **Simple** collapses them without
  changing the sound. The editor opens compact again after closing.

## Advanced

| Control | Use | Default |
| --- | --- | --- |
| Reduction | Maximum attenuation per bin. At 0 dB tracking continues with the same delay. | 12 dB (0–24) |
| Sensitivity | Raise for more suppression or lower to preserve quiet sounds. The offset changes the threshold without rewriting learned noise. | 0 dB (−12 to +12) |
| Adaptive speed | Auto only. Increase to follow changes faster. The nominal time constant for eligible bins ranges from 8 s to 0.5 s. | 50% (2 s) |
| Voice protection | Eases attenuation around sustained, prominent voice-band peaks and their tails. Can let through tonal noise. | 0% |
| Transient protection | Eases attenuation at rapid onsets such as consonants. Can also let through clicks. | 0% |
| Low edge / High edge | Apply attenuation only to FFT bins whose centre is inside the range. Estimates still cover the full spectrum. **Full band** restores all bins. | 0 Hz to Nyquist |

The protection controls are statistical cues. They cannot reliably distinguish
a voice from other sounds. Listen to soft syllables and short consonants,
increase one control at a time and check whether more background noise returns.
The band edges are limited by bin spacing. A **No FFT bins** warning means
the range misses all available bin centres. Widen it or choose **Full band**.

**Hold: Noise Only** auditions the difference between the delay-aligned input
and the processed signal. It replaces the processor output in the chain,
**including live sends and recordings**. Check it off air. Hold the left mouse
button over the control in the foreground editor. Enter and right-click leave
the signal unchanged. Release or collapse Advanced to return to normal audio.
A short crossfade smooths changes. If the editor stops
renewing a press, the processor returns to normal after about 250 ms of audio.

Double-click a slider to reset it. **Reset controls** resets all sliders
without clearing the manual estimate or changing the mode. Presets store the
mode, controls, and last completed manual estimate. Auto's temporary estimate,
unfinished learning, the window layout and Noise Only are never saved.

## Exact reported DSP latency

Both modes use the same native-rate STFT/Wiener path and fixed N-sample output
scheduling. Learning, missing profile, 0 dB reduction and mode switches do not
remove this delay. The editor shows samples and milliseconds; the processor
reports N via JUCE and contributes N to graph latency compensation.

| Sample rate | FFT / reported samples | DSP delay |
|---|---:|---:|
| 8 kHz | 64 | 8.000 ms |
| 16 kHz | 128 | 8.000 ms |
| 32 kHz | 256 | 8.000 ms |
| 44.1 kHz | 256 | 5.805 ms |
| 48 kHz | 256 | 5.333 ms |
| 88.2 kHz | 512 | 5.805 ms |
| 96 kHz | 512 | 5.333 ms |
| 192 kHz | 1024 | 5.333 ms |

Other finite 8..192 kHz rates use the smallest power-of-two N >= rate/187.5,
bounded to 64..1024. No internal resampling is used. Unsupported rates and released
resources pass through with explicit inactive status and zero DSP latency.

These values describe this processor. Driver buffers, other processors, Receiver
and downstream applications add separate delay. Graph PDC is a software delay
report, not measured microphone-to-headphone round-trip time.

## In-editor spectrum and masking

The editor shows actual DSP analysis, with independent **L / Mono** and **R**
display selection. The upper plot overlays **blue input** (including any voice)
and the **orange estimated noise profile**. In Learn it accumulates during the
user-selected capture, then remains frozen. Auto shows its adaptive estimate.
Live reduction uses the ratio of aligned wet and dry energy before audition.
Advanced displays the selected channel. Simple combines both channels.
The lower purple plot shows **applied reduction in dB**, calculated from the
actual per-bin amplitude gains. It is not a measurement of isolated removed noise.

Power is one-sided power per FFT bin, referenced to unit full-scale power
(`10*log10(power)`); reduction uses `-20*log10(gain)`. The display names its Hz/bin
resolution and current FFT/rate. At 48 kHz/256 samples there are 187.5 Hz/bin;
the low-frequency area before the first non-DC bin is shaded rather than filled
with invented detail. DC is omitted from this log-frequency display.

The view reuses the existing FFT, profile and applied mask; it adds no analysis
transform or audio queue. Preallocated coherent atomic snapshots publish at
approximately 20 Hz, with UI-only logarithms/drawing. There is no extra audio
latency. If callback publications stop, the curves expire after 750 ms instead
of remaining falsely live. Inactive/rate-reset states clear immediately.

## Implementation and verification

`StreamingStftDenoiser.h` is the single shared mono core. Input/output history,
FFT tables and spectra are prepared outside rendering. Profile transitions do
not reset WOLA audio buffers. Learn excludes analysis windows containing audio
from before the capture request. Processor controls/status and profile mailboxes
keep control serialization separate from mutable rendering state.

The original isolated 256/512 comparison remains a historical prototype checkpoint
in `../experiments/low_latency_nr/README.md`; its waveform/timing figures do not
prove the extended processor's product or live readiness. See the
[4.5.6 verification](RELEASE_4_5_6.md) for current processor, editor, graph,
preset and exact-delay checks.

## Prior 4.5.2 implementation evidence and limits

Windows Release candidate app and host tests built successfully. Candidate:
`../build/dsp-nr-spectrum-candidate/bin/DirectPipe.exe` (not launched/installed).

- Native shared core: 41/41 tests passed, including allocation checks, every-hop
  startup/tail impulses, profile transitions, silent-start recovery and tracking
  at zero attenuation. Initial missing-behavior tests failed before implementation.
- Focused host regression: 215 selected, **213 passed, 2 skipped, 0 failures**
  (`../build/dsp-nr-spectrum-evidence/regression.json`). Skips are the opt-in original
  RNNoise audio probe (no fixture env supplied) and isolated external GForm VST2.
- All thirteen processor/editor tests and six spectrum-view tests passed, including eight native rates in
  both modes, exact two-second capture, fractional-rate mono capture, frozen
  profile/Realtime/interrupted-relearn persistence, invalid spectra/rates,
  callback timeline and concurrent serialization.
- Actual AudioProcessorGraph impulse output matched the processor/graph's
  reported 256 samples in both modes. Reprepare at 96 kHz reports 512 samples;
  DSP plus native RNNoise at 48 kHz reports 1696 samples. Async preset restore
  preserved the new type/mode/reduction; existing three-processor AUTO tests pass.
- Spectrum telemetry adds known-bin tone/RMS-power calibration, frozen-vs-live
  input, actual mask/zero reduction, stereo separation and concurrent reads.
  UI fixtures verify actual plotted marks, power/gain dB scaling and stale expiry.
- Software editor screenshots inspected for Learn required, Realtime and frozen
  states under `../build/dsp-nr-spectrum-evidence/ui/`. Samples/ms and mode controls are
  visible. These are fixture snapshots, not a live application/device session.
- Independent plan, core, processor/spec and code-quality source reviews passed
  after fixes. Text-integrity and whitespace checks passed. Existing C4324
  alignment/padding compiler warnings remain in AudioRingBuffer.h.

No installed/live app was replaced.
No real vocal/singing, physical loopback, long-session deadline, macOS/Linux
runtime or owner listening acceptance is claimed. Statistical noise tracking can
damage weak/sustained voice; transient noise remains a weak point. RNNoise is
retained as a separate option with its own delay/quality characteristics.
