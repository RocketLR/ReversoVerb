# ReversoVerb – reverb med baklänges-eko för gitarr

Finns i två versioner med samma DSP och samma parametrar:
- **`ReversoVerb.jsfx`**: REAPER-native, ingen kompilering.
- **`vst3/`**: VST3-plugin i C++/JUCE med eget GUI. Fungerar i alla DAW:ar.

![GUI](docs/screenshot.png)

## VST3-versionen

### Färdiga byggen i `bin/`
| Plattform | Mapp | Byggd med |
|---|---|---|
| **Windows x64** | `bin/windows-x64/ReversoVerb.vst3` | MinGW-w64 korskompilerad från Linux, JUCE 7.0.12, statisk runtime |
| Linux x64 | `bin/linux-x64/ReversoVerb.vst3` | GCC 13, JUCE 8.0.4 |

**Installera på Windows:** kopiera hela mappen `bin\windows-x64\ReversoVerb.vst3` till
`C:\Program Files\Common Files\VST3\`. Gå sedan till REAPER: *Options → Preferences → Plug-ins → VST → Re-scan*.
Ingen extra runtime behövs, eftersom DLL:en bara använder Windows systembibliotek.

> Windows-bygget är verifierat statiskt: det är en giltig PE32+-DLL som exporterar `GetPluginFactory`/`InitDll`/`ExitDll`
> och saknar MinGW-beroenden. Det har **inte** körts på riktig Windows ännu. GUI:t ritas av JUCE 7:s mjukvarurenderare
> i stället för JUCE 8:s Direct2D, så det kan skilja sig marginellt i kantutjämning.
> CI-flödet bygger en officiell MSVC + JUCE 8-version när Actions körs.

**Korskompilera Windows från Linux igen:**
```bash
git clone --depth 1 --branch 7.0.12 https://github.com/juce-framework/JUCE.git /tmp/juce7
cmake -S vst3 -B build-win -DCMAKE_TOOLCHAIN_FILE=vst3/cmake/mingw-w64-x86_64.cmake \
      -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_SOURCE_DIR_JUCE=/tmp/juce7
cmake --build build-win --target ReversoVerb_VST3 -j
```
(JUCE 8 kräver MSVC eller Clang på Windows. Dess Direct2D-kod kompilerar inte med MinGW.)

**Bygga lokalt** (CMake ≥ 3.22, C++17. JUCE 8.0.4 hämtas automatiskt):
```bash
cmake -S vst3 -B vst3/build -DCMAKE_BUILD_TYPE=Release
cmake --build vst3/build --config Release --target ReversoVerb_VST3 --parallel
```
Resultatet hamnar i `vst3/build/ReversoVerb_artefacts/Release/VST3/ReversoVerb.vst3`. Kopiera det till:
- Windows: `C:\Program Files\Common Files\VST3\`
- macOS: `~/Library/Audio/Plug-Ins/VST3/`
- Linux: `~/.vst3/`

Linux kräver: `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev`.

**CI:** `.github/workflows/build-vst3.yml` bygger Windows, macOS (universal arm64/x86_64) och Linux vid push.
En tagg `v*` skapar en GitHub Release med zip-filer.

**Skillnader mot JSFX:** 7 fabrikspresets i REAPERs preset-meny, double precision-processing när hosten stöder det,
mono→stereo-input och ett skalbart GUI (50–200 %, dra i hörnet). GUI:t ritar bakgrunden en gång till en cachad bild
och ritar sedan bara om den ratt som ändras. Tooltips förklarar varje ratt.

**CPU (uppmätt, 48 kHz stereo):** ~1 % av en kärna med allt påslaget (hall + swell + reverse + 95 % feedback).

---

## JSFX-versionen

Ett stereo-reverb för REAPER med en inbyggd **reverse-motor**. Allt räknas i 64-bit flyttal och nästan alla
delay-läsningar är heltal, alltså bit-exakta och utan interpolationsförlust. Den modulerade hallen använder
4-punkts Hermite-interpolation. Pluginet har inget eget GUI, så det kostar ingen CPU för grafik.

### Installation (JSFX)
1. Kopiera `ReversoVerb.jsfx` till REAPERs Effects-mapp: *Options → Show REAPER resource path* → `Effects/`
   (gärna i en undermapp, t.ex. `Effects/ReversoVerb/`).
2. I FX-browsern: högerklicka och välj **Rescan**. Den heter sedan *JS: ReversoVerb*.
3. Använd den som insert (Mix ~30–40 %) eller på en send-kanal (Mix 100 %).

## Signalväg
```
in → pre-delay → [REVERSE] → diffusion → Hall (8-lines FDN) ⇄ Swell Verb → [REVERSE] → low/high cut → width → ducking → mix
```
Var reverse-motorn sitter väljs med **Reverse: Routing**.

## Vad är "baklänges-eko i reverb"? Det finns tre olika sorter, och pluginet gör alla
| Sort | Hur det låter | Inställning |
|---|---|---|
| **Reverse-envelope reverb** (klassisk 80-talshårdvara, t.ex. "Reverse"-programmet i AMS RMX16) | Reverbet *växer* upp efter tonen och klipps sedan av tvärt. Ingen ljudbit spelas faktiskt baklänges. | Swell Verb: Blend = 100 |
| **Reverse delay in i reverb** | Ekon som spelas baklänges ("suger" in mot tonen) och tvättas i rum | Routing = *Reverse > Reverb* |
| **Baklängesspelad reverbsvans** | Själva reverbsvansen spelas baklänges i bitar, mycket "drömmigt" | Routing = *Reverb > Reverse* |

**Reverse: Mix** svarar på frågan om ekot är *bara* baklänges eller *blandat*: 0 % = bara framlänges,
100 % = bara baklänges, och allt däremellan är en blandning med equal-power-kurva.

## Parametrar
**Global**
- **Mix**: dry ligger kvar på 100 % upp till 50 % mix, sedan sänks den. Wet når fullt vid 50 %.
- **Output**: utnivå.

**Reverb (Hall)**
- **Pre-delay** (0–500 ms): avstånd mellan ton och rum. Ger tydligare attack.
- **Size**: rumsstorlek. Ändras mjukt, och vid snabba vridningar blir det en tape-liknande pitch-glidning.
- **Decay**: RT60 i sekunder (exakt kalibrerad).
- **HF Damping**: hur fort diskanten dör ut i svansen. Max = av.
- **Diffusion**: låg = "ekoaktigt"/fladdrigt, hög = slätt och tätt.
- **Mod Depth/Rate**: chorus i svansen. Tar bort metalliskt ringande och ger "lush" ljud.
- **Freeze**: oändlig sustain av det som ligger i reverbet. Ny input stängs av.

**Swell Verb** (reverse-envelope, typ RMX)
- **Blend**: 0 = Hall, 100 = Swell. Däremellan blandas de.
- **Length**: hur länge svällningen pågår innan den klipps.
- **Rise Curve**: låg = jämnt tät, hög = nästan tyst först och sedan en kraftig crescendo.

**Reverse**
- **Routing**: *Parallel* (reverb + reverse-eko bredvid varandra), *Reverse > Reverb*, *Reverb > Reverse*.
- **Mix**: framlänges kontra baklänges (se ovan).
- **Length** / **Tempo Sync**: längden på varje baklängesbit (20 ms–2 s, eller notvärde från projektets tempo).
- **Feedback**: antal upprepningar. Varannan upprepning vänder riktning (som klassiska reverse-pedaler).
  Loopen är matematiskt stabil även på 95 %.
- **Crossfade**: hur mjukt bitarna skarvas. Lågt = mer rytmiskt och "hackigt", högt = flytande.
- **Swell Shape**: 0 = platt bit, 100 = varje bit tonar upp från tyst och sedan "suger" den in. **Den viktigaste ratten
  för det klassiska reverse-ljudet.**
- **Stereo Offset**: förskjuter höger kanals bitar i tid så att bitarna studsar mellan kanalerna.

**Wet**
- **Low/High Cut**: filtrerar bort mullret och skarpheten ur reverbet (för gitarr: 120–250 Hz / 5–9 kHz).
- **Width**: 0 = mono, 100 = normal, 200 = extra bred.
- **Ducking**: sänker reverbet medan du spelar och släpper fram det i pauserna.
- **Duck Release**: hur snabbt det kommer tillbaka.

## Startrecept
| Ljud | Inställningar |
|---|---|
| **1. Klassisk reverse-swell** | Swell Blend 100, Length 500, Curve 2.5, Reverse Mix 0, Mix 40 |
| **2. Baklänges-eko i rum** | Routing *Reverse > Reverb*, Rev Mix 70, Sync 1/4, Feedback 35, Swell Shape 70, Size 60, Decay 4, Mix 40 |
| **3. Baklänges reverbsvans** | Routing *Reverb > Reverse*, Rev Mix 80, Length 600, Crossfade 25, Swell Shape 80, Decay 3, Mix 45 |
| **4. Fram + bak i stereo** | Routing *Parallel*, Rev Mix 45, Length 350, Feedback 40, Stereo Offset 50, Ducking 40 |
| **5. Ambient-matta** | Recept 3 + Freeze On, Sync 1/2, Mod Depth 60. Spela ackord, slå på Freeze och spela solo ovanpå. |
| **6. Svällande hall** | Swell Blend 50, Swell Length 400, Decay 6, Size 80, Rev Mix 0 |

Tips: lägg **Swell Shape** och **Reverse Mix** på TCP-knappar eller automation och leta ljudet "live" medan en loop
snurrar.

## Prestanda
- Det som inte används räknas inte: Hall och Swell hoppas över helt när deras blend är 0.
- Koefficienter (filter, decay, taps) räknas per slider-ändring eller block och aldrig per sample.
- Reverse-motorn: 2 läshuvuden per kanal, heltalsläsning, `sin`/`cos` bara under crossfaden.
- LFO:er är roterande fasorer (4 mul + 2 add) i stället för `sin()` per sample.
- Ingen latens (PDC = 0).

## Verifiering
`tests/verify_dsp.py` är en rad-för-rad Python-port av reverse-motorn och FDN-kärnan
(`pip install numpy`, `python3 tests/verify_dsp.py`). Den kontrollerar:
- att bitarna faktiskt spelas baklänges,
- att det inte uppstår klick i skarvarna (max sample-steg ≤ en ren sinus),
- att feedbacken klingar av även på 95 % med brus och 40 Hz-sinus,
- att RT60 stämmer (mål 2,0 s → uppmätt 2,01 s).
