# Nightrig EQ — DSP notes

## Signal flow
```
in ─► sanitize ─► dry capture (PDC delay) ─┐
     │                                      │
     ├─► L/R → M/S ─► [min-phase: 8 band cascade, coeffs every 4/16/32 smp]
     │               [linear-phase: partitioned FIR per M and S channel]
     │             ─► M/S → L/R ─► output gain × switch fade
     └──────────────────────────────────────┴─► OutputStage: loudness match, delta, bypass crossfade ─► out
```
- Linear filters commute with the M/S matrix, so "Stereo" bands applied to M
  and S are identical to applying them to L and R. A flat EQ nulls < −120 dB.
- Band types: Bell, Low/High Shelf (RBJ cookbook), Low/High Cut (12–48 dB/oct
  Butterworth cascades), Notch, Band Pass.
- Band on/off and type/slope/placement changes crossfade (15 ms) — the
  topology switches only while the band is silent.
- Dynamic EQ (per band): band-pass detector at the band frequency → peak
  envelope (attack/release) → gain offset = min(|range|, over·(1−1/ratio)),
  sign of range (negative = cut when loud, positive = boost when loud).
  Source: internal (band component) or external sidechain.

## Gain staging
Unity gain by default (all bands off, output 0 dB). Output gain ±24 dB.
Hard safety clamp at ±64 (+36 dBFS) at the module boundary, NaN/Inf → 0.

## Latency (reported exactly)
| Mode | Eco | Normal | Ultra |
|---|---|---|---|
| Minimum phase | 0 | 0 | 0 |
| Linear phase | 1280 | 2304 | 4352 samples |

Linear-phase frequency resolution is fs/L (≈ 23 / 12 / 6 Hz at 48 kHz) —
use Ultra for steep low cuts below ~40 Hz.

## CPU (nightrig-bench, 48 kHz stereo, block 256, 8 bands on, 1 dynamic) — Linux x86-64 Xeon 2.3 GHz, Release
| Mode | Eco | Normal | Ultra |
|---|---|---|---|
| Minimum phase | 0.36 % | 0.45 % | 0.96 % |
| Linear phase | 0.52 % | 0.67 % | 1.01 % |

## Aliasing
No nonlinear stage → no aliasing measurement required (see aliasing-method.md).

## Known limitations / follow-ups
- Dynamic bands are inactive in linear-phase mode (NR-0020).
- Masking hints between instances are exposed through the native ABI
  (`nr_spectrum_get`); the Auralune Studio side is NR-0021.
