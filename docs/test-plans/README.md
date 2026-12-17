# Test plans

One plan per issue or module (`<issue-id>-<slug>.md`), written by the tester
agent from the acceptance criteria. Each phase ends with a host-matrix report
(`phase-<n>-host-matrix.md`) signed by the tester.

## Host matrix

| Host | OS | Formats | Notes |
|---|---|---|---|
| Auralune Studio | macOS, Windows | native module | masking hints, spectrum ABI |
| Pro Tools | macOS, Windows | AAX | Developer build for unsigned; retail only with signed builds. Never claim compatibility untested. |
| FL Studio | macOS, Windows | VST3, CLAP | |
| Reaper | macOS, Windows, Linux | VST3, CLAP | |
| Logic Pro | macOS | AU | auval must pass |
| Bitwig Studio | macOS, Windows, Linux | CLAP, VST3 | |

Per host: load, automate (incl. fast automation), sidechain, state recall
(save/close/reopen), offline bounce vs realtime null, freeze, PDC check
(click-track null against a dry copy), sample rates 44.1/48/96/192 kHz,
buffers 32/64/256/1024/2048.

## Sign-off template (PR comment)

```
SIGN-OFF @ <commit sha>            | or: SIGN-OFF REFUSED @ <sha>
Plan: docs/test-plans/<file>.md
ctest: <n>/<n> passed  pluginval (strictness 8): pass/fail  auval: pass/fail/n.a.
Hosts tested: <host version, format, OS, SR, buffer> ...
Findings: <none | links to bug reports>
```
