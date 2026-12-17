# Auralune Nightrig — magyar összefoglaló

## Mi készült el (Phase 0 — Alapok)
- **4 agent** a `.claude/agents/` mappában: business, dev, tester, reviewer-merger (CLAUDE.md §12 alapján, kiegészítve munkafolyamattal és szabályokkal).
- **nightrig_core** — JUCE-független C++20 DSP mag: biquad szűrők, FFT, particionált konvolver, paramétertár stabil ID-kkal, verziózott állapot/preset formátum migrációval, PDC-helyes bypass + delta + hangerő-illesztett A/B, spektrumanalizátor és maszkolás-jelzés.
- **Nightrig EQ** referencia modul: 8 sáv, sávonkénti dinamikus EQ, lineáris fázis mód (pontos latencia: 1280/2304/4352 minta), mid/side, külső sidechain.
- **Formátumok:** natív Auralune Studio modul (C ABI), VST3, CLAP, Standalone (Linuxon lefordítva), AU (macOS), AAX (csak a tulajdonos gépén, SDK-val).
- **UI:** design tokenek, sötét éjkék téma + magas kontrasztú téma, ikoncsomag beépítve, 75–200% skálázás, billentyűzetes vezérlés, undo/redo, A/B, preset mentés/betöltés.
- **Tesztek:** 33 teszt (null-teszt, bit-pontos bypass, latencia, allokációmentes audioszál, determinisztikus render, golden renderek, natív ABI). **pluginval strictness 8: SIKERES.**
- **Eszközök:** `nightrig-render` (offline render, hash), `nightrig-bench` (CPU módonként).
- **Dokumentáció:** ADR-ek, licencnyilvántartás, teszttervek, DSP jegyzetek, felhasználói kézikönyv, roadmap, katalógus, 21 issue elfogadási kritériumokkal, PR sablon, CI (Linux/macOS/Windows + pluginval + IP-őr).

## Tulajdonosi döntést igényel
1. **JUCE:** nincs kereskedelmi licenc (eldöntve, ADR 0002). A Nightrig csak saját használatra készül, nem lesz terjesztve, ezért az AGPL semmilyen kötelezettséget nem ró rád.
2. **Védjegy:** nincs bejegyzés és nincs ellenőrzés (eldöntve, ADR 0003).
3. **Amp-, láda- és dobarchetípus-nevek** (katalógus): mind javaslat, a jóváhagyásod kell hozzájuk.

## Következő lépések
GitHub repo + branch protection → CI zöld macOS/Windows alatt → AU/auval és AAX build a saját gépen → host-mátrix (Phase 0 riport) → Phase 1 (dinamika, szaturáció, delay, moduláció, utility, mérők).
