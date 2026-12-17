# NR-0002 — nightrig_core library skeleton

- **Phase:** 0
- **Status:** done-pending-verification
- **Owner:** dev · tester verifies

## Context / scope
Shared DSP core without JUCE: platform guards, smoothers, biquads, FFT, partitioned convolver, parameters, state, output stage, analysis, module interface.

## Acceptance criteria
- [ ] Builds with -Werror on GCC, Clang, MSVC
- [ ] Unit tests for every primitive (fft, biquad, convolver, smoother, output stage, analysis)
- [ ] No allocation in any RT path (realtime test)
- [ ] Denormals flushed, NaN/Inf guarded at module boundaries

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
