# Build and reproduce 1.0.0-rc.3

The project is self-contained. No device, stock binary, registry export, HID capture or private SDK is an input. Paths below are relative to the root of this repository. Do not use `python -O`.

Reference environment: macOS arm64, Apple Clang 21.0.0 (clang-2100.4.1.1, `arm-none-eabi` target), CPython 3.12.16, the pins in `requirements.txt` including Zig 0.13.0. `ziglang` supplies LLD and the Win64 C cross-compiler. The Windows tests require a functioning Wine/CrossOver x64 environment with a desktop. No device needed. Other clang versions may change code generation, image ID and timing.

```sh
python3.12 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
sh tools/build.sh
python3 tests/run.py
WINE=wine64 sh tools/test-windows.sh
python3 tools/bundle.py
```

`WINE` must be an executable path or command name. Use a wrapper script if Wine needs additional arguments. `sh tools/build.sh arm` builds only the ARM image. It does not refresh stale EXEs. `sh tools/test-windows.sh compile` only compiles test programs; it does not replace running them. Run the ARM tests **before** either Windows test command: service replies come from the freshly linked image. The Windows script isolates destructive file tests in a temporary directory. Corruption tests operate on a separate `offline-fixture.bin`.

- `tools/pack.py` checks vectors, memory boundaries, section layout and padding; generates metadata, the core ID and an embedded SHA-256 checksum. No vendor base image.
- `tools/normalize_pe.py` clears the COFF wall-clock timestamp on the two unsigned build outputs. Do not run it on signed binaries.
- `tools/bundle.py` checks all three reference hashes in `docs/SHA256SUMS`, the independent Windows version and the descriptor and checksum of the BIN, writes a deterministic three-file archive and prints digests. It deliberately refuses any mismatched output. A different build needs its own qualification and release identity. Comparing the three file hashes is more portable than comparing ZIP compression across zlib implementations.
- CI builds both targets and runs the ARM suite. Win64 execution and real-board tests are separate release gates. Never use CI output as a hardware-approved build by default.

[Release checklist](Release.md) · [RC3 checksums](SHA256SUMS) · [Offline results](Test-results.txt) · [Wiki](wiki/Home.md)
