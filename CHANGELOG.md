# DarkCore 1.0.0-rc.2 · KD87A White · BC835225

**Pre-release for GK8110P RGB REV1.1 with M252SD2AE and the original loader.** All results are offline. Full updates reset settings. Hardware testing and recovery validation are pending.

- Flash and Control detect firmware versions and share Russian and English UI settings. Control checks the exact core and version before changing the profile.
- The 1.0 protocol uses a 12-byte profile and reports the same build in service and normal modes. Earlier development services, including RC1, are incompatible.
- Flash supports a guarded installation from DP V1.04.01 with a live SWD check via local OpenOCD. Returning to DP requires a separately supplied matching DP.bin. No vendor image is included.
- Flash checks the target DarkCore build before restoring the factory field and again after readback. The offline suite covers mismatched devices, interrupted transfers, damaged settings, RGB at 2 kHz and USB wake.

Extract the Win64 archive together. Read docs/wiki/Upgrade.md and docs/wiki/Validation.md in the source archive before use.
