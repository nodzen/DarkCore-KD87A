# DarkCore 1.0.0-rc.4 · KD87A White · EE3DF523

**Pre-release for the optical GK8110P RGB REV1.1 with M252SD2AE and the original loader.** Factory installation and rollback have only been simulated. Hardware recovery remains unverified. A full update resets settings.

### Known issues on hardware / Известные проблемы

One keyboard maintained a 2 kHz matrix scan rate despite a smaller minimum timing margin. На одной клавиатуре частота 2000 Гц оставалась стабильной при уменьшении минимального запаса по времени.

- [#1](https://github.com/nodzen/DarkCore-KD87A/issues/1) Control did not display USB ACK latency. В Control не отображается задержка.
- [#2](https://github.com/nodzen/DarkCore-KD87A/issues/2) RGB colour shifted below 100% brightness at 2 kHz. На 2000 Гц при яркости ниже 100% искажается цвет подсветки.

### Installation / Установка

Для первой установки распакуйте архив **Win64** целиком. [Инструкция на русском](https://github.com/nodzen/DarkCore-KD87A/blob/v1.0.0-rc.4/docs/wiki/Upgrade.md). Для обновления с RC3 достаточно файла `DarkCore-KD87A.bin`. Настройки сбросятся.

- RC4 removes the simulated scanner and its spare queue. Static RAM use drops by 384 bytes and the linked code and constants shrink by 364 bytes. The Windows programs are byte-identical to RC3.
- Install from factory DP V1.04.01 over USB. Connect normally, choose DarkCore and run Check. Confirm the PCB marking yourself. DP cannot identify the MCU over USB.
- For an existing DarkCore 1.0 service, including RC2, reconnect with Esc held. To return to DP, supply the original DP.bin separately.
- Keep Flash and Control for future compatible 1.x releases. Use Choose BIN to select a new firmware file. RC3 introduces the versioned KD87A image format. Older DarkCore files lack this metadata.
- Flash cancels approval if the file changes and checks the returned build before restoring device data. History verifies each transfer against its original digest. Control rejects a firmware change between reading, applying and saving settings.

For the first installation extract the Win64 archive. Verify downloads against a trusted checksum. Read docs/wiki/Upgrade.md and docs/wiki/Validation.md in the source archive before use.
