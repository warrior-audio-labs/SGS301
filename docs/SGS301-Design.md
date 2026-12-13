# SGS 301 Design — Analog Complex Oscillator

Build-ready design for the analog complex voice, based on the Model 261e specification in the workspace guidelines (`Buchla Voices Design Spec.md`, Model 261e section) plus the owner decisions locked during co-design on 2026-12-11. Items labelled **clone decision** are deliberate inventions or interpretations where the hardware sources are silent; implement as written.

## 1. Identity and packaging

- Module spoken name: **SGS 301**. Description field subtitle: "Analog Complex Oscillator — sine-core principal oscillator with wavefolder timbre and modulation oscillator, in the Buchla 261e manner."
- Plugin slug: `SGS301`. Brand: Warrior Audio Labs. Test build file: `SGS301-mac-arm64.vcvplugin`.
- Package lives in `SGS Buchla-style Modules/SGS301/`. Monophonic: principal and modulation oscillators are single voices; polyphonic cables use channel 1 only.

## 2. Panel

- Size: **28HP wide (420 px) × standard Rack height (380 px)**.
- Layout: two halves. Left half (x 0–210): Principal oscillator, then Timbre space. Right half (x 210–420): Modulation oscillator, then Internal Modulation and Sync. Outputs along the bottom.
- Grid: within each half, three columns at local x = 35, 105, 175 (right half adds 210) and six rows at y = 48, 100, 152, 204, 256, 308. Assign widgets row-major in tab order within each half:
  - Left half, in order: Principal Frequency, Principal Fine Tune, Principal Pitch CV Input, Principal Audio FM Input, Principal Audio FM Amount, Principal Pitch CV Attenuverter, Timbre Amount, Timbre CV Input, Timbre CV Attenuverter, Symmetry Amount, Symmetry Offset, Symmetry CV Input, High Order Amount, High Order Offset, High Order CV Input, Multiplying Input, Multiplying Amount. (17 widgets; last slot empty.)
  - Right half, in order: Modulation Frequency, Modulation Fine Tune, Modulation Range, Modulation Waveshape, Modulation Waveshape CV Input, Modulation Waveshape CV Attenuverter, Modulation Pitch CV Input, Modulation Audio FM Input, Modulation Audio FM Amount, Modulation Pitch CV Attenuverter, Mod Pitch, Mod Amplitude, Mod Timbre, Mod Index Amount, Mod Index CV Input, Mod Index CV Attenuverter, Sync Mode, Sync Trigger Input. (18 widgets.)
- Outputs: Principal Output at (105, 352), Modulation Oscillator Output at (315, 352).
- Screws: standard four corners. SVG (`res/SGS301.svg`, 420×380): title "SGS 301", subtitle "Analog Complex Oscillator", section labels (Principal, Timbre, Modulation, Internal Mod / Sync, Outputs) and small control labels. All text inside the panel; artwork is secondary.
- Widget creation order is the §4 tab order, independent of grid coordinates.

## 3. Architecture summary

Principal oscillator: sine core (phase oscillator, `sin(2π·phase)`) at 27 Hz–7040 Hz base range. The sine passes Symmetry and High Order transforms (locked order), then the Timbre parallel wavefolder. Internal modulation from the modulation oscillator can reach pitch, amplitude (balanced multiplier), and folder drive, singly or combined. The modulation oscillator is a real second oscillator with its own output, its own pitch/FM inputs, Low/High/Track ranges, and a continuous Sine→Square→Pulse waveshape. Sync couples modulation phase to principal phase (Off/Soft/Hard).

## 4. Tab order (creation order, exact)

Principal: Frequency, Fine Tune, Pitch CV Input, Audio FM Input, Audio FM Amount, Pitch CV Attenuverter.
Timbre: Timbre Amount, Timbre CV Input, Timbre CV Attenuverter, Symmetry Amount, Symmetry Offset, Symmetry CV Input, High Order Amount, High Order Offset, High Order CV Input, Multiplying Input, Multiplying Amount.
Modulation oscillator: Frequency, Fine Tune, Range, Waveshape, Waveshape CV Input, Waveshape CV Attenuverter, Pitch CV Input, Audio FM Input, Audio FM Amount, Pitch CV Attenuverter.
Internal/Sync: Mod Pitch, Mod Amplitude, Mod Timbre, Mod Index Amount, Mod Index CV Input, Mod Index CV Attenuverter, Sync Mode, Sync Trigger Input.
Outputs: Principal Output, Modulation Oscillator Output.

Totals: **24 parameters, 11 inputs, 2 outputs** (37 tab stops).

## 5. Parameters (IDs are build contract)

IDs follow tab order among parameters only:

- Principal: Frequency 0, Fine Tune 1, Audio FM Amount 2, Pitch CV Attenuverter 3.
- Timbre: Timbre Amount 4, Timbre CV Attenuverter 5, Symmetry Amount 6, Symmetry Offset 7, High Order Amount 8, High Order Offset 9, Multiplying Amount 10.
- Modulation: Frequency 11, Fine Tune 12, Range 13, Waveshape 14, Waveshape CV Attenuverter 15, Audio FM Amount 16, Pitch CV Attenuverter 17.
- Internal/Sync: Mod Pitch 18, Mod Amplitude 19, Mod Timbre 20, Mod Index Amount 21, Mod Index CV Attenuverter 22, Sync Mode 23.
- `PARAMS_LEN = 24`.

| Parameter (name pattern) | Widget | Range | Default | Randomize |
|---|---|---|---|---|
| Principal frequency | RoundBlackKnob, log normalised 0–1 → 27–7040 Hz | Custom quantity (§7) | 110 Hz (A2), normalised ≈0.2523 | On |
| Principal fine tune | RoundBlackKnob | −100…+100 cents | 0 | On |
| Principal audio FM amount | RoundBlackKnob | −1…+1 | 0 | On |
| Principal pitch CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Timbre amount | RoundBlackKnob | 0…1 | 0 | On |
| Timbre CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Symmetry amount | RoundBlackKnob | −1…+1 bipolar | 0 | On |
| Symmetry offset | RoundBlackKnob | −1…+1 bipolar | 0 | On |
| High Order amount | RoundBlackKnob | −1…+1 bipolar | 0 | On |
| High Order offset | RoundBlackKnob | −1…+1 bipolar | 0 | On |
| Multiplying amount | RoundBlackKnob | −1…+1 bipolar | 0 | On |
| Modulation frequency | RoundBlackKnob, normalised 0–1 | Range-dependent (§7) | 0.5 (centre) | On |
| Modulation fine tune | RoundBlackKnob | −100…+100 cents | 0 | On |
| Modulation range | CKSS switch | 0 Low, 1 High, 2 Track | 0 Low | **Off** |
| Modulation waveshape | RoundBlackKnob | 0…1 continuous | 0 Sine | On |
| Modulation waveshape CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Modulation audio FM amount | RoundBlackKnob | −1…+1 | 0 | On |
| Modulation pitch CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Mod pitch / amplitude / timbre | CKSS switches | 0 Off, 1 On | 0 Off | **Off** |
| Mod index amount | RoundBlackKnob | 0…1 | 0 | On |
| Mod index CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Sync mode | CKSS switch | 0 Off, 1 Soft, 2 Hard | 0 Off | **Off** |

Names (exact pattern): "Principal frequency", "Principal fine tune", "Principal audio FM amount", "Principal pitch CV attenuverter", "Timbre amount", "Timbre CV attenuverter", "Symmetry amount", "Symmetry offset", "High Order amount", "High Order offset", "Multiplying amount", "Modulation frequency", "Modulation fine tune", "Modulation range", "Modulation waveshape", "Modulation waveshape CV attenuverter", "Modulation audio FM amount", "Modulation pitch CV attenuverter", "Modulation pitch switch" (internal destinations named "Mod pitch", "Mod amplitude", "Mod timbre"), "Mod index amount", "Mod index CV attenuverter", "Sync mode".

## 6. Ports (IDs are build contract)

Inputs in tab order: Principal Pitch CV 0, Principal Audio FM 1, Timbre CV 2, Symmetry CV 3, High Order CV 4, Multiplying Input 5, Modulation Waveshape CV 6, Modulation Pitch CV 7, Modulation Audio FM 8, Mod Index CV 9, Sync Trigger 10. `INPUTS_LEN = 11`.
Outputs: Principal 0, Modulation Oscillator 1. `OUTPUTS_LEN = 2`.

Names: "Principal pitch CV input, 1 volt per octave", "Principal audio FM input", "Timbre CV input", "Symmetry CV input", "High Order CV input", "Multiplying input", "Modulation waveshape CV input", "Modulation pitch CV input, 1 volt per octave", "Modulation audio FM input", "Mod index CV input", "Sync trigger input", "Principal output", "Modulation oscillator output".

## 7. Frequencies, displays, and effective values

All inputs and parameters are sanitised (`isfinite`) and clamped before use. Pitch maths is in semitones relative to A440; frequency = `440 × 2^(semi/12)`; phase increments by `freq × sampleTime`, wrapped to [0,1).

- **Principal base:** `semi = 12·log2(knobHz/440)` with `knobHz = 27 × (7040/27)^v` (log taper, clone decision matching the documented range). Fine tune adds cents/100 semitones. Pitch CV adds `atten × clamp(cv,−10,10) × 12` semitones (1 V/octave at unity attenuator). Audio FM adds `amount × clamp(audio/10,−1,1) × 24` semitones (locked: ±2 octaves at full amount and ±10 V). Internal Mod Pitch adds `index × modNorm × 12` semitones when its switch is on (§9).
- **Principal display quantity:** snapshot `principalDisplaySemi` = base + fine + pitch CV only (audio FM and internal modulation are excluded so the readout does not jitter at modulation rates), updated each sample. Display string: nearest note name and octave (MIDI = 69 + semi), cents deviation from that note (rounded, omitted at 0), and hertz (`%.3g`). Examples: "A2 110 Hz", "A2 +3 cents 110 Hz". `setDisplayValue(hz)` sets the base knob normalised value from hz (clamped 27–7040 Hz), ignoring CV.
- **Modulation frequency:** normalised knob `v`, fine cents `f`.
  - Low: `hz = 0.25 × 256^v × 2^(f/1200)`, display Hz.
  - High: `hz = 27 × (7040/27)^v × 2^(f/1200)`, display Hz.
  - Track: `offsetSemi = (v − 0.5) × 48 + f/100` (−24…+24 semitones, centre = exact follow, locked); `hz = principalTrackingHz × 2^(offsetSemi/12)`, where `principalTrackingHz` is the principal base+fine+pitch-CV snapshot frequency from the previous sample. Display: signed semitones, plus signed cents when the fractional part is non-zero (e.g. "+3 semitones +25 cents", "0 semitones").
  - Pitch CV adds `atten × cv × 12` semitones in Low/High, and the same semitone addition on top of the tracked frequency in Track. Audio FM adds `amount × clamp(audio/10,−1,1) × 24` semitones. Displays in Low/High include fine tune and pitch CV (snapshot), excluding audio FM.
- **Waveshape display:** effective shape `s = clamp(knob + waveAtten × clamp(waveCv/10,−1,1), 0, 1)` snapshot; display nearest named shape (Sine <25%, Square 25–75%, Pulse >75% region boundaries at the morph midpoints) plus percent: "Sine 0%", "Square 50%", "Pulse 100%" style, percent = `round(s × 100)`.

## 8. Waveshaping (locked order and transforms)

Per sample, principal sine sample `x = sin(2π·phase)` passes, in order: Symmetry → High Order → Timbre folder. All-zero settings reproduce `x` exactly (clean sine default, locked).

- **Symmetry (clone formula):** bipolar `S ∈ [−1,1]`. Positive half gain `1 + 0.6S`, negative half gain `1 − 0.6S`, then soft-normalise `y = tanh(1.2·y)/tanh(1.2)`. Independent of Timbre; works at Timbre 0.
- **High Order (clone formula):** bipolar `H ∈ [−1,1]`, a waveshaping morph, **not** a highpass filter. For H ≥ 0 it morphs toward a spike waveform concentrated at the sine peaks, `spike = sinθ × exp(3(|sinθ| − 1))` evaluated on the pre-High-Order signal's phase, suppressing the fundamental relative to the peak harmonics; for H < 0 it morphs toward a reinforced fundamental (mellower). Blend factor is |H|.
- **Timbre folder (locked architecture):** five parallel folding stages summed with the direct signal. Stage thresholds: 0.25, 0.40, 0.55, 0.70, 0.85. Stage drive lights progressively with folder amount `d`: `stageGain_i = clamp(d × 1.5 − i × 0.12, 0, 1)`. Each stage folds `x × (1 + 2·stageGain_i)` into [−threshold, threshold] by triangle reflection (maximum 3 reflections, then clamp), normalised by its threshold, weighted equally; the folder output is the equal sum of the active stages normalised to unity at full drive. At `d = 0` the output is exactly the direct signal. Thresholds/weights are clone decisions recorded in code comments.
- **Effective parameters:** Symmetry `S = clamp(amount + offset + clamp(symCv/10,−1,1), −1, 1)` (locked summing model; identically for High Order `H`). Timbre drive `d = clamp(amount + timbreAtten × clamp(timbreCv/10,−1,1), 0, 1)` (locked). Multiplying: `m = clamp(multAmount × clamp(multIn/10,−1,1), −1, 1)` when Multiplying Input is connected, else 0; then `d`, `S`, `H` are each scaled by `(1 + m)` and re-clamped to their ranges (locked).

## 9. Modulation oscillator and internal routing

- **Waveform:** from phase `p` and effective shape `s` (§7): s ≤ 0.5 morphs sine→square; s > 0.5 morphs square→pulse, pulse width from 0.5 at Square to 0.1 at Pulse, bipolar ±1. No sawtooth setting exists. Normalised waveform `modNorm ∈ [−1,1]`; Mod Oscillator audio output = `modNorm × 5` volts.
- **Index:** `index = clamp(indexAmount + indexAtten × clamp(indexCv/10,−1,1), 0, 1)` (locked). Destinations apply only when their switch is On:
  - **Mod Pitch:** `+ index × modNorm × 12` semitones to principal (§7).
  - **Mod Amplitude:** balanced multiplier `folderOut × ((1 − index) + index × modNorm)` (locked formula; index 1 = ring modulation with carrier suppression at modulation zero crossings).
  - **Mod Timbre:** `index × modNorm` added to folder drive `d` before clamping (locked; Symmetry/High Order unaffected).
- **Process order per sample:** update modulation pitch (using previous sample's principal tracking snapshot in Track), apply Sync (§10), advance modulation phase and compute `modNorm`; then advance principal phase using its total semitone pitch including Mod Pitch; then waveshape and amplitude-modulate the principal. One-sample latency in the tracking snapshot is acceptable and documented.

## 10. Sync (locked definitions)

- **Hard:** modulation phase resets to 0 on each principal phase wrap and on each Sync Trigger rising edge.
- **Soft:** before advancing the modulation phase, nudge it toward the principal phase by wrapped phase error × `1 − exp(−dt/0.02)` (20 ms pull, clone constant). Sync Trigger input has no effect in Soft.
- **Off:** free-running.

## 11. Defaults, reset, randomize

- New module: Principal 110 Hz, fine tunes 0, all attenuators +100%, audio FM amounts 0, Timbre/Symmetry/High Order/Multiplying all 0, Modulation Range Low with knob centred (4 Hz, Sine), Mod switches Off, Mod Index 0, Sync Off. Clean sine principal, slow sine modulation oscillator available at its output.
- `onReset`: Rack restores parameter defaults; module resets both phases to 0, edge histories cleared, snapshots recomputed next sample. No clicks are intentionally emitted; phases restart at zero crossings of the sine.
- Randomize: continuous parameters randomize; Range, Mod Pitch/Amplitude/Timbre, and Sync Mode switches have `randomizeEnabled=false`.
- No stored JSON state (all behaviour is parameters); no `dataToJson` override.

## 12. Factory presets (four, locked set)

Files in `presets/SGS301/*.vcvpreset`. Common: Principal 110 Hz, fine tunes 0, pitch attenuators +100%, audio FM amounts 0, unless stated. Knob values below are human values; build converts to normalised/log values from §7 formulas.

| Preset | Principal/Timbre | Modulation oscillator | Internal routing |
|---|---|---|---|
| Rich Timbre Sweep | Timbre 65%, Symmetry +20%, High Order +10% | Low, 4 Hz, Sine | Mod Timbre On, Index 50% |
| FM Metallic | Timbre 35% | Track (0 semitones), Square | Mod Pitch On, Index 70%; Sync Hard |
| Ring Modulated | Timbre 20% | High, 440 Hz, Sine | Mod Amplitude On, Index 100% |
| Slow Modulation | Timbre 40%, Symmetry −20% | Low, 1 Hz, Sine | Mod Timbre On and Mod Pitch On, Index 35% |

## 13. Package file structure (build contract)

```
SGS301/
  Makefile
  plugin.json               (slug SGS301, name "SGS 301", brand Warrior Audio Labs, version 2.0.0, GPL-3.0-or-later)
  src/plugin.cpp
  src/SGS301.cpp            (module + widget per §§2–6)
  src/Waveshaper.hpp        (Rack-free: symmetry, high-order, folder, mod waveform, sync helpers)
  res/SGS301.svg            (420×380 panel per §2)
  presets/SGS301/*.vcvpreset (four files per §12)
```

Build/package/install only on owner go-ahead, per `docs/Build-Checklist.md` Gate 8.

## 14. Verification plan (build gates)

Per `docs/Build-Checklist.md`, plus SGS 301-specific tests (standalone harness against `Waveshaper.hpp` and pitch maths):

1. Clean sine: all timbre controls zero → principal output is a sine at the knob frequency (±0.1% after settling), no added harmonics above measurement noise.
2. Symmetry at ±1 produces even harmonics absent at 0; High Order at +1 reduces measured fundamental relative to peak harmonics and is not a linear filter (output at Timbre 0 with a sine input is non-sinusoidal).
3. Folder: Timbre amount sweeps progressively; stage thresholds light in order; amount 0 is transparent.
4. Pitch: 1 V Pitch CV at unity attenuator doubles frequency; +12 semitones per volt; audio FM at full amount with ±10 V input approaches ±24 semitone deviation.
5. Track: with principal at 220 Hz via CV, modulation oscillator at 0 offset measures 220 Hz; at +12 semitones offset measures 440 Hz.
6. Internal mod: Mod Pitch at index 1 with a sine modulation oscillator swings ±12 semitones; Mod Amplitude at index 1 nulls the principal at modulation zero crossings (ring behaviour); Mod Timbre alone sweeps folder drive without pitch change.
7. Sync: Hard resets modulation phase at each principal wrap (phase-aligned waveform capture); Soft converges phase error toward zero within ~100 ms at equal frequencies.
8. Displays: principal quantity strings match §7 examples at representative values; waveshape display names/percents at 0/50/100%.
9. Static: 24 params / 11 inputs / 2 outputs once each in §4 order; no duplicate names; switch label counts; widgets inside 420×380.
10. Compile clean + `-Wall -Wextra` syntax clean. Owner VoiceOver/ear test at build-cycle end.

## 15. Clone decisions and deviations summary

- Waveshaper order Symmetry/High Order then folder; five-stage parallel folder with invented thresholds (§8).
- Symmetry and High Order exact transforms are clone formulas realising the documented behaviour; High Order is not a filter.
- Multiplying Input scaling model (§8) — hardware internal arrangement unpublished.
- Internal modulation depth mappings (§9) and sync pull constant (§10) are clone choices realising the documented behaviour.
- Hardware preset-bus and MIDI note-on sync are replaced by Rack ports (Sync Trigger input, pitch CV); no remote preset storage beyond Rack presets.
- Principal/modulation pitch ports are Rack 1 V/octave only, per the global owner decision; no Buchla 1.2 V/octave mode.

## 16. Acceptance criteria

Complete when implemented exactly as above, Build Checklist Gates 1–8 pass, the four presets load and fully determine the documented sounds, packaging/installation is hash-verified on go-ahead, and the plain-English completion report is delivered with owner runtime testing pending at build-cycle end.
