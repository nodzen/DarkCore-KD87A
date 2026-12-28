"""Firmware and Windows tools have independent release versions."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = (ROOT / "VERSION").read_text(encoding="ascii").strip()
APP_VERSION = (ROOT / "windows/VERSION").read_text(encoding="ascii").strip()
pattern = r"1\.(0|[1-9]\d?)\.(0|[1-9]\d?)(?:-rc\.([1-9]\d?))?"
if not re.fullmatch(pattern, APP_VERSION):
    raise ValueError("Invalid Windows version")
m = re.fullmatch(pattern, VERSION)
if not m:
    raise ValueError("Expected 1.minor.patch or 1.minor.patch-rc.N")
PARTS = (1, int(m[1]), int(m[2]), int(m[3] or "0"))
for tag in (VERSION, APP_VERSION):
    if tag.startswith("1.0.0-rc.") and int(tag.split(".")[-1]) < 4:
        raise ValueError("Minimum supported release: 1.0.0-rc.4")
IMAGE = "DarkCore-KD87A.bin"
if __name__ == "__main__":
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    (build / "version.h").write_text(f'''#pragma once
#define DC_RELEASE "{APP_VERSION}"
#define DC_TITLE L"{APP_VERSION}"
#define DC_PARTS {",".join(map(str, PARTS))}
#define DC_BIN L"{IMAGE}"
#define USB_BCD_LOW 0x{PARTS[2]:02d}
''')
