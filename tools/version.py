"""A single version source for the image, Win32 resources, tests and archive."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = (ROOT / "VERSION").read_text(encoding="ascii").strip()
m = re.fullmatch(r"1\.0\.(0|[1-9]\d?)(?:-rc\.([1-9]\d?))?", VERSION)
if not m:
    raise ValueError("Expected 1.0.patch or 1.0.patch-rc.N")
PARTS = (1, 0, int(m[1]), int(m[2] or "0"))
IMAGE = "DarkCore-KD87A.bin"
if __name__ == "__main__":
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    (build / "version.h").write_text(f'''#pragma once
#define DC_RELEASE "{VERSION}"
#define DC_TITLE L"{VERSION}"
#define DC_PARTS {",".join(map(str, PARTS))}
#define DC_BIN L"{IMAGE}"
#define USB_BCD_LOW 0x{PARTS[2]:02d}
''')
