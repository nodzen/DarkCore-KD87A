# DarkCore · KD87A

**Independent keyboard firmware for one optical KD87A revision.** Bare-metal C for the Nuvoton M252SD2AE, two small Win32 tools, and a test bench that runs the linked ARM image. No resident Windows service. Not an official Dark Project product.

[По-русски](README.ru.md) · [Wiki](docs/wiki/Home.md) · [Build & tests](docs/Build.md) · [Release notes](CHANGELOG.md) · [GPL-3.0-only](LICENSE)

> **1.0.0-rc.4 · core `EE3DF523` · pre-release.** Factory installation and recovery have only been simulated. Target hardware is the **KD87A White, GK8110P RGB REV1.1, M252SD2AE** with its original bootloader. Check the PCB marking yourself. Other revisions and mechanical models are unverified. Full updates reset settings. A failed write may require SWD recovery.

[Download RC4 for Windows x64](https://github.com/nodzen/DarkCore-KD87A/releases/tag/v1.0.0-rc.4) · [Known issues](https://github.com/nodzen/DarkCore-KD87A/issues)

**Hardware report.** One keyboard maintained a 2 kHz matrix scan rate with a smaller minimum timing margin. [Control did not display latency](https://github.com/nodzen/DarkCore-KD87A/issues/1) and [RGB colour shifted below full brightness at 2 kHz](https://github.com/nodzen/DarkCore-KD87A/issues/2).

| Layer | What it does |
|---|---|
| Matrix | 17 columns × 7 inputs, selectable 1/2 kHz target, phase adjustment against USB frames, fault-triggered downshift |
| Input | Independent press/release filtering, optional two-scan WASD, Fn, Win Lock, configurable opposing-key handling, NKRO |
| USB | Full Speed HID, **1 ms** host polling interval; boot keyboard and normal report protocol |
| Board | Static RGB, brightness and lock indicators; one persistent profile on two alternating flash pages |
| Control | Requested vs active scan rate, measured throughput, first fault and latency from a sampled press to a USB IN acknowledgement |
| Flash | Device- and image-checked upgrade, offline rehearsal, packet receipt and final core check |

### Windows x64

Extract the **Win64** release archive into a new directory. Keep `DarkCore-Flash.exe`, `DarkCore-Control.exe` and `DarkCore-KD87A.bin` together. Both apps follow the Windows display language (Russian, otherwise English) and share a manual language choice.

| Installed firmware | Destination | Required for Flash |
|---|---|---|
| DarkCore 1.0 service protocol | DarkCore 1.0 | Connect with Esc held. Check the detected version, chip and core. |
| Factory DP V1.04.01 | DarkCore 1.0 | Connect normally over USB, without Esc. Check the PCB marking. DP reports the firmware identity but no MCU part number. |
| DarkCore 1.0 service protocol | DP V1.04.01 | Connect with Esc held and supply the exact original `DP.bin` separately. |

Earlier experimental services, including RC1, use a different protocol. Flash will refuse them. **Offline test** simulates a transfer. **1. Check** reads the connected board twice. Keep power connected until Flash reports the final result. Only reconnect without Esc after confirmed success. Control checks the protocol and chip, then verifies that the connected firmware has stayed the same before applying or saving settings.

### Updating after RC3

For compatible 1.x releases, keep both EXEs and download just the new BIN. Choose **DarkCore → Choose BIN… → 1. Check**. Flash reads the target version and core ID from the file. Confirm both the installed version and the target before writing. The embedded checksum detects corruption. Always verify the file against a trusted release checksum. The compatible BIN format starts with RC3. The RC2 service can upgrade to it directly.

Read the [installation and recovery guide](docs/wiki/Upgrade.md) before any write. [Validation](docs/wiki/Validation.md) lists the remaining hardware checks. The loader is not emulated. Block echoes do not provide full flash readback. Releases are unsigned.

### Source map

- [firmware](firmware): startup, timer IRQ, input engine, USB device and service, settings and light drivers.
- [windows](windows): Flash and Control; no kernel driver or framework runtime.
- [tests](tests): scripted USB, GPIO, timer and flash events using Unicorn. Win64 test programs live beside their implementations.
- [tools](tools): freestanding build, image layout checks, cross-compile and packaging. [Release checklist](docs/Release.md).

Licensed under **GPL-3.0-only**. Keep the corresponding source available with release binaries. Names and trademarks belong to their owners. No vendor code, data dumps or bootloader are required to compile.
