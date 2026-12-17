# ADR 0002 — JUCE licence for shipped binaries

- **Status:** Proposed — **DECISION NEEDED (owner)** before any binary leaves the team
- **Date:** 2026-12-17
- **Owner of the task:** business agent

## Context
The plugin wrappers use JUCE 8. JUCE 8 is dual-licensed: **AGPLv3** or the
**commercial JUCE 8 EULA** (tiers incl. a free "Starter" tier with a revenue
cap, then Indie/Pro). CLAUDE.md §6 forbids GPL-family code in shipped
binaries unless the owner approves a licensing ADR. The VST3 SDK moved to the
**MIT licence** with VST 3.8 (Oct 2025); the JUCE-bundled VST3 SDK version
must be checked per JUCE release. AAX requires Avid's SDK agreement and PACE
signing. CLAP and clap-juce-extensions are MIT.

## Options
1. **Commercial JUCE licence** (tier by revenue). Closed-source plugins allowed. *Recommended.*
2. **AGPLv3** — the whole plugin source must be released under AGPLv3. Conflicts with §6.
3. **Replace JUCE** in wrappers (VST3/CLAP SDKs directly + own UI). Large cost; core is already JUCE-free, so this stays possible.

## Recommendation
Option 1. Internal development/CI builds are fine meanwhile; no binary
distribution (beta included) until the owner signs off this ADR and the
licence tier is purchased/recorded in `docs/licences/`.

## Decision
_Pending owner._
