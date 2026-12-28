"""Black-box checks: linked APROM against real USB setup/reset and sample service."""

import struct

USB = 0x400C0000
T = 0x40051004
A = [(1, 3)]


def startup(Board):
    b = Board(127)
    b.start()
    b.frame()
    s = bytearray(b.cmd(1))
    s[6:11] = bytes((1, 255, 0, 128, 100))
    b.cmd(2, s)
    b.put(USB + 20, 1)
    b.bus(2)
    for _ in range(16):
        b.frame()
    assert 2 not in b.ready and 5 not in b.ready
    # VBUS remains on. No observed RESUME. Hardware now reports active bus.
    for f in range(6):
        b.put(USB + 140, (2046 + f) % 2048)
        b.poll(16)
        b.frame()
    assert 2 in b.ready and 5 in b.ready, (
        f"host returned but HID keys/Control still asleep: {b.ready}"
    )
    assert b.packet(2) == bytes(21)
    for _ in range(6):
        b.frame(A)
    assert b.packet(2)[1] == 16 and b.cmd(1) == s


def new(Board, rate, down=1, up=1, quick=False):
    b = Board(127)
    b.start()
    b.frame()
    s = bytearray(b.cmd(1))
    s[:3] = bytes([rate, down, up])
    s[11] = int(quick)
    assert b.cmd(2, s) == s
    b.frame()
    assert b.get(T) == (1412 if rate == 1 else 706)
    return b, s


def wake_loop(Board, rate):
    from unicorn import UC_HOOK_MEM_WRITE

    b, s = new(Board, rate)
    s[6:11] = bytes((1, 255, 0, 128, 100))
    b.cmd(2, s)
    b.put(USB + 20, 1)
    pulses = []

    def track(cpu, access, a, n, v, data):
        if a % 4096 == 0xB8 and v != 63:
            pulses.append(a)

    b.u.hook_add(UC_HOOK_MEM_WRITE, track, begin=0x40058000, end=0x4005BFFF)
    for i in range(32):
        b.bus(2)
        pulses.clear()
        for _ in range(5):
            b.frame()
        assert not pulses and 2 not in b.ready and 5 not in b.ready
        if i % 4 == 0:
            b.bus(4)
        elif i % 4 == 1:
            for f in (2043, 2043, 2047):
                b.put(USB + 140, f)
                b.poll(16)
                b.frame()
                assert not pulses and 5 not in b.ready
            b.put(USB + 140, 0)
            b.poll(16)
        elif i % 4 == 2:
            assert b.setup(128, 8, n=1) == b"\1"
        else:
            b.bus(1)
            b.setup(0, 5, 9)
            b.setup(0, 9, 1)
        for f in range(6):
            b.put(USB + 140, f + 1)
            b.poll(16)
            b.frame()
        assert pulses and b.packet(2) == bytes(21) and b.cmd(1) == s, (i, b.ready)
        if 3 in b.ready:
            b.packet(3)
        for keys in (A, []):
            for _ in range(5):
                b.frame(keys)
            assert b.packet(2)[1] == (16 if keys else 0)
    assert not b.ops
    print(
        "PASS 32 wake cycles at",
        rate,
        "kHz: RESUME, consecutive SOF incl wrap, EP0 SETUP, host reset; HID, RGB, Control, no Flash",
    )


def profile(Board, rate):
    b, s = new(Board, rate)
    for i, v in ((0, 0), (0, 3), (1, 3), (2, 255), (11, 2)):
        bad = s.copy()
        bad[i] = v
        b.cmd(2, bad, ok=False)
        assert b.cmd(1) == s
    for down, up in ((1, 1), (1, 2), (2, 1), (0, 1), (1, 0), (6, 4)):
        s[1:3] = bytes((down, up))
        assert b.cmd(2, s) == s
        for keys, ms in ((A, down), ([], up)):
            for _ in range(ms * rate):
                b.frame(keys)
                assert 2 not in b.ready, (rate, down, up, keys)
            b.frame(keys)
            assert b.packet(2)[1] == (16 if keys else 0)
    s[1:3] = b"\1\1"
    s[11] = 1
    b.cmd(2, s)
    b.cmd(3)
    cold = Board(127, bytes(b.u.mem_read(0x9C00, 1024)))
    cold.start()
    cold.frame()
    assert cold.get(T) == (1412 if rate == 1 else 706) and cold.cmd(1) == s
    # No one-scan glitches. Adjacent Q keeps the ordinary delay.
    s[1:3] = b"\4\4"
    b.cmd(2, s)
    for key in ((1, 3), (2, 2), (2, 3), (3, 3), (1, 2)):
        b.frame([key])
        b.frame()
        assert 2 not in b.ready
        for keys in ([key], []):
            for _ in range(4 * rate if key == (1, 2) else 1):
                b.frame(keys)
                assert 2 not in b.ready
            b.frame(keys)
            assert any(b.packet(2)) == bool(keys)
    # Rate switch discards the first candidate, does not auto-boost after a failure.
    for newrate in (3 - rate, rate) * 8:
        b.frame(A)
        s[0] = newrate
        b.cmd(2, s)
        b.frame(A)
        assert 2 not in b.ready
        b.frame(A)
        assert b.packet(2)[1] == 16
        b.frame()
        b.frame()
        assert not any(b.packet(2))
    b.expire = True
    for _ in range(3):
        b.call(b.irq)
    b.expire = False
    b.frame()
    slower = b.get(T)
    assert slower == (2824 if rate == 1 else 1412)
    for newrate in (1, 2):
        s[0] = newrate
        b.cmd(2, s)
        b.frame()
        assert b.get(T) == slower
    print(
        "PASS",
        rate,
        "kHz: 1/1 1/2 2/1 0/1 1/0 6/4 ms; WASD incl chatter and adjacent Q, saved startup, 16 changes, sticky safety",
    )


def measured(Board, rate):
    b, _s = new(Board, rate)

    def read(op=8):
        return struct.unpack("<5I", b.cmd(op)[:20])

    assert not any(read())
    assert b.cmd(8)[20] in (1, 2)
    b.frame()
    b.frame()
    # Force the downcounter to wrap between column 1 and the ACK.
    assert b.cmd(8)[20] == 2
    b.setup(33, 9, 512, n=1, data=b"\x02")
    assert b.cmd(8)[20] == 2
    b.cycle = 12000
    for _ in range(rate + 1):
        b.frame(A + [(4, 6)])  # unused seventh row is not a chord
    assert 2 in b.ready
    origin = b.get(b.sy["edge"])
    assert origin < 12000
    # poll_once samples watchdog SysTick, then usb_poll timestamps the event.
    b.cycle = (origin - 72000 + 2 * 240) & 0xFFFFFF
    b.packet(2)
    b.setup(33, 9, 512, n=1, data=b"\x00")
    n, last, total, ready, bad = read()
    assert (n, last, total, bad) == (1, 72000, 72000, 0) and 0 < ready < last, (
        n,
        last,
        total,
        ready,
        bad,
    )

    def release():
        for _ in range(rate + 1):
            b.frame()
        if 2 in b.ready:
            b.packet(2)
        b.frame()

    release()
    for _ in range(rate + 1):
        b.frame(A + [(3, 3)])
    if 2 in b.ready:
        b.packet(2)
    release()
    assert read()[0] == 1
    for _ in range(rate + 1):
        b.frame(A)
    b.put(USB + 32, 0x100)
    b.packet(2)
    b.put(USB + 32, 0)
    assert read()[0] == 1
    b.cycle = (b.cycle - 2600000) & 0xFFFFFF
    b.frame()
    release()
    assert read()[0] == 1 and read()[4] >= 1
    assert not any(read(9)) and not b.get(b.sy["meter_lease"]) and not b.ops
    print(
        "PASS",
        rate,
        "kHz: 72000 cycles = 1.500 ms injected over wrap, no chords/NAK/expired sample, STOP; no writes",
    )


def scan_recovery(Board):
    for idle in (0, 127):
        b = Board(idle)
        b.start()
        # Reject ambiguous startup frames even if all four FIFO slots fill.
        ambiguous = [(c, r) for c in range(10) for r in range(6)]
        for _ in range(4):
            b.frame(ambiguous, drain=False)
        for _ in range(4):
            b.poll()
        b.cmd(4)
        assert b.scans == 4 and 2 not in b.ready
        b.frame()
        b.cmd(4)
        assert b.scans == 0x85
        # Hold A and Fn+F1, then stop the timer with an unread frame in the FIFO.
        chord = A + [(10, 5), (2, 0)]
        for _ in range(6):
            b.frame(chord)
        assert b.packet(2)[1] == 16 and any(b.packet(3))
        b.frame(chord, drain=False)
        b.cycle = (b.cycle - 384000) & 0xFFFFFF
        b.poll()
        assert b.packet(2) == bytes(21) and b.packet(3) == bytes(3)
        b.cycle = (b.cycle - 384000) & 0xFFFFFF
        b.poll()
        assert struct.unpack("<5IB", b.cmd(5))[4] == 1
        assert 2 not in b.ready and 3 not in b.ready
        for _ in range(4):
            b.frame(A)
            assert 2 not in b.ready
        b.frame(A)
        assert b.packet(2)[1] == 16 and 3 not in b.ready and not b.ops
    print(
        "PASS both matrix polarities: calibration retry, full FIFO, watchdog releases "
        "keys and media once, fresh debounce after restart"
    )


def validate(Board):
    scan_recovery(Board)
    startup(Board)
    for rate in (1, 2):
        profile(Board, rate)
        measured(Board, rate)
        wake_loop(Board, rate)


def socd_profile(Board):
    # Keep physical ordering independent of the current filter / SOCD policy.
    for pair, (left, right, a, d) in enumerate(
        [((1, 3), (3, 3), 4, 7), ((2, 2), (2, 3), 26, 22), ((1, 2), (3, 2), 20, 8)]
    ):
        b, s = new(Board, 2, 0, 0)

        def expect(*keys, b=b):
            want = bytearray(21)
            for k in keys:
                want[1 + k // 8] |= 1 << (k % 8)
            assert b.packet(2) == want

        s[3 + pair] = 1
        b.cmd(2, s)
        b.frame([left])
        expect(a)
        b.frame([left, right])
        expect(d)
        # Adjust debounce with both switches down. No spurious release.
        s[1] = 2
        b.cmd(2, s)
        b.frame([left, right])
        assert 2 not in b.ready
        for mode, keys in ((2, [a]), (3, []), (0, [a, d]), (1, [d])):
            s[3 + pair] = mode
            b.cmd(2, s)
            b.frame([left, right])
            expect(*keys)
        b.frame([left])
        expect(a)
        b.frame()
        expect()
        s[1] = 0
        b.cmd(2, s)
        b.frame([left, right])  # same frame: no winner
        assert 2 not in b.ready and not b.ops
    print(
        "PASS SOCD A/D, W/S, Q/E: held order survives filter and mode edits, ties neutral"
    )
