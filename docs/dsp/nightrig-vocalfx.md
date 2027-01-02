# Nightrig Vocal FX — signal path, sources and measurements

Effects for one voice: singing, rap, screams, speech. It processes audio and takes no MIDI. Module id `nightrig.vocalfx`, code in
`modules/vocalfx`, shared effects in `modules/pedals`.

trim → clean-up → tune → **voice** (chest, nose, presence, air, width) → compressor → drive → (+ harmonies) → robot → double →
small speaker → chop → modulation → delay → reverb → level

With everything off and the voice knobs at 5, the output is the input, bit for bit, delayed by the reported latency (tested for
every voice and quality). A fresh plugin opens with the Lead Vocal sound, which is not neutral. Key and scale belong to the song:
choosing a voice or a factory sound in the editor leaves them alone (loading a preset file sets them).

Tuned by measurement on a synthesised singer; the pitch engine was also checked on one spoken sentence of the CMU ARCTIC corpus
and on the same sentence re-sung with a vocoder. Refined on 2026-12-23 on a dry recording of a male singer (2:14, mostly A♯2–A♯3), measured,
not judged by ear. None of these recordings is in the repository.

## Pitch engine (`PitchEngine`)
- **Tracker:** 65–1100 Hz, one reading every 4 ms. Normalised square difference of the newest 16 ms with the signal one period earlier,
  on a copy band-limited to 1.8 kHz. Short periods are measured over up to four of them. A strong second harmonic makes half the
  period look good, so a shorter period only wins when it matches nearly as well as the best one. A leap needs two readings that agree;
  a reading far above the usual pitch (an h that rings) has to last 100 ms before it counts.
- **Tune:** the correction towards the nearest note of the scale, times Amount, smoothed with 0 (Speed 10) to 400 ms (Speed 0).
  A note is kept until another one is clearly nearer. After a pause a phrase starts uncorrected.
- **Re-singing:** pitch-synchronous overlap-add (the textbook TD-PSOLA idea): grains of two periods, kept in phase by comparing
  waveforms, are laid down at the new pitch. Formants stay where they are; Formant resamples the grains (±12 st).
  Consonants and breaths pass at their own pitch, sample for sample when nothing is shifted. Where the voice starts, the first pulse is put where it was sung, so an uncorrected voice
  comes out nearly as it went in.
- **Harmonies:** up to three more such singers, each on scale steps from the note that is sung, 4–13 ms later and a few cents off. They get
  the tone and the level rides of the lead but not its drive. In the chromatic scale the intervals are fixed (major third up, fifth, octave).

One voice at a time: choirs, reverb or music on the track confuse the tracker. Key detection and a graphical note editor do not exist yet.

## Other blocks
- **Clean-up:** 12 dB/oct low cut; de-esser that compares the band above 5.2 kHz with the whole voice, so it works at any level; pop filter
  that thins below 140 Hz while the low end outweighs the rest (at 5 it takes 75 % of it); Breath lowers what has no pitch for 45 ms and lies 13 dB below the
  singing, 16 dB if it hisses like an s (up to 24 dB); gate with 120 ms hold, off at −80 dB.
- **Compressor:** a slow stage follows the average level (about 3:1), a quick one catches peaks 9 dB above it (5:1). Automatic make-up.
- **Robot:** 20-band vocoder, 100 Hz–9.5 kHz, with its own carrier on the sung note (Robot: a fixed A2). Consonants switch to noise.
- **Double:** two or four copies, 13–34 ms late, wandering by up to 3.5 ms, without the range below 160 Hz; Slap is one at 95 ms.
- **Small Speaker:** low cut, resonance, first-order antialiased clipping, steep high cut; Crush adds the shared lo-fi converter.
- **Duck:** turns delay or reverb down by up to 26 dB while the voice sounds. It listens to the voice as late as the voice is heard.
- **Listening:** pitch and Duck hear the mean of both sides; when the sides cancel, their difference is added (`core/MonoKey.h`).

## Latency
40 samples at 48 kHz in every quality mode. Tune adds 20 ms (960 samples) while it is on: 1000 samples, 20.8 ms. Switching it changes
the reported latency, so automate Amount instead of the switch. Bypass and delta follow the change without a jump. Robot and
harmonies add no latency; harmonies sound 20 ms after the lead when Tune is off.

## Measurements
| What | Result |
|---|---|
| Tracker error on steady vowels, D2–A5, 44.1–192 kHz | below 6 cents (tested) |
| Tracker against librosa pYIN, re-sung sentence | median 5 cents apart, 0.5 % of readings off by more than a semitone, no octave errors |
| Tracker against librosa pYIN, spoken sentence | median 19 cents apart, 10 % off by more than a semitone, no octave errors; quiet word edges count as unpitched |
| Re-sung sentence, distance from the scale | median 21 → 0.8 cents, 90 % 49 → 9 cents (Amount 10, Speed 10) |
| Tracker against librosa pYIN, recorded singing | median 5 cents apart, 3 % off by more than a semitone |
| Recorded singing, distance from the scale | median 39 → 1 cents, 90 % 81 → 29 cents (Amount 10, Speed 10) |
| Recorded singing through Tune with Amount 0, difference from the original | median −15 dB per 20 ms, largest where words start and end |
| The four hardest plosives in that recording, peak level below 120 Hz (De-Pop 5) | 8–13 dB lower |
| Energy half way between the harmonics after shifting, steady vowel | −57 dB or better |

### Aliasing of the drive (1 kHz at −6 dBFS, Drive 5, 48 kHz)
Strongest non-harmonic component below 20 kHz, relative to the strongest harmonic (tested against −60 / −80 / −100 dBc):

| Drive | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| Preamp Warmth | −149 | −150 | −150 |
| Tube Shout | −142 | −151 | −153 |
| Torn Preamp | −86 | −121 | −146 |
| Scream Fuzz | −67 | −85 | −110 |

### Aliasing of the small speakers (1 kHz at −6 dBFS, 48 kHz, strongest below 20 kHz)
| Speaker | Dirt 4 | Dirt 10 |
|---|---|---|
| Telephone | −130 dBc | −68 dBc |
| Old Radio | −122 dBc | −64 dBc |
| Megaphone | −80 dBc | −58 dBc |
| Walkie-Talkie | −73 dBc | −63 dBc |
| Worn Cassette | −140 dBc | −75 dBc |

The Robot glides once per chunk, so its carrier phase differs when the host uses buffers that are not multiples of 32 samples; the level does not.

Not measured: aliasing of the vocoder carrier (rounded saws at the host rate) and of Formant above 0.

### Gain staging
Starter sounds are within ±4 dB of the input for a voice around −20 dBFS, factory sounds within ±6 dB (tested). There is no limiter at the end.

### CPU
`nightrig-bench nightrig.vocalfx`, block 256 at 48 kHz stereo, % of one core of the cloud build machine (single run):

| Sound | Eco | Normal | Ultra |
|---|---|---|---|
| Lead Vocal | 2.0 | 2.0 | 2.0 |
| Soft & Airy | 2.3 | 2.3 | 2.3 |
| Rock Vocal | 3.3 | 4.1 | 6.5 |
| Rap | 3.0 | 3.6 | 5.0 |
| Scream | 3.3 | 4.2 | 6.4 |
| Backing Vocals | 3.2 | 3.3 | 3.2 |
| Spoken Voice | 1.0 | 1.0 | 1.0 |
| Electronic Voice | 3.1 | 3.0 | 3.1 |
| Lead Vocal, all effects | 4.8 | 5.8 | 7.4 |
