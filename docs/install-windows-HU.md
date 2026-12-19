# Nightrig EQ – Windows telepítés és saját fordítás

Jelenleg csak a **Nightrig EQ** létezik. A többi effekt (amp, cab, dob stb.) még nincs megírva.

## A) Kész csomag telepítése (GitHub Actions-ből letöltött zip)

A zipben ez van:

- `Nightrig EQ.vst3` – a VST3 plugin (ez egy mappa, így kell másolni, egyben)
- `Nightrig EQ.exe` – önálló program, DAW nélkül is fut
- `Nightrig EQ.clap` – CLAP plugin (ha a DAW-od ismeri, pl. Bitwig, Reaper)

1. Csomagold ki a zipet.
2. Másold a `Nightrig EQ.vst3` mappát ide:
   `C:\Program Files\Common Files\VST3\`
   (rendszergazdai jogot kér, engedd meg).
3. CLAP-hoz: `C:\Program Files\Common Files\CLAP\` (ha nincs ilyen mappa, hozd létre).
4. Indítsd újra a DAW-ot, és futtass plugin-keresést:
   - **Reaper**: Options → Preferences → Plug-ins → VST → *Re-scan*.
   - **Ableton Live**: Settings → Plug-ins → *VST3 Plug-In System Folders* bekapcsolva → *Rescan*.
   - **FL Studio**: Options → Manage plugins → *Find plugins*.
   - **Cubase / Studio One**: magától megtalálja indításkor.
5. Tedd be effektként egy sávra: a gyártó neve **Auralune**, a plugin neve **Nightrig EQ**.

Az önálló `.exe`-t elég dupla kattintással indítani. Első indításkor az *Options / Audio settings*
menüben válaszd ki a hangkártyádat (ASIO, ha van; különben WASAPI).

**Windows SmartScreen** figyelmeztethet, mert a fájl nincs aláírva: *További információ → Futtatás mindenképp*.

## B) Fordítás saját gépen (minden ingyenes)

1. Telepítsd a **Visual Studio 2022 Community**-t (ingyenes):
   https://visualstudio.microsoft.com/vs/community/
   A telepítőben pipáld be: **„Desktop development with C++"** (ebben benne van a CMake is).
2. Telepítsd a **Git for Windows**-t: https://git-scm.com/download/win
3. Csomagold ki a `auralune-nightrig-phase0.zip`-et például ide: `C:\dev\nightrig`.
4. Start menü → **„x64 Native Tools Command Prompt for VS 2022"**, majd:

   ```
   cd C:\dev\nightrig
   cmake --preset plugins
   cmake --build --preset plugins --parallel
   ```

   Az első futás letölti a JUCE-t (internet kell), ez pár perc. A fordítás 5–15 perc.
5. A kész fájlok itt lesznek:
   - `build-plugins\wrappers\juce\NightrigEQ_artefacts\Release\VST3\Nightrig EQ.vst3`
   - `build-plugins\wrappers\juce\NightrigEQ_artefacts\Release\Standalone\Nightrig EQ.exe`
   - `build-plugins\wrappers\juce\NightrigEQ_artefacts\Release\CLAP\Nightrig EQ.clap`
6. Telepítés: lásd fent az A) rész 2–5. lépését.

Ha hibát ír ki a fordítás, másold be a hibaüzenet utolsó 30 sorát, és megnézem.
