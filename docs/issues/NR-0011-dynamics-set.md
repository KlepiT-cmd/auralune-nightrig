# NR-0011 — Dynamics set

- **Phase:** 1
- **Status:** ready
- **Owner:** dev · tester verifies

## Context / scope
Compressor (characters: clean VCA-style, opto-style, variable-mu-style, FET-style — generic names only), limiter, gate/expander, de-esser, multiband compressor/expander, transient shaper, upward compression.

## Acceptance criteria
- [ ] Sidechain (internal/external) + sidechain HPF on all dynamics
- [ ] Gain-reduction metering; auto-makeup with loudness-matched A/B
- [ ] Lookahead with exact latency reporting
- [ ] Nonlinear character stages oversampled; aliasing recorded
- [ ] Golden renders + CPU per quality mode per module

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Notes
Character names must be generic (no hardware brand names).

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
