# DarkCore 1.0.0-rc.4 · KD87A White · EE3DF523

**Pre-release for the optical GK8110P RGB REV1.1 with M252SD2AE and the original loader.** Tested offline. Physical installation and recovery remain unverified. A full update resets settings.

- RC4 removes the simulated scanner and its spare queue. Static RAM use drops by 384 bytes and the linked code and constants shrink by 364 bytes. The Windows programs are byte-identical to RC3.
- Install from factory DP V1.04.01 over USB. Connect normally, choose DarkCore and run Check. Confirm the PCB marking yourself. DP cannot identify the MCU over USB.
- For an existing DarkCore 1.0 service, including RC2, reconnect with Esc held. To return to DP, supply the original DP.bin separately.
- Keep Flash and Control for future compatible 1.x releases. Use Choose BIN to select a new firmware file. RC3 introduces the versioned KD87A image format. Older DarkCore files lack this metadata.
- Flash cancels approval if the file changes and checks the returned build before restoring device data. History verifies each transfer against its original digest. Control rejects a firmware change between reading, applying and saving settings.

For the first installation extract the Win64 archive. Verify downloads against a trusted checksum. Read docs/wiki/Upgrade.md and docs/wiki/Validation.md in the source archive before use.
