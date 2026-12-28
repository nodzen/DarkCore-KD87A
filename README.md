# DarkCore for KD87A White

[Русский](README.ru.md) · [Download RC4 for Windows x64](https://github.com/nodzen/DarkCore-KD87A/releases/download/v1.0.0-rc.4/DarkCore-KD87A-1.0.0-rc.4-EE3DF523-Win64.zip) · [Release notes and checksums](https://github.com/nodzen/DarkCore-KD87A/releases/tag/v1.0.0-rc.4)

![Tested and working on the Dark Project KD87A White — Optical switches • PCB GK8110P RGB REV1.1 • MCU M252SD2AE](docs/wiki/board-en.svg)

Unofficial firmware. Other PCB revisions and mechanical models are untested.

## Features

- **SOCD (Snap Tap)** for A/D, W/S and Q/E only.
- **1000 or 2000 Hz matrix scanning** compared with [≈293 Hz calculated for stock DP V1.04.01](docs/wiki/Architecture.md).
- **USB SOF sync** at both scan rates. USB polling stays at 1000 Hz.
- Independent press and release debounce (0, 1, 2, 4 or 6 ms) and fast WASD.
- NKRO, Fn media keys and Fn+Win lock.
- Static RGB, adjustable brightness and one onboard profile.
- Measured scan rate and missed scans in Control.

## Install from factory DP V1.04.01

**RC4 is the first public build.** Installation from stock and rollback have only been tested in simulation. Flashing resets settings. An interrupted write may require an SWD programmer.

1. Extract the Win64 ZIP. Close Control and connect one keyboard over USB **without Esc**.
2. Run `DarkCore-Flash.exe`, select DarkCore and click **1. Check**. Verify DP V1.04.01 and target core `EE3DF523`. Flash cannot check the PCB revision.
3. Click **2. Install DarkCore**. Keep USB connected until Flash confirms success.
4. Reconnect without Esc. Open `DarkCore-Control.exe` and click **Read** to check the installed firmware.

If the write fails, keep power connected and save the error message before trying anything else. Restoring stock requires a separate original `DP.bin`.

## Known issues

- [Control may show no latency reading.](https://github.com/nodzen/DarkCore-KD87A/issues/1)
- [RGB colour shifts below 100% brightness at 2000 Hz.](https://github.com/nodzen/DarkCore-KD87A/issues/2)

[Wiki (RU)](docs/wiki/Home.md) · [Build and test](docs/Build.md) · [Contributing](CONTRIBUTING.md) · [GPL-3.0-only](LICENSE)

---

The firmware and tools are provided **“AS IS”**, without warranty of any kind. Flashing may damage your keyboard or render it unusable. **Use at your own risk.**
