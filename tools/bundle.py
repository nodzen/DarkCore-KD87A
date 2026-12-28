"""Build the release archive from the three strictly identified deliverables."""

import hashlib
import struct
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from version import APP_VERSION, IMAGE, PARTS, ROOT, VERSION

build = ROOT / "build"
files = ("DarkCore-Control.exe", "DarkCore-Flash.exe", IMAGE)
bodies = {name: (build / name).read_bytes() for name in files}
image = bodies[files[2]]
expected = (ROOT / "docs/SHA256SUMS").read_text(encoding="ascii").splitlines()
actual = [
    f"{hashlib.sha256(data).hexdigest()}  {name}" for name, data in bodies.items()
]
if len(image) != 65536 or actual != expected:
    raise SystemExit(
        "Outputs differ from docs/SHA256SUMS. Qualify a new build before packaging."
    )
identity = struct.unpack_from("<I", image, 0x9800)[0]
if (
    image[0x9804:0x9810] != b"DCKD87A1" + bytes(PARTS)
    or hashlib.sha256(image[:0x9840] + bytes(32) + image[0x9860:]).digest()
    != image[0x9840:0x9860]
):
    raise SystemExit("Wrong firmware descriptor or checksum")
for file in files[:2]:
    pe = bodies[file]
    if APP_VERSION.encode("utf-16le") not in pe:
        raise SystemExit(f"Wrong release version: {file}")
    offset = struct.unpack_from("<I", pe, 60)[0]
    if pe[offset : offset + 6] != b"PE\x00\x00\x64\x86" or any(
        pe[offset + 8 : offset + 12]
    ):
        raise SystemExit(f"Not a normalized x64 PE file: {file}")
name = f"DarkCore-KD87A-{VERSION}-{identity:08X}-Win64.zip"
# Keep the offline instructions, their local links and rollback helper usable.
for path in (
    "LICENSE",
    "README.md",
    "README.ru.md",
    "docs/Test-results.txt",
    "docs/SHA256SUMS",
    "docs/Build.md",
    "docs/Release.md",
    "CHANGELOG.md",
    "requirements.txt",
    "tools/extract_dp.py",
    "docs/wiki/Home.md",
    "docs/wiki/Upgrade.md",
    "docs/wiki/Control.md",
    "docs/wiki/Architecture.md",
    "docs/wiki/Validation.md",
):
    bodies[path] = (ROOT / path).read_bytes()
with ZipFile(build / name, "w") as archive:
    for filename, data in bodies.items():
        entry = ZipInfo(filename)
        entry.create_system = 3
        entry.external_attr = 0o100644 << 16
        archive.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
with ZipFile(build / name) as archive:
    if tuple(archive.namelist()) != tuple(bodies) or any(
        archive.read(f) != bodies[f] for f in bodies
    ):
        raise SystemExit("Archive read-back failed")
for file in (*files, name):
    print(hashlib.sha256((build / file).read_bytes()).hexdigest(), file, sep="  ")
