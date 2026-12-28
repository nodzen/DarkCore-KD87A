# Build and test

1.0.1 was built on macOS arm64 with Apple Clang 21.0.0 (clang-2100.4.1.1), CPython 3.12.16 and the packages in [requirements.txt](../requirements.txt). Zig 0.13.0 supplies LLD and the Win64 cross-compiler. The Windows tests need Wine or CrossOver with a desktop. No keyboard or factory image is required.

Run from the repository root with Python assertions enabled.

```sh
python3.12 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
sh tools/build.sh
python3 tests/run.py
WINE=wine64 sh tools/test-windows.sh
python3 tools/bundle.py
```

- `sh tools/build.sh arm` builds only the firmware.
- Run the ARM suite first. It generates the service replies used by the Windows tests.
- Set `WINE` to a wrapper script if your setup needs extra arguments. CI uses `sh tools/test-windows.sh compile` to compile the Windows tests without running them.
- `tools/bundle.py` packages the BIN and both EXEs in `build/` only if they match [the reference hashes](SHA256SUMS). A different compiler may change the core ID and scan timing.

## Interactive demo

Run `sh tools/demo.sh`, then start `build/DarkCore-Studio-Demo.exe --studio` on Windows or with Wine. This build uses a simulated keyboard and screen, with no HID access. In the main window, F5 simulates reconnection and A provides a simulated latency sample during measurement. Slots reset on exit; export a .dcfx file to keep an effect. Use `--test` instead of `--studio` for a smoke test.

[Test results](Test-results.txt) · [Release checklist](Release.md)
