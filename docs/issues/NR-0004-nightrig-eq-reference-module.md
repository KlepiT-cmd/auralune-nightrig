# NR-0004 — Nightrig EQ reference module

- **Phase:** 0
- **Status:** done-pending-verification
- **Owner:** dev · tester verifies

## Context / scope
8-band parametric EQ: dynamic EQ per band, linear-phase mode, mid/side placement, external sidechain, spectrum + masking data, loudness-matched bypass, delta, A/B.

## Acceptance criteria
- [ ] All checks in docs/test-plans/NR-0004-nightrig-eq.md pass
- [ ] Latency reported exactly per mode/quality
- [ ] CPU per quality recorded (docs/dsp/nightrig-eq.md)
- [ ] Unity-gain default; golden renders stored

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Notes
Linear-phase dynamic bands are a follow-up (NR-0020).

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
