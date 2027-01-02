# Nightrig Acoustic FX — signal path, sources and measurements

Effects for a track with an acoustic or orchestral instrument: plucked and bowed strings, brass, woodwinds, accordion, harmonica,
cimbalom. It processes audio and takes no MIDI; it is not a playable instrument. Module id `nightrig.acousticfx`, code in
`modules/acousticfx`, shared effects in `modules/pedals`.

trim → **voice** (warmth, presence, air, tame, attack, width) → compressor → swell → body → mute → drive → (+ harmony) → (+ resonant strings) → ensemble → modulation → delay → reverb → level

With everything off, Tame at 0 and the other voice knobs at 5, the output is the input, bit for bit, delayed by the reported latency
(tested for every instrument and quality). A fresh plugin opens with the Steel Guitar sound, which is not neutral.

All settings were tuned by measurement, on synthesised test phrases. Only the steel guitar sounds were also refined on a recorded
instrument, see below.

## Instruments
`instruments()` in `AcousticVoice.cpp` holds the sixteen as data: where Warmth, Presence, Air and Tame work, and the effects that are
switched on when one is chosen.

- **Warmth / Presence:** ±9 dB bands at the instrument's own frequencies. **Air:** gentle high shelf, up to ±10 dB.
- **Tame:** turns the top down, by up to 18 dB, while it is strong compared with the note: finger squeaks, bow scratch, breath, key
  noise. Bright notes are affected too at high settings.
- **Attack:** up to ±12 dB on the start of a note. **Width:** 0 = mono, 5 = unchanged, 10 = double side signal.

## Effects
- **Swell:** each new note fades in over Time (20–2000 ms). Notes are found in the overtones, so a pluck over a ringing chord counts.
  Notes less than about 0.25 s apart can share one swell: it is meant for slow playing.
- **Body:** 24 resonances for one of ten bodies. The five lowest follow rounded, published typical values for that kind of instrument;
  the field above is generated. Size moves all of them (0 = an octave up, 10 = an octave down), Ring sharpens them. No impulse
  responses, no recordings. Meant for dry pickups and thin recordings.
- **Mute:** straight, cup, stem, bucket, plunger, bowed sordino, practice. Close moves the filters from open to shut; Motion lets loud
  notes open them, which makes the "wah" of a plunger.
- **Drive:** Ribbon Mic, Tube Mic, Bullet Mic, Folk Amp, run by `pedals::DriveSection` with their own values.
- **Harmony:** octave down, octave up, both, twelve string, fifth, fifth and octave. About fifty narrow bands; the phase of each is turned at
  half, one and a half or twice the speed by complex squares and square roots, so chords keep their notes and nothing is spliced.
  Close intervals low down are the exception: below about C4, notes a third or a fifth apart can fall into one band, and the harmony then loses the weaker one
  (Octave Down on C3 + E3 drops the E). Play single notes or wide intervals there.
  The direct sound is not delayed; the copies arrive about 5–30 ms later (calculated), low notes later than high ones. Level is flat within about
  ±1.5 dB from 70 Hz to 4 kHz. Input above about 6 kHz is not copied. The fifth is the pure one (3:2).
- **Resonant Strings:** up to 13 tuned strings that ring when their note or an overtone is played: Drone, Open Fifths, Major, Minor
  (on Key) or Chromatic. They are fed less when they get loud against the playing, so a held note cannot build up without end.
- **Ensemble:** *Section* (2–8 players, each with its own timing, drift, vibrato, tone and seat), *Double* (two players) and *Musette*
  (two reeds, Detune × 25 cents above and below).
- **Compressor, modulation, delay, reverb:** the shared ones, see `nightrig-pedals.md`. Compressor Mix blends the untouched playing back in. Delay Sync follows the host tempo (120 bpm
  without one).

## Steel guitar on a real recording
The owner supplied 40 s of a dry steel-string guitar, mono (that it was made with a microphone is the owner's word). The recording is not in the repository.

- Its balance falls about 21 dB from 125–250 Hz to 1–2 kHz, so the old starter (more warmth, Body on) added boom to a sound that
  already has a body. Body also made it less even: loudness range 2.5 → 3.4 LU. Steel Guitar now starts with Body off, less warmth and
  more presence and air; Dry Pickup Rescue keeps the old idea for pickups.
- The compressor at 5:1 flattened the playing (2.5 → 1.1 LU) and lifted the noise before the first note by 12 dB at Sustain 2.5.
  Hence the new **Mix** knob; the starter uses Sustain 1, Mix 5: 2.1 LU and 5 dB for the whole sound.
- Bowed Guitar Pad closed again at every strum before it had opened (range 10.7 LU); its swell is now 400 ms (6.9 LU).
- New: *Boomy Mic Cleanup* and *Wide Strum Double*. The double loses about 4 dB below 125 Hz in this recording, against the rest.

## Gain staging
Starter sounds are within ±3 dB of the input for the test phrases, factory presets within ±5 dB (both tested). Quieter tracks come out
louder where the compressor is on. There is no limiter at the end: hot settings can peak above 0 dBFS (Misty Flute up to +9 dBFS on a loud take), so turn Level down or the track fader.

## Latency
40 samples at 48 kHz in every quality mode, also with the drive off. The reported tail is capped at 30 s, as in every module.

## Aliasing of the drive (1 kHz at −6 dBFS, Drive 5, 48 kHz)
Strongest non-harmonic component below 20 kHz, relative to the strongest harmonic (tested against −60 / −80 / −100 dBc):

| Drive | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| Ribbon Mic | −154 | −151 | −154 |
| Tube Mic | −150 | −154 | −154 |
| Bullet Mic | −100 | −142 | −150 |
| Folk Amp | −140 | −151 | −153 |

Higher tones, higher Drive settings and other sample rates have not been recorded. The band shifter of Harmony is nonlinear as well:
its input ends near 6 kHz, so an octave up stays below 12.5 kHz. Its products between two notes in one band have not been measured.

## CPU
`nightrig-bench nightrig.acousticfx`, block 256 at 48 kHz stereo, % of one core of the cloud build machine (single run):

| Sound | Eco | Normal | Ultra |
|---|---|---|---|
| Steel Guitar | 2.35 | 2.34 | 2.34 |
| Nylon Guitar | 2.16 | 2.20 | 2.16 |
| Mandolin & Banjo | 2.60 | 2.55 | 2.52 |
| Harp | 1.94 | 2.01 | 2.00 |
| Cimbalom | 2.64 | 2.65 | 2.65 |
| Violin & Viola | 2.11 | 2.09 | 2.07 |
| Cello & Contrabass | 2.27 | 2.26 | 2.22 |
| String Section | 2.96 | 2.97 | 2.98 |
| Trumpet | 2.54 | 3.48 | 5.31 |
| Trombone & Horn | 2.14 | 2.12 | 2.11 |
| Brass Section | 3.40 | 4.16 | 5.44 |
| Saxophone | 2.67 | 3.43 | 4.91 |
| Flute & Recorder | 1.41 | 1.41 | 1.40 |
| Clarinet & Oboe | 1.89 | 1.90 | 1.94 |
| Accordion | 2.07 | 2.04 | 2.03 |
| Harmonica | 3.58 | 4.56 | 6.52 |
| Steel Guitar, all effects | 6.30 | 7.36 | 9.04 |
