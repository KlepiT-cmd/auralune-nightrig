# Nightrig Keys FX — signal path, sources and measurements

Effects for a keyboard track: piano, electric piano, organ, clav, synth. It processes audio; its layer can follow the notes
it hears, but it takes no MIDI. The playable instrument is the separate "Nightrig Keys" of the catalogue (§4.7). Module id `nightrig.keysfx`, code in
`modules/keysfx`, effects shared with the amplifier in `modules/pedals`.

trim → **voice** (body, attack, tone, strings, width) → **compressor → wah → drive → (+ layer) → lo-fi → chop → modulation → rotary speaker → delay → reverb** → level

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

- **Layer:** a string section or synth that plays along with the notes it hears. 61 semitone resonators (C2–C7) listen to the
  instrument before the compressor; a note counts when it stands out from its neighbours and is louder than the overtones of lower
  notes would explain. Up to 12 notes sound at once, each from two detuned band-limited oscillators. Sounds: Strings, High
  Strings (an octave up), Saw Synth, Chip (narrow pulse, an octave up), Dark Organ (sines, strong octave) and Bell (sines whose
  upper partials sit 5 % of the pitch below the harmonics). Dry sets how much of the instrument stays; 0 leaves only the layer. Swell 4 ms–1 s, Release 0.28–7.8 s to −60 dB,
  after up to 0.7 s in which the note is still being recognised.
  Level 5 sits about 5 dB below the instrument.
- **Lo-Fi:** 2–16 bits and 1–48 kHz sample rate without filtering; the folded tones are the effect.
- **Chop:** cuts the sound into slices of 1/2 to 1/32 note. Pulse opens on the beat and closes halfway; Reverse plays the slice
  before backwards; Stutter repeats the start of the slice; Scratch pulls the sound back and lets it catch up. It follows the
  song position of the host between 40 and 400 bpm. Tempo ramps are followed gradually; after a jump of more than 10 ms, a loop or
  pressing Play, the old and the new slice crossfade over 5 ms. Without a tempo (standalone, native module) it runs at 120 bpm from
  the first sample; outside 40–400 bpm it runs freely at the nearer limit and leaves the song's grid.

The rotary speed is a parameter to automate or map in the host, not a MIDI input. The delay time is not synced to the tempo yet.

### Limits of the layer
It recognises notes from sound, so it is not perfect. On the synthesised test chords of up to five notes every played note was
found on piano, tine piano and pad; octaves of a loud note sometimes join in quietly, and the top
note of a full seven-note chord can go missing. An organ's drawbars are notes of their own to it, so it plays those
too. Notes below C2 are ignored, very fast runs blur, and it has not been tried on recorded instruments.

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

Layer oscillators run at the host rate with rounded corners. Strongest component more than 3 % away from any harmonic, below
20 kHz, Tone 5, 48 kHz, following a sine at C4 / C5 / C6 / C7: Strings −56 / −99 / −89 / −79 dB, High Strings −67 / −86 / −74 / −53,
Saw Synth −73 / −95 / −82 / −74, Chip −84 / −81 / −69 / −46. Dark Organ and Bell are sums of sines that leave out anything above
0.45 of the sample rate, so they do not fold.

Higher tones, higher Drive settings and other sample rates have not been recorded.

## CPU
`nightrig-bench nightrig.keysfx`, block 256 at 48 kHz stereo, % of one core of the cloud build machine (single run):

| Sound | Eco | Normal | Ultra |
|---|---|---|---|
| Grand Piano | 2.1 | 2.6 | 3.0 |
| Upright Piano | 3.9 | 3.8 | 3.8 |
| Tine Electric Piano | 4.4 | 5.8 | 8.6 |
| Reed Electric Piano | 5.4 | 7.0 | 8.2 |
| Tonewheel Organ | 4.9 | 5.5 | 8.0 |
| Funk Clav | 1.8 | 3.2 | 4.0 |
| Synth & Pads | 1.9 | 1.5 | 1.5 |
| Hybrid Rock Piano | 3.7 | 4.1 | 4.3 |
| Grand Piano, all effects | 7.7 | 7.2 | 7.5 |

## Changing the keyboard
In the editor a keyboard brings its starter settings, or the settings it was last left with. These are saved in the project, not in
presets. Automating the Keyboard parameter from the host changes the voice model only and leaves every other setting alone.
Nightrig Drum FX behaves the same way.
