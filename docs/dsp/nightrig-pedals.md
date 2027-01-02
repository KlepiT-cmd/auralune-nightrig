# Pedalboard — signal path, sources and measurements

The pedals live in `modules/pedals`, independent of the amplifier, so other instruments can use them later.
Nightrig Amp is the first host. Order (fixed in this version):

trim → gate → **compressor → wah → drive** → head → cabinet → **modulation → delay → reverb** → output level.

Every pedal is off by default; with all pedals off the amplifier renders bit-identically to the version without them.
No pedal adds latency: the drive runs inside the head's oversampled section.

## Pedals
- **Compressor:** 5:1, soft knee, 4 ms attack, 180 ms release. Sustain lowers the threshold; make-up gain keeps normal playing equally loud.
- **Wah:** resonant band-pass (Q 4.5) from 350 Hz to 2.3 kHz. *Auto* follows picking strength from the set position, *Pedal* follows Position (automate it or map it in the host).
- **Drive:** eight circuits described as data (`driveModels()`): Clean Boost, Green Drive, Transparent Drive, Bluesbreak, Distortion,
  Silicon Fuzz, Germanium Fuzz, Octave Fuzz. The model is coupling filter → gain with limited bandwidth → clipper (diode knees in volts)
  → optional clean blend, second clipper and octave rectifier → voicing → tone. Values are typical for each circuit family; none is a
  component-level copy of a product and none has been compared with a real pedal. Germanium temperature drift and pickup interaction are not modelled.
- **Modulation:** chorus, flanger, phaser (six stages), tremolo. The two sides run a quarter cycle apart, except in the tremolo.
- **Delay:** 20–1500 ms, stereo or ping-pong, filtered and gently saturating repeats. Changing the time glides like tape. No tempo sync yet.
- **Reverb:** eight-line feedback delay network voiced as spring, room, plate or hall. The spring has a chain of 96 all-passes for its chirp.
  Decay is the low-frequency RT60; damping makes the measured broadband value about 20 % shorter.

Delay and reverb ring out when switched off, also when a preset switches them off (spillover), and the reported tail
includes the ring-out. Changing the reverb type fades the old tail out instead.

The reported tail never exceeds 30 s, in any module, because hosts wait and bounce that long. With the longest Time and Feedback near
maximum the repeats last longer: at 1.5 s and full Feedback they are only 15–34 dB down after 30 s (depending on Tone) and need
50 s or more to fall by 60 dB. To keep all of it in a bounce, extend the selection in the host.

## Gain staging
Drive Level 5 is unity loudness at Drive 5 within ±2.5 dB for a −10 dBFS peak guitar signal (tested); Clean Boost adds its gain on top.
Mix at 5 or below leaves the direct sound of delay and reverb at full level.

## Aliasing of the drive (1 kHz at −6 dBFS, Drive 5, 48 kHz)
Strongest non-harmonic component below 20 kHz, relative to the strongest harmonic:

| Pedal | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| Clean Boost, Transparent Drive, Bluesbreak | −149 or better | −149 or better | −152 or better |
| Green Drive | −121 | −152 | −152 |
| Distortion | −88 | −122 | −146 |
| Silicon Fuzz | −58 | −67 | −81 |
| Germanium Fuzz | −70 | −94 | −128 |
| Octave Fuzz | −56 | −66 | −85 |

The Silicon and Octave fuzz miss the general budget (−60 / −80 / −100 dBc) in every mode; the test uses −50 / −62 / −72 dBc.
Higher tones, higher Drive settings and other sample rates have not been recorded.

**Delay repeats** pass a gentle saturator with first-order antiderivative anti-aliasing at the base rate, in every quality mode.
Delay alone, wet only, 1 / 7 / 9 kHz: −149 / −115 / −109 dBc at −6 dBFS (inside the general budget, tested) and −150 / −91 / −86 dBc
at 0 dBFS (misses the Ultra figure).

## CPU
All six pedals together, block 256 at 48 kHz, one core, amplifier included: Eco 5.2–8.1 %, Normal 6.6–9.5 %, Ultra 9.5–14.7 %
(`nightrig-bench nightrig.amp pedals`; single runs vary by a few percent points). Without pedals see `nightrig-amp.md`.
