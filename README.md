# DShot analyzér pro Saleae Logic 2

Low level analyzér (C++, Saleae Analyzer SDK) pro dekódování protokolu DShot včetně obousměrné varianty (bidirectional DShot).

## Co umí

- DShot150, DShot300, DShot600 a DShot1200
- příkazový rámec FC → ESC: plyn (48–2047), speciální příkazy 0–47 včetně názvů, telemetry request bit, kontrola CRC
- bidirectional DShot: invertovaný signál, invertované CRC a odpověď ESC na stejném vodiči (21 bitů GCR, 5/4 bitové rychlosti)
  - eRPM, perioda v µs a přepočet na mechanické RPM podle počtu pólů motoru
  - Extended DShot Telemetry (EDT): teplota, napětí, proud, debug, stress level, status
- datová tabulka (FrameV2), bubliny nad signálem, značky jednotlivých bitů, export do CSV
- generátor simulačních dat (demo režim bez připojeného analyzátoru)

## Nastavení

| Položka | Význam |
| --- | --- |
| DShot | kanál se signálem |
| Bit rate | DShot150 / 300 / 600 / 1200 |
| Protocol | `DShot (normal)` nebo `Bidirectional DShot` |
| Decode Extended DShot Telemetry | interpretovat EDT rámce (jen bidirectional) |
| Motor poles | počet pólů motoru pro přepočet eRPM → RPM (jen bidirectional) |

Vzorkovací frekvence by měla být alespoň 8× (bidirectional 10×) vyšší než bitová rychlost, tedy např. pro DShot600 minimálně 6 MS/s, lépe 12 MS/s a více.

## Překlad

Potřeba je CMake 3.13+, git a C++ překladač. SDK se stáhne při konfiguraci automaticky.

Windows (Visual Studio / Build Tools):

```
cmake -B build -A x64
cmake --build build --config Release
```

Výsledek: `build\Analyzers\Release\DShotAnalyzer.dll`

Linux / macOS:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Výsledek: `build/Analyzers/libDShotAnalyzer.so` (na obou systémech)

## Release (GitHub Actions)

Workflow `.github/workflows/release.yml` se spustí při každé změně větve `master`, přeloží analyzér pro všechny tři systémy a vytvoří GitHub release se soubory:

- `DShotAnalyzer-windows-x64.dll`
- `libDShotAnalyzer-linux-x64.so`
- `libDShotAnalyzer-macos-universal.so` (Apple Silicon i Intel)

Verze release je tag na sestavovaném commitu, a pokud žádný nemá, zkrácený hash commitu. Aby se tag použil, musí být na GitHubu dřív než commit nebo zároveň s ním:

```
git tag v1.0.0
git push origin master v1.0.0
```

## Instalace do Logic 2

1. V Logic 2 otevřít **Edit → Settings** (Preferences).
2. V položce **Custom Low Level Analyzers** vybrat adresář s přeloženou knihovnou (`build\Analyzers\Release`).
3. Restartovat Logic 2. Analyzér se objeví v seznamu analyzérů pod názvem **DShot**.
