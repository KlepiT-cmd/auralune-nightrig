# Nightrig Drum FX — signal path, sources and measurements

Effects for a drum track: a whole kit, a single drum, percussion or a drum machine. It processes audio; its layer can put a
synthesised drum under each hit it hears, but it takes no MIDI. The playable instrument is the separate "Nightrig Drums" of the
catalogue (§4.3). Module id `nightrig.drumfx`, code in `modules/drumfx`, shared effects in `modules/pedals`.

trim → gate → **voice** (tune + body, attack, sustain, tone, width) → compressor → drive → (+ layer) → lo-fi → chop → modulation → delay → reverb → level

With everything off and the voice knobs at 5, the output is the input, bit for bit, delayed by the reported latency (tested for
every drum and quality). A fresh plugin opens with the Full Kit sound, which is not neutral.

All settings were tuned on synthesised test drums, by measurement. No recorded kit has been run through it yet.

## Drums
`drums()` in `DrumVoice.cpp` holds each one as data: the band the gate listens to, the corner of the tone shelf and the effects
that are switched on when it is chosen.

- **Gate:** opens within about 0.5 ms, closes 6 dB below the threshold after Hold, then falls by 60 dB per Release down to Range.
  Its detector hears only the band of the chosen drum, so a hat does not open the kick gate.
- **Body:** ±12 dB band of 1.5 octaves around **Tune** (30–1000 Hz). **Tone:** gentle high shelf, up to ±9 dB.
- **Attack / Sustain:** up to ±12 dB on the start or the tail. A quick level reading is compared with a slow one, and a short
  memory of the peak with a long one; held sounds stay as they are.
- **Width:** 0 = mono, 5 = unchanged, 10 = double side signal.

## Effects
- **Compressor:** 6:1, 8 dB knee, threshold −6 to −36 dB (Squash), attack 0.1–50 ms, release 20–600 ms, automatic make-up, Mix for
  parallel compression. The sides share one gain. The detector ignores what lies below about 45 Hz.
- **Drive:** Tape Warmth, Tube Punch, Console Crunch, Blown Speaker, run by the guitar pedal's circuit model with their own values.
  `pedals::DriveSection` holds the oversampling, latency padding and Mix around it.
- **Layer:** Sub Boom, Kick Punch, Snare Crack, Clap, Long Bass, Electro Tom. Each hit starts a new sound as loud as the hit; the
  one before is faded in 4 ms. Dry sets how much of the track stays; 0 replaces the drum.
  The layer and the reverb gate listen to the track delayed by the reported latency, so they never sound before the drum.
  They hear the mean of both sides. If the sides nearly cancel (opposite polarity), their difference is added (`core/MonoKey.h`).
- **Reverb:** the shared reverb, plus Gated Room and Gated Plate: open for Gate Hold after a hit, then shut in 45 ms. Hits below 40 %
  of the recent loudest one do not reopen it.
- **Delay:** the shared delay. Sync locks it to the host tempo (120 bpm without one); echoes longer than 1.5 s are halved.
- **Lo-fi, chop, modulation:** see `nightrig-keysfx.md` and `nightrig-pedals.md`.

### How the layer tells the drums apart
"All hits" answers at once. "Kick" and "Snare" first listen for 4.5 ms and compare what the hit added below 90 Hz (low), at
150–600 Hz (body) and at 1–5 kHz (noise), each as rms:

| Setting | Rule |
|---|---|
| Kick | low > 0.7 · body + 0.9 · noise, and body > 0.15 · low |
| Snare | body > noise > 0.06 · body + 0.14 · low |
| both | body > 10 % of the whole signal (a hat has none) |

A kick still rings below 90 Hz when the next one comes, and 4.5 ms are too short to see a new swing on top of the old one. The
detector therefore carries the old swing on as a sine, from 1.5 ms before the onset, and only counts what differs from it.
The band filters have the same curve at every sample rate. The layer arrives 4–5 ms after the drum in these two settings.

Measured on synthesised drums only (5 kick lengths, 5 snares, 6 grooves, the 192 kHz ones resampled):

| Material | Found |
|---|---|
| Kicks 110 ms apart or more, decay constant up to 0.15 s, "Kick" and "All hits" | 99–100 % |
| Kicks 110–125 ms apart, decay constant 0.25 s (still 60 % as loud when the next comes), "Kick" | 92–99 % |
| Snare rolls 100 ms apart, "All hits" / "Snare" | 99 % / 91 % |
| Snare rolls 70 ms apart, "All hits" / "Snare" | 77 % / 71 % |
| Grooves at 100–170 bpm, 48 and 192 kHz, "Kick" / "Snare" | all kicks / all snares; up to 3 kicks in 64 also counted as snare |

Known limits: toms below about 180 Hz count as kicks, some toms count as snares, a deep snare with little noise counts as both or is
missed, and a snare played exactly together with a kick is often missed. "All hits" answers hats too. Rolls faster than 100 ms
thin out. Switching the layer on during a held sound starts one hit. Real kits differ more than these; expect to adjust Sense.

## Gain staging
Starter sounds are within ±4 dB of the input for a kit peaking about −6 dBFS, factory presets within ±6 dB (tested with the gate
off). Loud Attack settings raise peaks by up to 12 dB: watch the output meter, there is no limiter at the end.

## Latency and tail
40 samples at 48 kHz in every quality mode, also with the drive off.

A layer sound keeps the Decay it was hit with. The reported tail covers the sounds that are still playing, whatever Decay says now.
The limit of 30 s is described in `nightrig-pedals.md`.

## Aliasing of the drive (1 kHz at −6 dBFS, Drive 5, 48 kHz)
Strongest non-harmonic component below 20 kHz, relative to the strongest harmonic (tested against −60 / −80 / −100 dBc):

| Drive | Eco (4×) | Normal (8×) | Ultra (16×) |
|---|---|---|---|
| Tape Warmth | −151 | −149 | −150 |
| Tube Punch | −152 | −151 | −153 |
| Console Crunch | −130 | −145 | −145 |
| Blown Speaker | −81 | −116 | −151 |

Higher tones, higher Drive settings and other sample rates have not been recorded. The layer sounds are sine sweeps and noise at the
host rate; Long Bass adds polynomial harmonics up to the fifth, which stay far below half the sample rate.

## CPU
`nightrig-bench nightrig.drumfx`, block 256 at 48 kHz stereo, % of one core of the cloud build machine (single run):

| Sound | Eco | Normal | Ultra |
|---|---|---|---|
| Full Kit | 3.1 | 4.2 | 6.0 |
| Kick | 0.7 | 0.7 | 0.7 |
| Snare | 3.1 | 4.1 | 5.9 |
| Toms | 2.0 | 1.9 | 1.9 |
| Hats & Cymbals | 1.8 | 2.8 | 4.7 |
| Percussion | 2.2 | 2.2 | 2.2 |
| Drum Machine | 2.4 | 3.7 | 6.1 |
| Hybrid Rock Kit | 3.6 | 4.9 | 7.4 |
| Full Kit, all effects | 4.0 | 5.0 | 6.8 |
