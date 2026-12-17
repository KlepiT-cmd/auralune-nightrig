# NR-0005 — Format wrappers: VST3, AU, AAX, CLAP, Standalone

- **Phase:** 0
- **Status:** in-progress
- **Owner:** dev · tester verifies

## Context / scope
Thin JUCE wrapper (no DSP) mapping parameters, buses (incl. sidechain), state and latency.

## Acceptance criteria
- [ ] VST3 + CLAP + Standalone build on macOS/Windows CI
- [ ] AU builds on macOS and passes auval
- [ ] AAX builds on the owner's machine with the SDK (never committed) and loads in Pro Tools Developer build
- [ ] Latency changes reported to host; state recall identical in all formats

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Notes
No AAX/Pro Tools compatibility claims until tested in Pro Tools (§2.4).

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
