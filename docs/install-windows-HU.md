# Nightrig – Windows telepítés és saját fordítás

A csomagban hét plugin van: a **Nightrig Amp** (gitárerősítő-fejek, ládák), a **Nightrig Bass**
(basszuserősítő-fejek, ládák, pedálok), a **Nightrig Keys FX** (effektek zongorához,
elektromos zongorához, orgonához, clavhoz, szintihez), a **Nightrig Drum FX** (effektek dobsávra),
a **Nightrig Vocal FX** (effektek énekre és beszédre),
a **Nightrig Acoustic FX** (effektek akusztikus gitárhoz, vonósokhoz, fúvósokhoz, cimbalomhoz, harmonikához) és a **Nightrig EQ**.

## A) Kész csomag telepítése (GitHub Actions-ből letöltött zip)

A zipben ez van:

- `Nightrig Amp.vst3`, `Nightrig Bass.vst3`, `Nightrig Keys FX.vst3`, `Nightrig Drum FX.vst3`, `Nightrig Vocal FX.vst3`, `Nightrig Acoustic FX.vst3`, `Nightrig EQ.vst3` – a VST3 pluginok (ezek mappák, egyben kell másolni őket)
- `Nightrig Amp.exe`, `Nightrig Bass.exe`, `Nightrig Keys FX.exe`, `Nightrig Drum FX.exe`, `Nightrig Vocal FX.exe`, `Nightrig Acoustic FX.exe`, `Nightrig EQ.exe` – önálló programok, DAW nélkül is futnak
- `*.clap` – CLAP pluginok (ha a DAW-od ismeri, pl. Bitwig, Reaper)
- `presets` – gyári presetek, a plugin *Load* gombjával tölthetők be

1. Csomagold ki a zipet.
2. Másold a `.vst3` mappákat ide:
   `C:\Program Files\Common Files\VST3\`
   (rendszergazdai jogot kér, engedd meg).
3. CLAP-hoz: `C:\Program Files\Common Files\CLAP\` (ha nincs ilyen mappa, hozd létre).
4. Indítsd újra a DAW-ot, és futtass plugin-keresést:
   - **Reaper**: Options → Preferences → Plug-ins → VST → *Re-scan*.
   - **Ableton Live**: Settings → Plug-ins → *VST3 Plug-In System Folders* bekapcsolva → *Rescan*.
   - **FL Studio**: Options → Manage plugins → *Find plugins*.
   - **Cubase / Studio One**: magától megtalálja indításkor.
5. Tedd be effektként egy sávra: a gyártó neve **Auralune**, a pluginok neve **Nightrig Amp**, **Nightrig Bass**, **Nightrig Keys FX**, **Nightrig Drum FX**, **Nightrig Vocal FX**, **Nightrig Acoustic FX** és **Nightrig EQ**.

Az önálló `.exe`-t elég dupla kattintással indítani. Első indításkor az *Options / Audio settings*
menüben válaszd ki a hangkártyádat (ASIO, ha van; különben WASAPI).

### Gitár a Nightrig Ampba

- A gitárt a hangkártya **Hi-Z / Inst** bemenetébe dugd. A plugin alapból az 1. bemenetet (bal csatorna)
  használja; ha a 2.-ba dugtad, az *INPUT* részen állítsd át.
- Az önálló programban felül sárga csík jelzi, hogy a bemenet némítva van. Kattints a *Settings...* gombra, és
  vedd ki a pipát a *Mute audio input* elől (fejhallgatóval próbáld, hogy ne gerjedjen).
- Úgy állítsd be a hangkártya gainjét, hogy erős pengetésnél a bemeneti mérő nagyjából a kétharmadáig menjen.
- Késleltetés ellen ASIO illesztőt és 64–128 mintás puffert válassz.

### Basszus a Nightrig Bassba

- Élőben ugyanúgy kösd be, mint a gitárt, vagy tedd a kész basszussávra. Szintibasszusra és nagybőgőre is használható.
- Felül válaszd ki az erősítőt; a láda magától hozzá igazodik. A *DI Blend* a tiszta basszust keveri az erősítő hangjához.
- Torzításnál a *Clean Lows* tisztán hagyja a mélyet. A *Dry Lows* ugyanezt teszi a modulációval, a visszhanggal és a zengetővel.
- Az *Octaver* és a *Synth* egyszerre egy hangot követ, akkordokat nem.
- Ha a basszust az erősítő elől, mikrofonnal vetted fel, a *Factory sounds* listában a *Miked Amp* kezdetű hangzásokkal kezdj:
  ezek nem tesznek rá még egy ládát (kivéve a *Miked Amp Growl Layer*, amely egy második, torzított erősítőt kever alá). Mélyre hangolt basszusnál az *Octaver* részen inkább az *Up* gombot használd.
- A *Factory sounds* listában 28 kész hangzás van.

### Billentyűs hangszer a Nightrig Keys FX-be

- Ez effekt, nem hangszer: a zongora-, orgona- vagy szintisávra tedd, a hangszerplugin **után**.
- Felül válaszd ki, milyen hangszer szól a sávon. A kártya beállítja a hozzá illő hangzást; utána bármit átállíthatsz.
- Az orgona forgóhangszórójának sebessége a *Rotary Speaker* részen vált (Brake / Slow / Fast), és a DAW-ban automatizálható.
- A *Factory sounds* listában kész hangzások vannak. A vonós vagy szinti réteg (*Layer*) a játékodat követi, a szaggatás (*Chop*) a DAW tempóját.

### Dobsáv a Nightrig Drum FX-be

- Ez is effekt: a dobsávra vagy a dobbuszra tedd, a dobplugin vagy a felvétel **után**.
- Felül válaszd ki, mi szól a sávon (teljes szerkó, lábdob, pergő, tamok, cinek, ütőhangszer, dobgép, hibrid rock).
- Ha a *Gate* a halkabb ütéseket is levágja, vedd lejjebb a *Threshold* értékét.
- A *Layer* minden ütés alá saját dobhangot tesz. Teljes szerkónál a *Listens to* gombbal választod ki, hogy a lábdobra vagy a pergőre figyeljen;
  a *Dry* 0-ra állítva csak az új hang marad.

### Énekhang a Nightrig Vocal FX-be

- Az énekfelvétel sávjára tedd effektként, vagy élőben a mikrofon sávjára.
- Először állítsd be a dal hangnemét (*Song key* és *Scale*). A hangolás (*Tune*) és a kíséret (*Harmony*) ehhez igazodik; *Chromatic* skálánál
  a legközelebbi félhanghoz hangol, a kíséret pedig mindig ugyanakkora távolságra szól.
- *Tune*: a *Speed* 10-en a kemény, robotos hangolás, 3 körül természetes. Bekapcsolva kb. 21 ms késést ad, ezt a DAW visszajátszásnál kiegyenlíti.
  Ha éneklés közben a pluginon át hallgatod magad, felvételkor kapcsold ki.
- Egyszerre egy énekhangot követ: kórusfelvételen vagy zenével együtt a *Tune*, a *Harmony* és a *Robot* nem lesz pontos.
- A *Duck* éneklés közben halkítja a visszhangot és a zengést, a szünetekben felengedi.

### Akusztikus és zenekari hangszer a Nightrig Acoustic FX-be

- Ez is effekt: a hangszer sávjára tedd, a felvétel vagy a hangszerplugin **után**.
- Felül válaszd ki a hangszert (gitár, mandolin, hárfa, cimbalom, vonósok, rézfúvósok, fafúvósok, tangóharmonika, szájharmonika).
- *Tame*: az ujjcsúszás, a vonózaj és a levegőzaj halkítása. *Body*: fatestet ad a vékony, pickupos hangnak.
- *Mute*: hangfogók. A *Motion* feltekerve a hangosabb hangoknál nyitja a hangfogót, ettől lesz „vá-vá” hangja.
- *Resonant Strings*: együtt zengő húrok. A *Key* gombot állítsd a dal hangnemére.
- *Ensemble*: egy játékosból szekciót csinál, a *Musette* a tangóharmonika lebegő hangja.

**Windows SmartScreen** figyelmeztethet, mert a fájl nincs aláírva: *További információ → Futtatás mindenképp*.

## B) Fordítás saját gépen (minden ingyenes)

1. Telepítsd a **Visual Studio 2022 Community**-t (ingyenes):
   https://visualstudio.microsoft.com/vs/community/
   A telepítőben pipáld be: **„Desktop development with C++"** (ebben benne van a CMake is).
2. Telepítsd a **Git for Windows**-t: https://git-scm.com/download/win
3. Töltsd le a forrást a GitHubról (*Code → Download ZIP*, a `develop` ágról), és csomagold ki például ide: `C:\dev\nightrig`.
4. Start menü → **„x64 Native Tools Command Prompt for VS 2022"**, majd:

   ```
   cd C:\dev\nightrig
   cmake --preset plugins
   cmake --build --preset plugins --parallel
   ```

   Az első futás letölti a JUCE-t (internet kell), ez pár perc. A fordítás 5–15 perc.
5. A kész fájlok itt lesznek:
   - `build-plugins\wrappers\juce\NightrigAmp_artefacts\Release\VST3\Nightrig Amp.vst3` (és ugyanígy `NightrigBass_artefacts`, `NightrigKeysFX_artefacts`, `NightrigDrumFX_artefacts`, `NightrigVocalFX_artefacts`, `NightrigAcousticFX_artefacts`, `NightrigEQ_artefacts`)
   - `...\Release\Standalone\Nightrig Amp.exe`
   - `...\Release\CLAP\Nightrig Amp.clap`
6. Telepítés: lásd fent az A) rész 2–5. lépését.

Ha hibát ír ki a fordítás, másold be a hibaüzenet utolsó 30 sorát, és megnézem.
