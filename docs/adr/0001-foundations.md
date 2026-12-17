# ADR 0001 — Foundations

- **Status:** Accepted (implements decisions already fixed in CLAUDE.md §6–§8)
- **Date:** 2026-12-17
- **Decided by:** owner (via CLAUDE.md), recorded by business/dev

## Context
Nightrig must ship the same DSP as a native Auralune Studio module and as
VST3/AU/AAX/CLAP/Standalone, stay real-time safe, keep parameter IDs stable
forever and render deterministically.

## Decisions
1. **`nightrig_core` has no JUCE dependency.** Pure C++20 + CMake. Builds and
   tests on any CI runner without SDKs; JUCE is only used in `wrappers/juce`
   and `ui/juce`. This keeps the native Auralune module free of JUCE.
2. **Module interface** (`core/include/nightrig/core/Module.h`): prepare /
   reset / process / latency / tail / `updateNonRealtime()` for background
   work. Wrappers adapt it; no DSP in wrappers.
3. **Parameters**: `ParamSpec` with a stable string id *and* a stable numeric
   id. Lock-free `ParameterStore` (atomics). Golden list
   `tests/golden/<module>_param_ids.txt` is append-only and tested.
   Numbering convention: globals 1–99, per-band/per-slot `100*n + k`.
4. **State/preset format** `NIGHTRIG-STATE` — versioned, line-based
   `key=value` text, locale-independent number formatting. Unknown keys are
   ignored, missing keys take defaults, older versions are upgraded by an
   ordered migration chain. Every released version gets a golden state file.
5. **Shared output stage**: PDC-aligned dry path, crossfaded bypass
   (bit-exact when fully bypassed), delta/listen mode and loudness-matched
   A/B — reused by every module (CLAUDE.md §5).
6. **Native module ABI**: plain C (`wrappers/native/include/nightrig_native.h`),
   additions-only versioning via `NR_ABI_VERSION`.
7. **Testing**: dependency-free test runner (`tests/TestFramework.h`),
   real-time allocation guard (replaces global `operator new` while
   `process()` runs), golden renders stored as platform-tolerant RMS
   fingerprints (bit-exact hashes are compared per platform via
   `nightrig-render --hash`).
8. **Determinism**: same input + state + host block size → bit-identical
   output. Coefficient update points depend on block size, so block size is
   part of the render configuration (`nightrig-render --block`).
9. **Nightrig EQ linear-phase mode**: zero-phase frequency sampling of the
   summed band response, Blackman-windowed, centred at L/2; uniformly
   partitioned overlap-save convolution (B = 256). Latency = 256 + L/2
   (Eco 2048 → 1280, Normal 4096 → 2304, Ultra 8192 → 4352 samples).
   Kernels are designed on the worker thread into one of three preallocated
   slots and handed over lock-free; swaps crossfade. Mode/quality switches
   fade out, switch while silent, fade in. Dynamic bands are inactive in
   linear-phase mode (shown in the UI); a linear-phase dynamic EQ is a
   follow-up issue.

## Consequences
- Core changes are testable in seconds on any machine.
- Plugin builds need JUCE (fetched) and, for AAX, the owner's SDK + signing.
- Golden fingerprints must be regenerated deliberately
  (`NIGHTRIG_UPDATE_GOLDEN=1`) and the change justified in the PR.
