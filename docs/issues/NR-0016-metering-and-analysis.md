# NR-0016 — Metering and analysis

- **Phase:** 1
- **Status:** ready
- **Owner:** dev · tester verifies

## Context / scope
LUFS momentary/short/integrated, true peak, spectrum, oscilloscope, phase correlation, pitch display. Analysis only (mastering decisions live in Mastering Suite §4.6).

## Acceptance criteria
- [ ] LUFS per ITU-R BS.1770-4 / EBU R128 test signals within ±0.1 LU
- [ ] True-peak per BS.1770 (4x oversampled) within ±0.2 dB

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
