# Test plan — Nightrig EQ (NR-0004, Phase 0 reference module)

Automated coverage (ctest) is marked **[A]**; manual host checks **[M]**.

## Function
| # | Check | Expected | Type |
|---|---|---|---|
| 1 | Default state, noise in | null vs input < −120 dB, latency 0 | [A] `eq: default state is transparent` |
| 2 | Bypass with +12 dB band | bit-exact input | [A] |
| 3 | Bell +6 dB @1 kHz Q1 | +6.00 ± 0.05 dB measured | [A] |
| 4 | Low cut 200 Hz 48 dB/oct | ≤ −45 dB @50 Hz, 0 ± 0.05 dB @2 kHz | [A] |
| 5 | Mid-only band | mid +6 dB, side untouched | [A] |
| 6 | Linear phase flat, Eco/Normal/Ultra | pure delay of 1280/2304/4352 samples, error < 1e-5 | [A] |
| 7 | Linear phase bell | magnitude within 0.1 dB, symmetric impulse | [A] |
| 8 | Dynamic band (−30 dB thr, −6 dB range) | loud: −6 ± 0.3 dB, quiet: 0 ± 0.05 dB | [A] |
| 9 | External sidechain dynamic | reduction driven by sidechain | [A] + [M] in each host |
| 10 | Delta with flat EQ | silence | [A] |
| 11 | Loudness match with +12 dB shelf | output level = input ± 0.3 dB | [A] |
| 12 | Band toggle +12 dB on sine | no step larger than steady state ×1.25 | [A] |
| 13 | Min ↔ linear switch | latency reported updates, no NaN, no click audible | [A] + [M] |

## Robustness
| 14 | NaN/Inf/denormal input | finite output | [A] |
| 15 | 44.1–192 kHz × blocks 16–8192 × mono/stereo × both phases | stable, finite | [A] |
| 16 | No heap allocation in `process()` incl. automation | 0 allocations | [A] `realtime` |
| 17 | Deterministic render, same block size | bit-identical | [A] |
| 18 | Golden renders (4 cases) | ≤ 0.01 dB from fingerprints | [A] |

## State
| 19 | Save/load round trip | exact values | [A] |
| 20 | Golden v1 state loads | values as stored | [A] |
| 21 | Stable parameter ids | match append-only list | [A] |
| 22 | Host session recall in every host | identical sound after reopen | [M] |

## Plugin / host
| 23 | pluginval strictness 8 (VST3) macOS + Windows | pass | CI |
| 24 | auval (AU) | pass | [M] macOS |
| 25 | Host matrix (see README) incl. PDC null test in linear phase | pass | [M] |
| 26 | CPU (nightrig-bench) recorded in PR | numbers present | CI log |
| 27 | UI: keyboard-only operation (Tab/arrow keys), 75–200 % scale, high contrast | usable, readable | [M] |
