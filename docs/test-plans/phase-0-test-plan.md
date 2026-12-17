# Phase 0 test plan — Foundations

Exit criteria for Phase 0 (CLAUDE.md §9): a tester-signed host-matrix report
for Nightrig EQ in all formats, with no open blocking bugs.

| Area | Issue | Verification |
|---|---|---|
| Repo, branches, CI skeleton | NR-0001 | CI runs on PRs to develop/main; required checks configured |
| Core library skeleton | NR-0002 | `ctest` core groups green on Linux/macOS/Windows |
| Preset/state format | NR-0003 | state tests + golden v1 file |
| Nightrig EQ reference module | NR-0004 | `NR-0004-nightrig-eq.md` |
| Format wrappers | NR-0005 | VST3/CLAP/Standalone build on CI; AU + auval on macOS; AAX on owner machine in Pro Tools Developer |
| Native Auralune module | NR-0006 | `native_abi` test + load in Auralune Studio |
| Design system / UI | NR-0007 | manual a11y checklist (keyboard, scale, contrast, screen reader labels) |
| pluginval + host smoke test | NR-0008 | pluginval strictness 8; smoke test in each host |

## Phase 0 host-matrix report (to fill)
| Host | Version | OS | Format | Load | Automate | Sidechain | Recall | Bounce null | PDC | Result |
|---|---|---|---|---|---|---|---|---|---|---|
| Auralune Studio | | | native | | | | | | | |
| Pro Tools | | | AAX | | | | | | | |
| FL Studio | | | VST3 | | | | | | | |
| Reaper | | | VST3/CLAP | | | | | | | |
| Logic Pro | | | AU | | | | | | | |
| Bitwig | | | CLAP | | | | | | | |

Signed: _tester_ — date — commit
