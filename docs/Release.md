# Preparing a GitHub pre-release

1. Use only this repository. Keep lab work, device identifiers, stock firmware, transfer logs and private migration utilities out of the Git tree.
2. Follow [Build.md](Build.md). For firmware-only releases change `VERSION` and keep `windows/VERSION` unchanged. For a new tool release update `windows/VERSION` separately. Then test the linked image and both applications, review their hashes and record the three files in `docs/SHA256SUMS` in Control, Flash, BIN order. Update the results, Wiki and changelog. Never replace a published build in place. For a firmware-only change check that both EXE hashes still match the previous release. Existing users with compatible tools only need the new BIN.
3. From the clean release commit run `WINE=wine64 sh tools/release.sh` in the active Python environment. This exports HEAD, extracts the source ZIP, rebuilds both targets, runs the ARM and Win64 suites, checks all three known hashes and creates the assets under `build/release-<version>/`. Use an absolute path for a custom Wine wrapper. The script refuses to overwrite an existing release directory.
4. Verify the commit and review the archives. Suggested tag for this candidate is `v1.0.0-rc.3`. Use **Pre-release** and leave **Latest** off. Use RELEASE.md as the release text. Attach the Win64 archive, BIN, corresponding GPL source ZIP, Wiki ZIP, test results and SHA256SUMS. Checksums do not authenticate the publisher.
5. The Wiki also works directly under [docs/wiki](wiki/Home.md). For a separate Wiki, unpack its ZIP in the Wiki repository. Review [hardware qualification](wiki/Validation.md) before considering a stable release.

The script performs no upload, tag creation or hardware operations.
