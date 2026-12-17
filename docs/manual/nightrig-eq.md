# Nightrig EQ — user guide

![Nightrig EQ](../images/nightrig-eq-ui.png)

## Quick start
- **Drag** a numbered node on the curve to set frequency and gain (the band turns on).
- **Mouse wheel** on a node changes Q; **double-click** toggles the band.
- Each band column: On, Dyn (dynamic), type, placement (Stereo / Mid / Side), Freq, Gain, Q, Threshold, Range.

## Modes
- **Minimum Phase** — zero latency, analogue-style phase.
- **Linear Phase** — no phase shift; latency 27 / 48 / 91 ms at 48 kHz (Eco / Normal / Ultra), reported to the host.
  Dynamic bands pause in this mode (shown on the curve).
- **Quality** — Eco / Normal / Ultra: smoother automation and finer linear-phase resolution at higher CPU.

## Dynamic EQ
Turn **Dyn** on for a Bell or Shelf band. When the band's own frequency range (or the external
sidechain, if selected) rises above **Threshold**, the band's gain moves by up to **Range**
(negative = cut when loud — e.g. de-harsh; positive = boost when loud). The amber bar on the
node shows the live gain change.

## Compare tools
- **Bypass (B)** — click-free, latency-compensated.
- **Delta (D)** — hear only what the EQ changes.
- **Match** — level-matches the processed signal to the input so A/B comparisons are fair.
- **A/B** — two complete settings; **Undo/Redo** (Ctrl/Cmd+Z, Shift+Ctrl/Cmd+Z).

## Accessibility
Tab moves between controls, arrow keys adjust the focused knob, UI scale 75–200 %, high-contrast theme.
