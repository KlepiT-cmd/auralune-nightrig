# ADR 0002 — JUCE licence for shipped binaries

- **Status:** Decided. No commercial licence. JUCE is for internal use only until the AGPL-or-replace decision before the first release
- **Date:** 2026-12-17
- **Decided by:** owner (Tibor), 2026-12-17: "no JUCE commercial licence"

## Context
The plugin wrappers (`wrappers/juce`, `ui/juce`) use JUCE 8. JUCE 8 is
dual-licensed: **AGPLv3** or the **commercial JUCE 8 EULA**. The VST3 SDK
has been MIT since VST 3.8 (Oct 2025), and CLAP and clap-juce-extensions are
MIT. AAX needs Avid's SDK agreement and PACE signing regardless.

## Decision
The owner will **not** buy a commercial JUCE licence.

## Consequences
Without a commercial licence, JUCE can only be used under **AGPLv3**:
- Any plugin/Standalone binary that links JUCE and is distributed (sold,
  given away or shared for a beta) must come with its **complete
  corresponding source under AGPLv3**. That includes `nightrig_core` and all
  modules linked into it. Users may then redistribute and modify it.
- This contradicts the default rule in CLAUDE.md §6 ("no GPL code in shipped
  binaries unless the owner approves a licensing ADR"). The owner must pick
  one of the options below, and CLAUDE.md §6 must be updated to match.
- **AAX conflict:** distributing AAX requires Avid's SDK/PACE terms, which
  are generally not compatible with AGPL distribution. Under AGPL, plan no
  AAX releases unless Avid's terms are checked first.
- **Not affected:** the native Auralune Studio module
  (`wrappers/native`), `nightrig_core`, the tests and the tools don't use JUCE. They can
  stay under any licence the owner chooses, as long as they are not
  linked into a JUCE binary that is distributed.
- Internal use only (building and using it yourself without distributing
  binaries) has no obligations.

## Options for the follow-up decision
1. **Open-source the plugins under AGPLv3.** Keep JUCE, publish the
   source with every release. Quickest path; no AAX.
2. **Replace JUCE in the wrappers.** Use the VST3 SDK (MIT), CLAP (MIT) and
   AU directly, with an own or permissively licensed UI layer. The core is already
   JUCE-free, so the effort is limited to wrappers/UI (estimate: one phase
   of work). Plugins can stay closed-source; AAX remains possible.
3. **JUCE only for internal development.** Use JUCE builds for testing and
   the native module for Auralune Studio, and decide before the first public
   plugin release.

## Status of the follow-up
Decided by the owner on 2026-12-17: **option 3**. Nightrig is for the owner's **personal use only** and will not be sold or distributed. With no distribution, the AGPLv3 terms impose no obligations, so JUCE can be used freely, AAX included, on the owner's own machine. JUCE stays for internal development and testing only. No plugin binary is distributed until the owner chooses between AGPLv3 and replacing JUCE, which must happen before the first public plugin release (Phase 7 gate).
