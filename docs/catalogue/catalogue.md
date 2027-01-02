# Nightrig catalogue (business agent)

Source of truth for scope is CLAUDE.md §4 and §4.7. Product names follow
**Nightrig <Name>**. Module ids are stable once released. Archetype names
are generic (§2.1). The amp, cabinet, speaker, mic, pedal and drum archetype names
below were **approved by the owner on 2026-12-17**. Exceptions under review: see the note at the end.

## Mixing & creative effects (§4.1)

| Product | Module id | Contents | Phase |
|---|---|---|---|
| Nightrig EQ | `nightrig.eq` | 8 bands, dynamic per band, linear phase, M/S, spectrum, masking data | 0 ✅ |
| Nightrig Compressor | `nightrig.comp` | characters: Clean, Opto, Vari-Mu, FET-style, Bus | 1 |
| Nightrig Limiter | `nightrig.limiter` | lookahead, true-peak option (mixing use; mastering lives in Mastering Suite) | 1 |
| Nightrig Gate | `nightrig.gate` | gate / expander, sidechain filter | 1 |
| Nightrig De-Esser | `nightrig.deesser` | split-band / wideband | 1 |
| Nightrig Multiband | `nightrig.multiband` | multiband compressor/expander, upward compression | 1 |
| Nightrig Transient | `nightrig.transient` | transient shaper | 1 |
| Nightrig Saturate | `nightrig.saturate` | tape, tube, transformer, console, bit-crush, wavefold, multiband | 1 |
| Nightrig Echo | `nightrig.echo` | stereo/ping-pong/multitap, sync, ducking, freeze, pitch-shifted feedback | 1 |
| Nightrig Motion | `nightrig.motion` | chorus, flanger, phaser, tremolo, vibrato, rotary, auto-pan, ensemble, ring mod | 1 |
| Nightrig Utility | `nightrig.utility` | imager, M/S, mono-maker, polarity, gain, channel mixer, DC filter, gate utility | 1 |
| Nightrig Tuner / Click | `nightrig.tuner`, `nightrig.click` | tuner, metronome click generator | 1 |
| Nightrig Meter | `nightrig.meter` | LUFS, true peak, spectrum, scope, correlation, pitch display | 1 |
| Nightrig Space | `nightrig.space` | hall, room, plate, spring, shimmer (algorithmic) | 2 |
| Nightrig Convolve | `nightrig.convolve` | project-recorded IRs + user IR import | 2 |
| Nightrig Pitch | `nightrig.pitch` | pitch shifter, harmoniser, formant, time-stretch, reverse, stutter, half-time, tape stop | 2 |
| Nightrig Vocal | `nightrig.vocal` | de-plosive, breath control, doubler/ADT, vocoder, talkbox-style filter | 2 |
| Nightrig Lab | `nightrig.lab` | spectral freeze/morph, granular cloud, resonator, comb bank, vowel filter, lo-fi (vinyl/cassette/radio), ducking toolkit, envelope follower | 2 |

## Nightrig Amp (§4.2, §4.7.8)

Module id `nightrig.amp`. First version: 8 heads (Tweed 57, Clean 65, Chime 63, Crunch 68, Hot-Rod 85,
Modern British, Modern American, Boutique High-Gain), 7 cabinets, 3 microphones, user IR import, noise gate.
The UI shows real make and model as text next to the archetype (ADR 0004).

Amp heads:
American Tweed 57 · American Clean 65 · American Silver 72 · British Chime 63 (Class A) ·
British Crunch 68 · British Hot-Rod 85 · Modern American High-Gain · Modern British High-Gain ·
Boutique Clean · Boutique High-Gain · Doom Fuzz Head · Solid-State Jazz Clean · Acoustic Stage ·
Bass Tube Head · Bass Solid-State Head · Bass Hybrid Head.

Cabinets: 1×12 Open, 1×12 Closed, 2×12 Open/Closed, 4×12 Straight/Slant
(speaker characters: American Alnico, British Vintage Green, British Vintage 30, Modern High-Power), 1×15,
Bass 4×10, 8×10, 2×10, 1×18. Mics: Dynamic, Ribbon, Condenser characters; room mic.

Pedalboard: tuner, gate, compressor, clean boost, overdrives (Green Drive, Transparent Drive,
Bluesbreak), distortion, fuzzes (Silicon, Germanium, Octave), EQ,
wah (auto/MIDI/expression), volume, chorus/flanger/phaser, tremolo, delay, reverb, looper,
octave/pitch, synth pedal. Dual-amp stereo rigs, scenes, MIDI learn, spillover.

## Nightrig Keys FX (owner request 2026-12-22)

Module id `nightrig.keysfx`; working name, not yet confirmed by the owner. Effects for keyboard tracks, not a playable
instrument (that is Nightrig Keys below). Keyboards: Grand Piano, Upright Piano, Tine Electric Piano, Reed Electric Piano,
Tonewheel Organ, Funk Clav, Synth & Pads, Hybrid Rock Piano. Drives: Tube Warmth, Electric Bark, Organ Overdrive, Grit. Rotary speaker, stereo
tremolo, scanner vibrato, a string/synth layer that follows the playing, lo-fi and tempo-locked chop (pulse, reverse, stutter,
scratch), plus the shared compressor, wah, modulation, delay and reverb. See `docs/dsp/nightrig-keysfx.md`.

## Nightrig Drum FX (owner request 2026-12-23)

Module id `nightrig.drumfx`; working name, not yet confirmed by the owner. Effects for drum tracks, not a drum machine
(that is Nightrig Drums below). Tracks: Full Kit, Kick, Snare, Toms, Hats & Cymbals, Percussion, Drum Machine, Hybrid Rock Kit.
Effects: gate, body/attack/sustain/tone, bus compressor, drives (Tape Warmth, Tube Punch, Console Crunch, Blown Speaker), a layer
that answers each hit (Sub Boom, Kick Punch, Snare Crack, Clap, Long Bass, Electro Tom), gated reverb, plus the shared lo-fi,
chop, modulation, delay and reverb. See `docs/dsp/nightrig-drumfx.md`.

## Nightrig Vocal FX (owner request 2026-12-23)

Module id `nightrig.vocalfx`; working name, not yet confirmed by the owner. Effects for a recorded or live voice. Voices: Lead Vocal,
Soft & Airy, Rock Vocal, Rap, Scream, Backing Vocals, Spoken Voice, Electronic Voice. Effects: clean-up (low cut, de-ess, de-pop,
breath, gate), tune (key and scale, shift, formant), two-speed compressor, drives (Preamp Warmth, Tube Shout, Torn Preamp, Scream
Fuzz), harmonies on the scale, robot (Talking Synth, Robot, Chord Machine, Whisper, Talk Box), doubler, small speakers (Telephone,
Old Radio, Megaphone, Walkie-Talkie, Worn Cassette), ducked delay and reverb, plus the shared chop and modulation. It covers the
real-time part of pitch correction (§4.7 item 4); key detection and the graphical note editor are not started.
See `docs/dsp/nightrig-vocalfx.md`.

## Nightrig Bass (owner request 2026-12-23)

Module id `nightrig.bass`; working name. **The name and the archetype names below are proposals, not yet approved by the owner.**
Effects for bass tracks. Heads: American Tweed Bass 59, American Flip-Top 64, American Tube Stack 70, British Bass 100, American
Solid-State 69, American Solid-State 83, American Hybrid 350, Modern Bass Drive. The UI shows real make and model as text (ADR 0004).
Eight matching cabinets, user IR import, DI blend. Drives: Warm Preamp, Round Overdrive, Grind, Wool Fuzz, Ripped Fuzz, Octave Growl.
Octaver, bass synth and envelope filter, plus the shared compressor, chop, modulation, delay and reverb. See `docs/dsp/nightrig-bass.md`.

## Nightrig Acoustic FX (owner request 2026-12-23)

Module id `nightrig.acousticfx`; working name, not yet confirmed by the owner. Effects for acoustic and orchestral tracks, not a playable
instrument. Instruments: Steel Guitar, Nylon Guitar, Mandolin & Banjo, Harp, Cimbalom, Violin & Viola, Cello & Contrabass, String Section,
Trumpet, Trombone & Horn, Brass Section, Saxophone, Flute & Recorder, Clarinet & Oboe, Accordion, Harmonica. Effects: noise taming, swell,
ten bodies, seven mutes, drives (Ribbon Mic, Tube Mic, Bullet Mic, Folk Amp), polyphonic harmony, resonant strings, ensemble and musette, plus the
shared compressor, modulation, delay and reverb. See `docs/dsp/nightrig-acousticfx.md`.

## Nightrig Drums (§4.3)
Synth engine (kick, snare, clap, hats, toms, cymbals, cowbell, rim, shaker) with archetypes
**Analog Boom Box**, **Analog Punch Box**, **Analog Tick Box**, **Classic Digital Kit** (generic stand-ins for the
classic drum-machine families). Acoustic kits (project-recorded only): studio rock,
vintage, jazz, metal, funk, brushes, hybrid, percussion. Sampler pads, step sequencer, grooves, 16 pads.

## Owner-approved extras (§4.7) — Phases 5–6
Nightrig Synth (subtractive/wavetable/FM, MPE), Nightrig Mono, Nightrig Pads, Nightrig Sampler,
Nightrig Keys (piano, EP, drawbar organ), Nightrig Orchestra (strings, brass, choir), Nightrig Tune
(pitch correction), Nightrig Split (stem separation / audio-to-MIDI, offline only), Nightrig Slice
(loop slicer / editor), Nightrig MIDI FX (arp, chords, humanise, scale lock, strum, probability),
bass rig expansion, AU + CLAP, content store (opt-in, ADR first), controller integration,
Nightrig Remote (mobile/tablet companion).

## Note for §2.1 (2026-12-17)
"British Vintage 30" and "Bluesbreak" are close to existing product names. Nightrig is
for the owner's personal use only (not distributed), so the owner keeps them as approved.
Revisit if the product is ever distributed.
