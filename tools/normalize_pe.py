"""Remove Zig 0.13's wall-clock COFF timestamp before signing or hashing."""

from pathlib import Path
from struct import pack_into, unpack_from

for app in ("Flash", "Control"):
    path = Path("build") / f"DarkCore-{app}.exe"
    data = bytearray(path.read_bytes())
    pe = unpack_from("<I", data, 60)[0]
    opt = pe + 24
    if (
        data[:2] != b"MZ"
        or data[pe : pe + 6] != b"PE\0\0\x64\x86"
        or unpack_from("<H", data, opt)[0] != 0x20B
        or unpack_from("<I", data, opt + 64)[0]
        or unpack_from("<II", data, opt + 112 + 4 * 8) != (0, 0)
    ):
        raise ValueError(f"Expected an unsigned PE32+ x64 image: {path}")
    pack_into("<I", data, pe + 8, 0)
    path.write_bytes(data)
