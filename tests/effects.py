"""Exercise onboard programs, flash rollback and volatile streaming over vendor HID."""

from struct import pack
from zlib import crc32

from gaming import new


def pattern(n):
    name = f"Ночь {n}".encode("utf-16le").ljust(18, b"\0")
    return (name + bytes([2, 0, 255, 0, 0, 4, 1, 0, 0, 255, 4, 2])).ljust(140, b"\0")


def read(b, slot):
    return b"".join(b.cmd(11, bytes([slot, i]))[:20] for i in range(7))


def write(b, slot, data, error=0, corrupt=False):
    for i in range(7):
        b.cmd(12, bytes([slot, i]) + data[i * 20 : i * 20 + 20])
    b.cmd(13, pack("<BI", slot, crc32(data) ^ int(corrupt)), error=error)


def run(Board):
    b, s = new(Board, 1)
    assert not any(read(b, 1))
    b.cmd(11, b"\4", error=1)
    b.cmd(12, b"\1\1", error=1)
    b.cmd(13, b"\1", error=1)
    write(b, 1, pattern(1), 1, True)
    for pos, value in [(18, 25), (19, 1), (23, 0), (24, 3)]:
        bad = bytearray(pattern(1))
        bad[pos] = value
        write(b, 1, bad, 1)
    assert not b.ops
    s[6:11] = bytes([1, 12, 54, 110, 100])
    b.cmd(2, s)
    for i in range(1, 4):
        write(b, i, pattern(i))
        assert read(b, i) == pattern(i)
    assert b.cmd(11)[0] == 2  # Slot saves never commit temporary input changes.
    b.ops.clear()
    write(b, 1, pattern(1))
    assert not b.ops
    # A torn replacement must not replace a previously verified program.
    b.fail = 113
    write(b, 3, pattern(8), 1)
    assert read(b, 3) == pattern(3)
    b.fail = None
    b.ops.clear()
    s[6] = 3
    b.cmd(2, s)
    b.cmd(3)
    pages = bytes(b.u.mem_read(0x9C00, 1024))
    b = Board(127, pages)
    b.start()
    b.frame()
    assert b.cmd(1) == s and b.cmd(11)[:12] == s
    for i in range(1, 4):
        assert read(b, i) == pattern(i)
    write(b, 2, bytes(140), 1)
    assert not b.ops

    def advance(n):
        for _ in range(n):
            b.frame()

    def levels():
        return b.get(0x40059050), b.get(0x40058060)

    advance(2)
    assert levels() == (96, 0), levels()
    advance(40)
    assert levels() == (48, 48), levels()
    advance(40)
    assert levels() == (0, 96), levels()
    b.cmd(14, bytes([1, 255, 0, 255]))
    advance(3)
    assert levels() == (96, 96) and b.cmd(1) == s
    advance(800)
    assert levels() == (96, 0)
    b.cmd(14, bytes([1, 255, 0, 255]))
    b.cmd(14)
    advance(3)
    assert levels() == (96, 0)
    for digit in (1, 3, 0, 2):
        keys = [(10, 5), (digit or 10, 1)]
        for _ in range(5):
            b.frame(keys)
        assert b.cmd(1)[6] == digit + 1
        for _ in range(4):
            b.frame(keys[1:])
        advance(5)
        assert 2 not in b.ready and not b.ops
    s[0] = 2
    b.cmd(2, s, ok=False)
    s[6] = 1
    b.cmd(2, s)
    b.cmd(14, bytes([1, 10, 20, 30]), error=1)
    assert not b.ops
    write(b, 1, bytes(140))
    assert not any(read(b, 1)) and read(b, 2) == pattern(2)
    print(
        "PASS 3 RGB slots, UTF-16, staged CRC, active erase guard, autonomous loop, Fn+0..3, 1 kHz stream, timeout, no stream writes"
    )

    # The four brightness settings must leave PWM ratios unchanged at 2 kHz.
    ref = None
    for level in (100, 75, 50, 25):
        s[10] = level
        b.cmd(2, s)
        advance(3)
        ratios = levels()
        if not ref:
            ref = ratios
        assert ratios == ref
        count = 0
        for _ in range(20):
            b.frame()
            masks = b.get(b.sy["lamp"] + 16)
            count += masks != 0x3F3F3F3F
        assert count == level // 5, (level, count)
    print("PASS 2 kHz fixed RGB compares, whole-frame brightness 25/50/75/100%")


def timing(Board):
    from rgb_save import BusClock
    from verify import T

    b, s = new(Board, 1)
    s[6:11] = bytes([1, 255, 255, 255, 100])
    b.cmd(2, s)
    for _ in range(3):
        b.frame()
    b.put(b.sy["period"], 1400)
    b.put(b.sy["next_period"], 1400)
    b.put(T + 4, 1400)
    b.call(b.sy["light_sof"])
    b.call(b.sy["light_sof"])
    b.cmd(14, bytes([1, 100, 120, 145]))
    clock = BusClock(b, 8)
    peak = 0
    for i in range(34):
        clock.base = i * 2800
        cost = clock.slot(delay=4)
        assert cost < 2800 and not b.get(b.sy["missed"]), (i, cost, clock.cnt)
        peak = max(peak, clock.cnt[-1])
    clock.unhook()
    assert b.get(0x40059050) != 96
    print(
        "PASS 1 kHz RGB frame swap at scan boundary, peak setup", peak, "of 1240 ticks"
    )


def spatial(Board):
    from rgb_save import BusClock
    from verify import T

    b, s = new(Board, 1)
    s[6:11] = bytes([1, 255, 255, 255, 100])
    b.cmd(2, s)
    b.frame()
    program = bytearray(pattern(1))
    program[19] = 32
    program[23] = program[28] = 17
    for i in range(7):
        b.cmd(12, bytes([1, i]) + program[i * 20 : i * 20 + 20])
    b.cmd(15, pack("<BI", 1, crc32(program)))
    b.frame()
    b.cmd(14, b"\2")
    b.put(b.sy["period"], 1400)
    b.put(b.sy["next_period"], 1400)
    b.put(T + 4, 1400)
    b.call(b.sy["light_sof"])
    b.call(b.sy["light_sof"])
    clock = BusClock(b, 8)
    peak = 0
    colors = []
    for i in range(34):
        clock.base = i * 2800
        colors.append((b.get(0x40059050), b.get(0x40058060)))
        cost = clock.slot(delay=4)
        assert cost < 2800 and not b.get(b.sy["missed"]), (i, cost, clock.cnt)
        peak = max(peak, cost)
    clock.unhook()
    assert (
        colors[0] == (96, 0)
        and len(set(colors[:17])) >= 8
        and colors[:17] == colors[17:]
    ), colors
    b.poll()
    b.poll()
    for _ in range(21):
        b.frame()
    assert b.get(0x40058060) > 0
    b.cmd(14)
    b.frame()
    assert b.get(0x40058060) == 96 and not b.ops
    write(b, 1, program)
    s[6] = 2
    b.cmd(2, s)
    b.cmd(3)
    cold = Board(127, bytes(b.u.mem_read(0x9C00, 1024)))
    cold.start()
    cold.frame()
    assert cold.cmd(1) == s and read(cold, 1) == program
    assert cold.get(0x40059050) == 96 and cold.get(0x40058060) == 0
    for _ in range(24):
        cold.frame()
    assert cold.get(0x40058060) > 0
    print(
        "PASS 17-column wave, RAM preview, stop, cold boot, 1 kHz worst IRQ",
        peak,
        "of 2800 cycles",
    )


def usb_lifetime(Board):
    for event in ("configuration", "reset", "suspend"):
        b, s = new(Board, 1)
        s[6:11] = bytes([1, 255, 0, 0, 100])
        b.cmd(2, s)
        b.cmd(14, bytes([1, 0, 0, 255]))
        b.frame()
        b.frame()
        assert b.get(0x40058060) == 96
        program = pattern(1)
        for i in range(7):
            b.cmd(12, bytes([1, i]) + program[i * 20 : i * 20 + 20])
        if event == "suspend":
            b.bus(2)
            b.bus(4)
        else:
            if event == "reset":
                b.bus(1)
                b.setup(0, 5, 9)
            b.setup(0, 9, 1)
        b.frame()
        b.frame()
        assert b.get(0x40058060) == 0 and b.get(0x40059050) == 96, event
        b.cmd(13, pack("<BI", 1, crc32(program)), error=1)
        assert not b.ops and not any(read(b, 1)) and b.cmd(1) == s
    print(
        "PASS USB reconfiguration, reset and suspend drop screen colour and unfinished uploads"
    )


def input_priority(Board):
    from board import ep
    from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE

    # Long last step previously forced almost 24 comparisons per column before HID.
    b, s = new(Board, 1, 0, 0)
    program = (
        pattern(1)[:18]
        + bytes([24, 4 << 5])
        + b"".join(
            bytes([255, i * 10, 255 - i * 10, 1 if i != 23 else 240, 2])
            for i in range(24)
        )
    )
    write(b, 1, program)
    s[6], s[10] = 2, 100
    b.cmd(2, s)
    for _ in range(19):
        b.frame()
    b.frame([(1, 3)], drain=False)
    count = 0
    sent = []

    def step(cpu, addr, size, data):
        nonlocal count
        count += 1

    def arm(cpu, access, addr, size, value, data):
        sent.append(count)

    u = b.u
    code = u.hook_add(UC_HOOK_CODE, step)
    addr = ep + 2 * 16 + 4
    out = u.hook_add(UC_HOOK_MEM_WRITE, arm, begin=addr, end=addr)
    u.ctl_flush_tb()
    b.poll()
    u.hook_del(code)
    u.hook_del(out)
    assert len(sent) == 1 and sent[0] < 2000 and count - sent[0] > 500, (sent, count)
    assert b.packet(2)[1] == 16
    print(
        "PASS 24-step comet: keyboard IN armed before RGB rendering (<2000 emulated instructions)"
    )


def stripes(Board):
    from unicorn import UC_HOOK_MEM_WRITE

    b, s = new(Board, 1)
    # Two sharp bands: red/black. The first colour spans the cycle boundary.
    program = bytearray(pattern(1))
    program[19] = 2 << 5
    program[23] = program[28] = 17
    program[27] = 0
    write(b, 1, program)
    s[6], s[10] = 2, 100
    b.cmd(2, s)
    b.frame()
    b.frame()
    writes = []

    def record(cpu, access, addr, size, value, data):
        if 0x50 <= addr % 4096 <= 0x64:
            writes.append(addr)

    b.u.hook_add(UC_HOOK_MEM_WRITE, record, begin=0x40058000, end=0x4005BFFF)
    for _ in range(2):
        writes.clear()
        b.call(b.sy["light_sof"])
        b.call(b.sy["light_sof"])
        for col in range(17):
            red = col == 0 or col >= 9
            assert b.get(0x40059050) == (96 if red else 0)
            assert b.get(b.sy["lamp"] + 8) == (576 if red else 0)
            b.pending = 1
            b.call(b.irq)
        b.poll()
        assert len(writes) == 3 * 24, len(writes)
    print(
        "PASS two-band RGB: 72 instead of 408 PWM compare writes per scan, black columns idle"
    )
