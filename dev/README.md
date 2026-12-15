# Development

Notes for building the analyzer from source and publishing releases. For a description of the analyzer and installation of a prebuilt binary see the [main README](../README.md).

## Source layout

| File | Purpose |
| --- | --- |
| `src/DShotProtocol.h` | Protocol helpers shared by all parts: CRC, GCR tables, telemetry decoding, command names |
| `src/DShotAnalyzer.*` | Worker thread: decodes command frames and the telemetry answer from the edges of the signal |
| `src/DShotAnalyzerResults.*` | Bubble text and CSV export |
| `src/DShotAnalyzerSettings.*` | Settings dialog |
| `src/DShotSimulationDataGenerator.*` | Simulation data (demo mode without a connected logic analyzer) |
| `cmake/ExternalAnalyzerSDK.cmake` | Downloads the Saleae Analyzer SDK |

## Building

CMake 3.13+, git and a C++ compiler are required. The SDK is downloaded automatically during configuration.

Windows (Visual Studio / Build Tools):

```
cmake -B build -A x64
cmake --build build --config Release
```

Output: `build\Analyzers\Release\DShotAnalyzer.dll`

Logic 2 keeps the DLL locked while it is running, so close it before rebuilding.

Linux / macOS:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Output: `build/Analyzers/libDShotAnalyzer.so` (on both systems)

On macOS the SDK does not support universal builds. To build for a specific architecture add `-DCMAKE_OSX_ARCHITECTURES=arm64` or `-DCMAKE_OSX_ARCHITECTURES=x86_64`; it has to match the architecture Logic 2 runs as.

## Using a local build in Logic 2

1. In Logic 2 open **Edit → Settings** (Preferences).
2. Under **Custom Low Level Analyzers** select the directory containing the built library (e.g. `build\Analyzers\Release`).
3. Restart Logic 2. The analyzer is listed as **DShot**.

## Release (GitHub Actions)

The workflow `.github/workflows/release.yml` runs on every change of the `master` branch, builds the analyzer for all three systems and creates a GitHub release with these files:

- `DShotAnalyzer-windows-x64.dll`
- `libDShotAnalyzer-linux-x64.so`
- `libDShotAnalyzer-macos-universal.so` (Apple Silicon and Intel)

The release version is the tag on the built commit, or the short commit hash when the commit has no tag. For the tag to be used it has to reach GitHub before the commit or together with it:

```
git tag v1.0.0
git push origin master v1.0.0
```
