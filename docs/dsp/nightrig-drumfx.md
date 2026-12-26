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
"All hits" answers at once. "Kick" and "Snare" listen to the first 4.5 ms of a hit, and to 5–8 ms when that leaves a doubt.
The layer therefore arrives 5 to 9 ms after the drum in these two settings; "All hits" is the tighter choice on a track with one drum.

They read what lies below 600 Hz (and of that below 90 and above 150 Hz), the noise at 1–5 kHz, and the pitch:

- **Hat, cymbal:** nearly all noise. Ignored.
- **Snare:** clear noise on top of a body.
- **Kick:** little noise, and low (below 165 Hz) or getting lower; or a strong low end below the noise of a snare or hat.
- **Tom:** little noise, and keeps its note.

A drum still rings when the next one comes. The detector carries the old swing on as a sine from 1.5 ms before the hit, and only
reads what differs from it. When little differs, it is no kick. The filters have the same curve at every sample rate.

Measured on synthesised drums only, with random pitch, bend, decay, click and distortion (48 kHz; the same within 1 % at 192 kHz):

| Material | Kicks found by "Kick" | Snares found by "Snare" |
|---|---|---|
| 30 random grooves, 90–170 bpm, with hats | 90 %, and 27 false in 582 | 94 %, and 97 false in 237, mostly kicks with a strong click |
| the same with a crash | 86 % | 93 % |
| the same with toms from 80 to 220 Hz | 85 %, and about 260 more false hits: toms | 94 % |
| kick and snare on the same beat, five kinds of kick | 45–100 % | 39–100 % |
| kicks 125 ms apart, eleven kinds | 54–100 %, lowest without bend or with a very slow one | |
| snare rolls 100 / 70 ms apart | | 88 % / 55 % |

Known limits: toms below about 165 Hz count as kicks, and higher ones often when another drum rings; a kick whose pitch falls slowly
from above 200 Hz (bend time 45 ms) is taken for a tom.
**Saturated or clipped kicks that start above about 200 Hz are often missed.** Light saturation is enough for some: a kick falling
from 230 to 50 Hz in 25 ms is found every time when clean, 6 % of the time after `tanh` 0.7, and never from 0.8. Over random kicks
that start at 180–350 Hz, "Kick" finds 100 % clean and 93 / 78 / 59 / 36 % after `tanh` 1 / 2 / 3 / 4. With strong saturation "Snare"
answers them instead. Their overtones hide the falling pitch, and waiting longer for it would make the layer late. Kicks that start
at 90–170 Hz are not affected. For such a kick on its own track, use "All hits".
Also: Kick Punch tuned up by an octave, and a kick with a very loud click of 7 ms or more, are taken for snares; a deep snare with little noise counts as both; very long rooms cause false
kicks. If a kind of drum is missed, Sense does not help: use "All hits", with the gate to keep other drums out. "All hits" answers
hats too, and thins out in rolls faster than 100 ms. Switching the layer on during a held sound starts one hit.
Nothing here has been tried on recorded drums.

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
