"""Exercise the service protocol through its MMIO USB model."""

import re
from struct import unpack_from

from unicorn import UC_HOOK_MEM_WRITE

FIELD = b"0123456789ABCDEF" * 2


def report(cmd):
    return bytes([1, cmd]).ljust(64, b"\0")


def provision(data=FIELD):
    return bytes([1, 22, 0, 0, 0, 32]) + data + bytes(26)


def enum(b):
    b.bus(1)
    assert b.setup(128, 6, 256, n=64)[8:12] == bytes.fromhex("160445c3")
    b.check_name()
    b.setup(0, 5, 9)
    cfg = b.setup(128, 6, 512, n=255)
    assert cfg[81] == cfg[88] == 64
    desc = b.setup(129, 6, 0x2200, 2, 255)
    assert (
        len(desc) == cfg[75]
        and desc.startswith(bytes.fromhex("061bff0991a1018501"))
        and b"\x95\x3f" in desc
    )
    assert b.setup(129, 6, 0x2100, 2, 9) == cfg[68:77]
    b.setup(0, 9, 1)
    assert b.ready[5] == 64


def get(b, cmd):
    b.out(5, report(cmd))
    return b.packet(4)


def identity(b):
    assert get(b, 1) == bytes([1, 1, 0, 0, 0, 1, 0, 2, 1]).ljust(64, b"\0")
    a = get(b, 13)
    z = b.packet(4)
    for i, (p, txt) in enumerate(
        [(a, b"M252,01,KB,JC,GK8110DPRGB,DarkCore"), (z, b"DarkCore service 1.0")]
    ):
        assert p == (bytes([1, 13, 0, 0, i, 50]) + txt).ljust(64, b"\0")
    return a, z


def info(b):
    b.out(5, bytes([1, 13, 68, 78, 0x10, 1, 33, 222]) + bytes(55) + bytes([33 ^ 154]))
    return b.packet(4)


def exercise(Board, folder):
    def fresh(**kw):
        b = Board(127, **kw)
        enum(b)
        return b

    def page(b):
        return bytes(b.u.mem_read(0xDE00, 512))

    b = fresh(identity=None)
    a, z = identity(b)
    before_provision = info(b)
    for i in range(32):
        damaged = bytearray(FIELD)
        damaged[i] = ord("x")
        b.out(5, provision(damaged))
    b.out(5, report(11))
    b.out(5, report(21))
    assert not b.ops and 4 not in b.ready
    b.out(5, provision())
    assert len(b.ops) == 17
    value = bytes([1, 21, 0, 0, 0, 32]) + FIELD + bytes(26)
    assert get(b, 21) == value and page(b)[28:60] == FIELD
    b.out(5, provision(b"f" * 32))
    assert len(b.ops) == 17 and get(b, 21) == value
    p = info(b)
    assert p == before_provision
    assert p[16] and unpack_from("<II", p, 8) == (0xF25210, b.get(0x9800))
    (folder / "reply.h").write_text(
        "".join(
            "static const unsigned char "
            + name
            + "[64]={"
            + ",".join(map(str, data))
            + "};\n"
            for name, data in [
                ("arm_reply", p),
                ("target_version", a),
                ("target_date", z),
            ]
        )
    )
    parts = [
        int(v) for v in re.findall(r"\d+", (folder.parent / "VERSION").read_text())
    ]
    version = bytes(parts).ljust(4, b"\0")
    package = (folder / "DarkCore-KD87A.bin").read_bytes()
    assert package[0x9800:0x9804] == p[12:16]
    assert package[0x9804:0x9810] == b"DCKD87A1" + version
    assert package[0x9810:0x9814] == p[8:12]
    assert p[17:21] == version and p[21:63] == bytes(42)
    normal = Board(127, identity=page(b))
    normal.start()
    normal.frame()
    assert normal.cmd(10) == version + p[12:16] + p[8:12]
    normal.cmd(2, normal.cmd(1) + b"\1", ok=False)
    normal.cmd(16, ok=False)
    print(
        "PASS version, PDID and core match in service and runtime; rejects extra profile data"
    )
    installed = page(b)
    (folder / "fixture-id.bin").write_bytes(installed)
    for idle in (0, 127):
        n = Board(idle, identity=installed)
        n.start()
        n.frame()
        n.cmd(1)
        assert not n.ops
        for command in (1, 13, 21, 22, 11):
            n.out(5, report(command)[:32])
            assert 4 not in n.ready and not n.ops
        n = Board(idle, identity=installed, esc=True)
        enum(n)
        identity(n)
        assert get(n, 21) == value
    for fail in range(1, 18):
        b = fresh(identity=None)
        b.fail = fail
        b.out(5, provision())
        assert len(b.ops) == fail
        b = fresh(identity=page(b))
        b.out(5, provision())
        assert get(b, 21) == value
    for i in range(32):
        wrong = bytearray(installed)
        wrong[28 + i] ^= 1
        b = fresh(identity=bytes(wrong))
        assert not b.ops
    b = fresh(identity=installed, damage=True)
    assert not info(b)[16]
    print(
        "PASS 1.0 service",
        "Dark Project KD87A UTF-16LE (normal + service), service descriptors, version, identity, 17 interrupted writes, immutable ID, Esc both polarities, normal-mode isolation, corrupt payload",
    )
    b = fresh(identity=installed, esc=True)
    b.out(5, report(11))
    assert not b.ops
    for i in range(512):
        assert get(b, 21) == value
        get(b, 1)
        bad = bytearray(report(11))
        bad[i // 8] ^= 1 << (i % 8)
        b.out(5, bytes(bad))
        assert not b.ops
        if 4 in b.ready:
            b.packet(4)
    get(b, 21)
    get(b, 1)
    enum(b)
    b.out(5, report(11))
    assert not b.ops
    get(b, 21)
    get(b, 1)
    b.fail = 1
    b.out(5, report(11))
    assert b.ops == [(34, 0xFE00)] and not b.get(0x40000008)
    b = fresh(identity=installed, esc=True)
    identity(b)
    get(b, 21)
    get(b, 1)
    stops = []

    def stop(cpu, access, addr, n, v, _):
        stops.append(v)
        cpu.emu_stop()

    b.u.hook_add(UC_HOOK_MEM_WRITE, stop, begin=0x40000008, end=0x40000008)
    try:
        b.out(5, report(11))
    except AssertionError:
        assert stops == [1]
    assert (
        stops == [1]
        and b.ops == [(34, 0xFE00)]
        and page(b) == installed
        and bytes(b.u.mem_read(0xFE00, 512)) == b"\xff" * 512
    )
    print(
        "PASS 1.0 service",
        "512 malformed handoffs, bus reset disarms, FMC fail stops, expected single FE00 erase and CHIPRST request (no LDROM emulation)",
    )
