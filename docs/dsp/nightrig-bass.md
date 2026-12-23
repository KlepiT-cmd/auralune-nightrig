# Nightrig Bass — signal path, sources and measurements

Effects for a bass track: electric bass, and synth or upright bass where the sound fits. It processes audio; the octaver and the
synth follow the note being played, but it takes no MIDI. Module id `nightrig.bass`, code in `modules/bass`, amplifier engine
shared with Nightrig Amp (`modules/amp`), pedals and effects in `modules/pedals`.

Trim → gate → compressor → octaver → synth → envelope filter → drive → head → cabinet and microphone ↔ **DI Blend** →
chop → modulation → delay → reverb → level

- The DI signal is taken after the envelope filter and before the drive, and delayed to line up with the head.
- **Clean Lows** keeps the bottom out of the drive pedal; **Blend** mixes the undistorted bass back in.
- **Dry Lows** keeps the bottom out of modulation, delay and reverb (0 = off). The two tremolos always move the whole sound.

Nothing has been tuned on a recorded bass yet: all settings were made on a synthesised bass line, by measurement.

## How the heads are modelled
`HeadEngine` runs from a table (`BassModels.cpp`). Tube heads use the method in [nightrig-amp.md](nightrig-amp.md). New for bass:
transistor stages (clean up to a limit, no grid charging, no sag), tone controls given as frequency and range, a second contour
switch, and a clean path that can be mixed with a distorted one.

| Archetype | Refers to | Basis |
|---|---|---|
| American Tweed Bass 59 | Fender 5F6-A | circuit topology and commonly quoted component values; channels jumpered |
| American Flip-Top 64 | Ampeg B-15N | tone control ranges from the maker's manual of the Heritage reissue; stages typical |
| American Tube Stack 70 | Ampeg SVT | tone ranges, five mid frequencies' span, Ultra Hi/Lo from the SVT-CL manual; stages typical; mid frequency is continuous |
| British Bass 100 | Marshall 1992 | as the 100 W guitar head, with bass values typical for the model; channels jumpered |
| American Solid-State 69 | Acoustic 360 | **typical values only:** no published control data was found |
| American Solid-State 83 | Gallien-Krueger 800RB | four bands as in the manual; it gives no dB ranges, so ±12 dB is an assumption; crossover and bi-amping omitted |
| American Hybrid 350 | Hartke HA3500 | tube/transistor preamp mix as in the manual; its ten-band equaliser is reduced to four bands, compressor omitted |
| Modern Bass Drive | Darkglass Microtubes B7K | bands and ranges from the manual (mid frequencies fixed); clipping stages typical; Growl and Crush are our own two voices |

**None has been compared with the real amplifier.** The archetype names in the first column are proposals, not yet approved by the owner.

## Cabinets
Eight synthesised responses, voiced by hand, not measurements: 4×10 Open American Tweed, 1×15 Closed Flip-Top, 8×10 Sealed, 4×12 Closed
British Bass, 1×18 Folded Horn, 4×10 Ported with Horn, 4×10 Aluminium Cone, 2×12 Modern with Tweeter. "Matched to Head" picks one
per head. Microphones: Dynamic, Ribbon, Condenser and Large Dynamic. An own impulse response can be loaded.

## Pedals
- **Drives:** Warm Preamp, Round Overdrive, Grind, Wool Fuzz, Ripped Fuzz, Octave Growl. They run in the oversampled part of the head.
- **Octaver:** isolates the fundamental and builds the octave below and above from its phase.
- **Synth:** Saw, Square, Sub Saw or Fat oscillator locked to the note, through a low-pass that opens with the playing.
- **Envelope filter:** Low-Pass Up, Band-Pass Up, Low-Pass Down; the bottom end stays.
- **Compressor, chop, modulation, delay, reverb:** see `nightrig-pedals.md` and `nightrig-keysfx.md`.

The note follower covers 28–400 Hz and **hears one note at a time**. Chords and double stops confuse the octaver and the synth.
It was tested on every note of a synthesised five-string bass (within 35 cents); a real bass with fret noise is harder.

## Gain staging
Every head and channel plays at matched loudness at its default panel (tested, −20 dBFS RMS on the synthesised line). The meters
show input and output; there is no limiter at the end.

## Aliasing of the heads (1 kHz at −6 dBFS, default panel, 48 kHz)
Strongest non-harmonic component below 20 kHz, relative to the strongest harmonic (tested against −60 / −80 / −100 dBc):

| Head | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| American Tweed Bass 59 | −153 | −151 | −148 |
| American Flip-Top 64 | −100 | −105 | −126 |
| American Tube Stack 70 | −95 | −100 | −108 |
| British Bass 100 | −89 | −102 | −106 |
| American Solid-State 69 | −151 | −151 | −152 |
| American Solid-State 83 | −150 | −152 | −152 |
| American Hybrid 350 | −152 | −152 | −154 |
| Modern Bass Drive, Growl | −151 | −153 | −152 |
| Modern Bass Drive, Crush | −104 | −148 | −149 |

Higher tones, higher gain, the drive pedals on top of a head and other sample rates have not been recorded.

## Latency and CPU
Latency at 48 kHz: 37 / 39 / 40 samples (Eco / Normal / Ultra), about 0.8 ms.
`nightrig-bench nightrig.bass`, block 256 at 48 kHz, % of one core of the cloud build machine (single run):

| Sound | Eco | Normal | Ultra |
|---|---|---|---|
| Tube heads | 4.0–4.5 | 5.9–6.5 | 9.5–10.8 |
| Transistor and hybrid heads | 3.5–3.9 | 4.9–5.8 | 7.6–9.6 |
| Modern Bass Drive | 4.1 | 6.2 | 10.1 |
| Tube Stack, all effects | 7.0 | 9.3 | 14.0 |

## Not in this version
Dual cabinet or microphone, bi-amping, ten-band equaliser, NAM captures, tuner, chords in octaver and synth.
