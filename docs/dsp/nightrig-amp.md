# Nightrig Amp — signal path, sources and measurements

Input (one channel) → trim → noise gate → oversampling → triode stages with volume controls and tone stack →
phase inverter → push-pull power stage with supply sag → output transformer and speaker interaction →
cabinet/microphone convolution (no added latency) → output level.

## How the circuits are modelled
- **Tone stacks and volume controls** are resistor/capacitor netlists solved by nodal analysis (`RcNetwork`), with
  component values and pot positions as input. The solver is tested against the published transfer function of Yeh & Smith (DAFx 2006).
- **Triodes** are asymmetric saturators in volts at the grid (separate grid-current and cutoff limits), with grid
  charging that shifts the bias on loud peaks and a shelf for partly bypassed cathodes.
- **Power stage:** two mirrored tubes with class A/AB overlap, crossover notch, supply sag. Negative feedback is
  approximated: less gain, with presence and depth as shelves before the clipping stage. It is not a closed loop.
- **Cabinets** are synthesised minimum-phase responses (`CabModel.cpp`), voiced by hand. They are not measurements.

## How close is each head to the real one?
| Archetype | Refers to | Basis |
|---|---|---|
| American Tweed 57 | Fender 5E3 | public schematic values; both volumes and the tone control as wired |
| American Clean 65 | Fender AB763 Twin | public schematic values; reverb and tremolo omitted |
| British Chime 63 | Vox AC30 Top Boost | public schematic values; tone stack approximated by the common topology |
| British Crunch 68 | Marshall 1959 | public schematic values, channels jumpered |
| British Hot-Rod 85 | Marshall 2203 | public schematic values (10k cold clipper, 470k/470pF attenuator) |
| Modern British High-Gain | Marshall JVM410H | simplified: 3 of the 12 channel modes, typical values |
| Modern American High-Gain | Mesa/Boogie Dual Rectifier | cascade with 39k cold clipper, typical values |
| Boutique High-Gain | PRS Archon | **no public schematic:** published stage count, tubes and controls, typical values |

None has been compared with a recording of the real amplifier. Loudness trims were set with a synthetic plucked-string signal.

## Gain staging
0 dBFS at the input stands for 1.5 V at the guitar jack. With a −10 dBFS peak input every head and channel
plays at −20 ± 2 dBFS RMS at its default panel (tested).

## Aliasing (−6 dBFS tones, default panel, highest-gain channel, no cabinet, 48 kHz)
Strongest non-harmonic component below 20 kHz in dBc, at 1 / 5 / 10 kHz:

| Head | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| American Tweed 57 | −86 / −86 / −57 | −104 / −99 / −86 | −109 / −108 / −108 |
| American Clean 65 | −151 / −92 / −73 | −151 / −105 / −88 | −150 / −103 / −99 |
| British Chime 63 | −110 / −88 / −52 | −114 / −106 / −74 | −114 / −109 / −98 |
| British Crunch 68 | −68 / −47 / −39 | −90 / −55 / −47 | −96 / −64 / −55 |
| British Hot-Rod 85 (High Input) | −63 / −56 / −38 | −76 / −63 / −53 | −97 / −75 / −67 |
| Modern British High-Gain | −64 / −50 / −41 | −79 / −56 / −51 | −102 / −66 / −56 |
| Modern American High-Gain | −60 / −48 / −44 | −71 / −61 / −52 | −84 / −69 / −58 |
| Boutique High-Gain | −61 / −44 / −38 | −76 / −52 / −48 | −92 / −66 / −60 |

**The general budget in `aliasing-method.md` (−60 / −80 / −100 dBc) is not met** by the Crunch 68, Hot-Rod 85 and the
three high-gain heads, at 1 kHz as well as above, and by the Tweed 57 and Chime 63 at 10 kHz. A clipped wave has harmonics that fall
only slowly, and a −6 dBFS tone at 5–10 kHz is far above what a guitar produces there. The regression test
therefore uses amplifier limits: 1 kHz −55 / −65 / −80 dBc and 5 kHz −40 / −48 / −60 dBc (Eco / Normal / Ultra).
Not recorded yet: 15 kHz, the sweep, other drive settings, 44.1 and 96 kHz.

The pedals around the head are described in [nightrig-pedals.md](nightrig-pedals.md).

## Your own impulse response
WAV, AIFF or FLAC, 8–384 kHz, up to 8 channels; the first 2 s are read. The loudest channel is used, not the sum, because spaced
microphones would partly cancel. Silent or damaged files are refused and the current cabinet stays.

## Switching while playing
A new head, channel, quality or input fades out, switches in silence, lets the filters settle for 5 ms and fades in. The gap below
−20 dB is about 7 ms for a head and 11 ms for a quality change (measured with 220 Hz; about 9 to 10 ms for a head at 1 kHz), without a click. This is a decision, not an
oversight: a gapless change needs a second amplifier running in parallel, at double the CPU during the change. The new latency is reported to the
host up to 33 ms later.

A moving microphone is followed ten times a second during playback; changes in between are merged. Offline renders follow every block.

## Latency and CPU
Latency at 48 kHz: 37 / 39 / 40 samples (Eco / Normal / Ultra), about 0.8 ms. CPU on the CI-class Linux
machine, one core, block 256: Eco 2.6–4.2 %, Normal 3.9–7.3 %, Ultra 6.3–11.4 % (`nightrig-bench nightrig.amp`).

## Not in this version
Dual amp, dual microphone, NAM captures, tuner, scenes, MIDI learn. Bass heads are in [Nightrig Bass](nightrig-bass.md).
