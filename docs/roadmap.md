# Roadmap (business agent) — refines CLAUDE.md §9

Each phase ends with a tester-signed host-matrix report. No phase starts while
the previous one has open blocking bugs (unless the owner says so).

| Phase | Content | Status | Issues |
|---|---|---|---|
| **0 — Foundations** | repo, CI, core, design system, state format, Nightrig EQ in all formats, pluginval, host smoke test | **in progress** — code complete, CI/host verification pending | NR-0001…0010 |
| 1 — Mixing core | dynamics, saturation, delay, modulation, utility, metering, modulation system, preset browser | ready | NR-0011…0018 |
| 2 — Space & character | algorithmic + convolution reverb, pitch/time, vocal set, creative set; LP dynamic EQ, Studio masking hints | planned | NR-0020, NR-0021 + to write |
| 3 — Nightrig Amp | first 8 heads + cabinets + IR import (done first, owner request 2026-12-22); pedalboard (first version); then remaining archetypes, dual amp, NAM import | **in progress** | NR-0019 + to write |
| 4 — Nightrig Drums | synth engine + sequencer; then acoustic kits (recording/licensing first), sampler, groove library | planned | to write |
| 5 — Instruments | flagship synth, mono synth, pad machine, sampler, keys & orchestral, MIDI effects, loop slicer / audio editor | planned (owner-approved extras) | to write |
| 6 — Intelligence & ecosystem | pitch correction, stem separation / audio-to-MIDI (licence review first), bass rig expansion, AU/CLAP host matrix, content store (ADR first), controller integration, mobile companion | planned (owner-approved extras) | to write |
| 7 — Polish & release | preset library, manuals, installers, licensing ADR, beta with the owner | planned | NR-0009 |

**Owner direction 2026-12-22:** instrument effects come before mixing effects, because the EQ overlaps with the
Mastering Suite. Amp heads first, then pedals, then effects for piano and other instruments: Nightrig Keys FX is the first of these
(first version, `docs/dsp/nightrig-keysfx.md`), Nightrig Drum FX the second (first version, `docs/dsp/nightrig-drumfx.md`), Nightrig Bass with eight bass heads the third (first version, `docs/dsp/nightrig-bass.md`).
Nightrig Acoustic FX covers strings, brass, woodwinds and folk instruments (first version, `docs/dsp/nightrig-acousticfx.md`).
Nightrig Vocal FX covers voices (first version, `docs/dsp/nightrig-vocalfx.md`).

## Phase 0 — current state (2026-12-17)
- ✅ Core library, state format, Nightrig EQ, native ABI, render/bench tools — 33 tests green on Linux.
- ✅ VST3, CLAP and Standalone build; **pluginval strictness 8: SUCCESS** (Linux VST3, local).
- ⏳ CI on macOS/Windows (needs the GitHub remote), AU/auval (macOS), AAX (owner machine + SDK), host matrix.
- Owner decisions 2026-12-17: no commercial JUCE licence (ADR 0002), no trademark registration/search (ADR 0003).
- JUCE stays internal-only for now; the AGPL-or-replace decision is a Phase 7 release gate.

## Phase 1 order (proposed)
1. NR-0017 modulation system and NR-0018 preset browser (shared platform used by everything else)
2. NR-0011 dynamics (largest stock-parity gap), NR-0016 metering (needed to verify dynamics)
3. NR-0012 saturation, NR-0013 delay, NR-0014 modulation, NR-0015 utility
