# Nightrig Keys FX — signal path, sources and measurements

Effects for a keyboard track: piano, electric piano, organ, clav, synth. It processes audio and plays no notes itself;
the playable instrument is the separate "Nightrig Keys" of the catalogue (§4.7). Module id `nightrig.keysfx`, code in
`modules/keysfx`, effects shared with the amplifier in `modules/pedals`.

trim → **voice** (body, attack, tone, strings, width) → **compressor → wah → drive → modulation → rotary speaker → delay → reverb** → level

With everything off and the voice knobs in their neutral place, the output is the input, bit for bit, delayed by the reported
latency (tested for every keyboard and quality). A fresh plugin opens with the Grand Piano sound, which is not neutral.

## Keyboards
`keyboards()` in `KeyVoice.cpp` holds each one as data: where the voice knobs act, what they are called and which effects are
switched on when it is chosen. The values follow the typical register and attack noise of each kind of
instrument; none was measured on a real one, and they have only been run on synthesised test tracks so far.

- **Body:** ±7–8 dB band around the instrument's low mids. **Tone** (Lid, Air, Bell, Edge, Bite): gentle high shelf, ±7–9 dB.
  Both add a filtered copy of the signal, so turning them never swaps filter coefficients.
- **Attack** (Hammer, Tine, Click, Pluck): raises or softens onsets above a split frequency. A fast and a slow level reading are
  compared; held notes stay as they are.
- **Strings / Ring:** twelve damped comb resonators a semitone apart, fed by the playing, like strings with the pedal down.
  Fixed to A = 440 Hz equal temperament. Not offered on organ, reed piano and synth.
- **Width:** 0 = mono, 5 = unchanged, 10 = double side signal.

## Effects
- **Compressor, wah, delay, reverb, chorus, flanger, phaser, tremolo:** see `nightrig-pedals.md`. Compressor and wah listen to
  the louder side, so the stereo picture stays put.
- **Stereo Tremolo:** the two sides move in opposite directions. **Scanner Vibrato:** 0.3–2.1 ms swept delay; Mix 5 gives the
  chorus-vibrato, Mix 10 pure vibrato.
- **Drive:** Tube Warmth, Electric Bark, Organ Overdrive, Grit, run by the guitar pedal's circuit model with their own values.
  The output level takes back most of a Drive change.
- **Rotary Speaker:** mono sum, fourth-order crossover at 800 Hz, horn (0.8 / 6.7 turns per second) and drum (0.67 / 5.7) turning in
  opposite directions. Pitch shift, level and tone come from the distance and angle between each rotor and two microphones.
  Changing speed takes time like a motor (Motor knob); Brake lets the rotors run out. Cabinet reflections are not modelled.

No tempo sync yet, and the rotary speed is a parameter to automate or map in the host, not a MIDI input.

## Gain staging
Starter sounds are within ±3 dB of the input, factory presets within ±4 dB, for chords peaking about −10 dBFS (tested).
Drive Level 5 stays within ±3 dB from Drive 1 to 9 (tested).

## Latency
40 samples at 48 kHz in every quality mode, also with the drive off: the longest oversampler path sets it and the others are
padded, so neither switching the drive nor the quality shifts the track.

## Aliasing of the drive (1 kHz at −6 dBFS, Drive 5, 48 kHz)
Strongest non-harmonic component below 20 kHz, relative to the strongest harmonic (tested against −60 / −80 / −100 dBc):

| Drive | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| Tube Warmth | −155 | −152 | −150 |
| Electric Bark | −148 | −153 | −150 |
| Organ Overdrive | −127 | −152 | −152 |
| Grit | −81 | −115 | −149 |

Higher tones, higher Drive settings and other sample rates have not been recorded.

## CPU
`nightrig-bench nightrig.keysfx`, block 256 at 48 kHz stereo, % of one core of the cloud build machine (single run):

| Sound | Eco | Normal | Ultra |
|---|---|---|---|
| Grand Piano | 1.9 | 2.1 | 2.1 |
| Upright Piano | 2.3 | 2.5 | 2.0 |
| Tine Electric Piano | 2.4 | 3.5 | 5.8 |
| Reed Electric Piano | 3.9 | 4.8 | 5.5 |
| Tonewheel Organ | 2.8 | 3.9 | 5.6 |
| Funk Clav | 1.7 | 2.4 | 3.8 |
| Synth & Pads | 1.5 | 1.5 | 1.5 |
| Grand Piano, all effects | 3.7 | 4.4 | 8.3 |
