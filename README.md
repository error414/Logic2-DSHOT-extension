# DShot low level analyzer for Saleae Logic 2

A protocol analyzer plugin for the [Saleae Logic 2](https://www.saleae.com/pages/downloads) software that decodes **DShot**, the digital protocol used between a flight controller and the ESCs of a drone. It also decodes **bidirectional DShot**, where the ESC answers with RPM telemetry on the same wire.

![DShot frames decoded in Logic 2](assets/logic2-example.png)

It is a low level analyzer (a native library), so it is installed by pointing Logic 2 to the downloaded file, not through the extension marketplace.

## Features

- DShot150, DShot300, DShot600 and DShot1200
- Command frames from the flight controller:
  - throttle value (48–2047) with percentage
  - special commands 0–47 with their names (`MOTOR_STOP`, `BEEP1`, `SPIN_DIRECTION_REVERSED`, ...)
  - telemetry request bit
  - checksum verification
- Bidirectional DShot:
  - inverted signal and inverted checksum
  - the answer of the ESC (21 bit GCR frame) decoded to eRPM, period and mechanical RPM
  - Extended DShot Telemetry (EDT): temperature, voltage, current, debug, stress level and status frames
- Bubbles above the signal including `CRC: pass` / `CRC: failed`, frames with a bad checksum are highlighted
- Markers for the individual bits, data table and CSV export
- Simulation data, so the analyzer can be tried without any hardware

## Installation

1. Download the file for your system from the [latest release](../../releases/latest):

   | System | File |
   | --- | --- |
   | Windows | `DShotAnalyzer-windows-x64.dll` |
   | Linux | `libDShotAnalyzer-linux-x64.so` |
   | macOS (Apple Silicon and Intel) | `libDShotAnalyzer-macos-universal.so` |

2. Put it into a directory of its own, for example `Documents/SaleaeAnalyzers`.
3. In Logic 2 open **Edit → Settings** (**Preferences** on macOS).
4. Under **Custom Low Level Analyzers** select that directory.

   ![Custom Low Level Analyzers in the Logic 2 settings](assets/logic2-settings.png)

5. Restart Logic 2.
6. Open the **Analyzers** panel, press **+** and pick **DShot** from the list.

   ![DShot in the list of analyzers](assets/logic2-settings-2.png)

7. Select the channel, bit rate and protocol (see [Settings](#settings)) and press **Save**.

   ![DShot analyzer settings](assets/logic2-settings-3.png)

On macOS the downloaded file may be blocked because it is not signed. If the analyzer does not show up, remove the quarantine flag and restart Logic 2:

```
xattr -d com.apple.quarantine libDShotAnalyzer-macos-universal.so
```

## Settings

| Setting | Meaning |
| --- | --- |
| DShot | Channel with the signal |
| Bit rate | DShot150 / 300 / 600 / 1200, has to match the flight controller |
| Protocol | `DShot (normal)` or `Bidirectional DShot` |
| Decode Extended DShot Telemetry (EDT) | Interpret temperature / voltage / current / status frames (bidirectional only) |
| Motor poles | Number of magnet poles of the motor, used to convert eRPM to RPM (bidirectional only) |

## Usage notes

- **Sample rate:** use at least 8× the bit rate, 10× for bidirectional DShot. For DShot600 that is 6 MS/s as a minimum; 12 MS/s or more is better.
- **Protocol has to match the signal:** normal DShot idles low, bidirectional DShot idles high. With the wrong setting nothing meaningful is decoded.
- **Bubble text depends on zoom:** when a frame is too narrow only the value is shown. Zoom in to see the full description with the checksum result.
- **Bit markers:** every bit is marked with `0` / `1`. The telemetry request bit is marked with an arrow instead: up when set, down when clear.
- **Damaged frames:** a frame with broken timing is not shown. The bits decoded so far keep their markers and a red error marker is placed at the bit where the timing broke.

## Building from source

See [dev/README.md](dev/README.md).

## License

[MIT](LICENSE)
