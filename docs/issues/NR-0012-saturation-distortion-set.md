# NR-0012 — Saturation / distortion set

- **Phase:** 1
- **Status:** ready
- **Owner:** dev · tester verifies

## Context / scope
Tape, tube, transformer, console, bit-crush, wavefolding, multiband saturation.

## Acceptance criteria
- [ ] Oversampling Eco/Normal/Ultra (2x/4x/8x) with aliasing within budget (docs/dsp/aliasing-method.md)
- [ ] Auto gain compensation; unity default
- [ ] Delta mode hears only the added harmonics

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
