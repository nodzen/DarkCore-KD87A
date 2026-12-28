# DarkCore 1.0.2 · KD87A White

[Русский](README.ru.md) · [Download Win64](https://github.com/nodzen/DarkCore-KD87A/releases) · [Install and restore (RU)](docs/wiki/Upgrade.md) · [Controls (RU)](docs/wiki/Control.md)

Unofficial firmware for the **optical Dark Project KD87A White, GK8110P RGB REV1.1 PCB, M252SD2AE MCU**. This is the keyboard tested with 1.0 RC4. Version 1.0.2 has passed software tests only. Other revisions and mechanical models are not supported.

**Flash at your own risk.** No warranty. Flashing erases settings and slots. An interrupted write can leave the keyboard unusable and may require an SWD programmer.

## Requirements

- Windows x64, one keyboard with its original bootloader and either factory DP V1.04.01 or compatible DarkCore 1.x starting at 1.0 RC4.
- Extract the **Win64 ZIP** from Releases, not Source code. Use the included `DarkCore-KD87A.bin`, Flash and Control together. Both Windows tools remain at 1.0.1.
- For rollback only, keep an original `DP.bin`. Extract the Dark Project V1.04.18 installer from `Software_DP.zip` with innoextract. Run `python tools/extract_dp.py "app/UpdateFirmware/GK8110DPRGB_V10401.exe"` with Python 3. The script checks both files without running the updater.

## Install

Close Control. Connect factory DP **without Esc**, or hold **Esc** while connecting DarkCore. In Flash choose DarkCore → Check → verify versions → Install. Wait for confirmation, reconnect without Esc, then click Read in Control. For rollback, connect DarkCore with Esc and choose Restore with the original DP.bin.

## Features

1000/2000 Hz scanning, 1000 Hz USB, NKRO, fast WASD, independent debounce and Snap Tap for A/D, W/S and Q/E. At 1000 Hz use **Fn+0** for static colour and **Fn+1…3** for onboard animations.

In **Control → Effects**, select slot 1–3 and try the Rainbow or Stripes preset. Adjust colours, width and speed in the live 17-column preview, then save to the selected slot. Nine presets, up to 24 colours and primary screen colour sync (5–60 FPS). Only screen sync requires Control to stay open.

[Validation (RU)](docs/wiki/Validation.md) · [Build and test](docs/Build.md) · [GPL-3.0-only](LICENSE)
