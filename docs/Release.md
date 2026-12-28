# Release checklist

1. Set `VERSION` for the firmware. Change `windows/VERSION` only when releasing new Windows tools.
2. [Build and test](Build.md). For firmware-only changes, verify that both EXE hashes match the previous release.
3. Record the hashes in [SHA256SUMS](SHA256SUMS) in Control, Flash, BIN order. Update [test results](Test-results.txt), [Wiki](wiki/Home.md) and [release notes](../CHANGELOG.md). Commit the changes.
4. From a clean checkout run `WINE=wine64 sh tools/release.sh`. It rebuilds the source ZIP, runs both suites and checks the results against the committed files.
5. Review `build/release-<version>/`. Tag the tested commit and publish the files with `RELEASE.md` as the description. Mark release candidates as **Pre-release** and leave **Latest** off.

Keep factory images, private utilities, device identifiers and USB captures out of the repository and release archives. Publish changed binaries under a new version.
