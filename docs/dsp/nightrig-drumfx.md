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
"All hits" answers at once. "Kick" and "Snare" first listen for 4.5 ms and compare what grew below 90 Hz, at 150–600 Hz, at 1–5 kHz
and above 7 kHz. A kick has more low end than body, a snare has noise on top of a body, a hat has no body.
The layer therefore arrives 4–5 ms after the drum in these two settings.

On the two synthesised kits used for tuning, every kick and snare was found and hats were ignored (tested for one of them). Known limits:
low toms count as kicks, high toms can count as snares, and a snare played exactly together with a kick can be missed.
Real kits differ more than these two; expect to adjust Sense.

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
