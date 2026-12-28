"""APROM contains one linked image and ISP metadata, never DP instructions."""

from hashlib import sha256
from pathlib import Path
from struct import iter_unpack, pack_into, unpack_from

from elftools.elf.elffile import ELFFile
from version import IMAGE, PARTS, VERSION

if not __debug__:
    raise SystemExit("assertions required")
t = Path("build")
span = 0x9800
with (t / "core.elf").open("rb") as f:
    elf = ELFFile(f)
    text = elf.get_section_by_name(".text")
    code = text.data()
    assert text["sh_addr"] == 0 and 320 < len(code) <= span and len(code) % 4 == 0
    assert unpack_from("<II", code) == (0x20002000, elf.header.e_entry)
    assert all((p & 1) and 320 < p < len(code) for p in unpack_from("<79I", code, 4))
    assert not [
        sec.name
        for sec in elf.iter_sections()
        if sec["sh_flags"] & 2 and sec.name not in (".text", ".bss") and sec.data_size
    ]
    assert elf.get_section_by_name(".bss").data_size <= 0x1800
    assert not any(
        s.name in ("version_reply", "dispatch_reset")
        for s in elf.get_section_by_name(".symtab").iter_symbols()
    )
b = bytearray(b"\xff" * 65536)
b[: len(code)] = code
s = 0x811C9DC5
for (w,) in iter_unpack("<I", b[:span]):
    s = (s ^ w) * 16777619 & 0xFFFFFFFF
pack_into("<I", b, 0x9800, s)
# Recreate the board's final data page explicitly. No APROM base image.
b[0xFE00:] = bytes(512)
for a, v in [
    (0xFE00, b"May  4 2023"),
    (0xFE0C, b"14:09:25"),
    (0xFE1C, b"M252,01,KB,JC,GK8110DPRGB,V1.04.01"),
]:
    b[a : a + len(v)] = v
pack_into("<I", b, 0xFE50, 0x12345678)
pack_into("<I", b, 0xFFE0, 0x508011)
assert (
    len(b) == 65536
    and b[len(code) : 0x9800] == b"\xff" * (0x9800 - len(code))
    and b[0x9804:0xFE00] == b"\xff" * (0xFE00 - 0x9804)
)
# Versioned descriptor in the core-ID page. Hash the entire image with
# the digest slot zeroed, including the version, board and final loader page.
pack_into(
    "<8s4BII4B36s",
    b,
    0x9804,
    b"DCKD87A1",
    *PARTS,
    0x00F25210,
    len(code),
    0x10,
    1,
    12,
    0,
    b"GK8110P RGB REV1.1",
)
b[0x9840:0x9860] = bytes(32)
b[0x9840:0x9860] = sha256(b).digest()
(t / IMAGE).write_bytes(b)
(t / "core_id.h").write_text(f"#define CORE_ID 0x{s:08x}u\n")
print(
    f"{VERSION} single APROM, 1 vector table at 0, {len(code)} bytes code+rodata, id {s:08X}, SHA256 {sha256(b).hexdigest()}"
)
