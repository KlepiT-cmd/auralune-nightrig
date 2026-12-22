# Aliasing measurement method (CLAUDE.md §7)

Every nonlinear stage must be oversampled or otherwise anti-aliased, and its
aliasing measured and recorded per module in this folder (`<module>.md`).

## Test-tone method
1. Sample rate 48 kHz (repeat at 44.1 and 96 kHz for amps/saturation).
2. Input: sine sweep 1 kHz → 20 kHz over 10 s at −6 dBFS, plus fixed tones at
   1, 5, 10, 15 kHz. Drive settings: default, 50 %, max.
3. Render offline with `nightrig-render` per quality mode (Eco/Normal/Ultra).
4. For fixed tones: FFT (Blackman-Harris, 65536 points); harmonics at k·f0 are
   "wanted"; any component not at k·f0 (mod fs) is alias. Report the strongest
   alias relative to the fundamental in dB.
5. For the sweep: spectrogram; record the alias floor above which components
   fall into the audible band (< 20 kHz).

## Budget (initial, business may tighten)
| Quality | Max alias (fixed tones ≤ 10 kHz) |
|---|---|
| Eco | −60 dBc |
| Normal | −80 dBc |
| Ultra | −100 dBc |

## Records
| Module | Nonlinear stages | Result |
|---|---|---|
| Nightrig Amp | up to 5 triodes, phase inverter, push-pull output | see `nightrig-amp.md`: budget not met by five of the eight heads; separate amplifier limits, partial record (no sweep, 15 kHz or other rates yet) |
| Pedals (in Nightrig Amp) | drive: 1–2 clippers, octave rectifier; delay: tape saturation in the loop | see `nightrig-pedals.md`: drive recorded at 1 kHz only, Silicon and Octave fuzz miss the budget in every mode (separate pedal limits); delay meets it at −6 dBFS |
| Nightrig EQ | none (linear filters; dynamic gain is a slow control signal) | N/A — documented in `nightrig-eq.md` |
