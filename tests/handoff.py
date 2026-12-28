"""BIOS -> Windows bus reset after a working configured boot keyboard."""

from pathlib import Path

from unicorn import UC_HOOK_MEM_WRITE

U = 0x400C0000
# bcdDevice stores the patch number as packed decimal.
PATCH = int(
    (Path(__file__).resolve().parents[1] / "VERSION")
    .read_text()
    .split("-")[0]
    .split(".")[2]
)
DEV = bytes.fromhex(f"12 01 00 02 00 00 00 40 09 12 01 00 {PATCH:02d} 01 01 02 00 01")


def bios(Board):
    b = Board(0)
    b.start()
    b.frame()
    b.put(U + 20, 1)
    b.setup(0x21, 11, 0)
    assert b.packet(2) == bytes(8)
    return b


def busreset(b, change=False):
    # Inject a change in ATTR between observing BUSIF and clearing the pending event.
    def transition(cpu, access, addr, n, v, data):
        if v & 1:
            b.put(U + 16, 0x7D0)

    if change:
        hook = b.u.hook_add(UC_HOOK_MEM_WRITE, transition, begin=U + 4, end=U + 4)
    b.put(U + 16, 0x7D1)
    b.poll(1)
    if change:
        b.u.hook_del(hook)
    b.put(U + 16, 0x7D0)


def windows(b):
    assert b.get(U + 8) == 0, "BIOS USB address not cleared"
    assert b.setup(128, 6, 256, 0, 64) == DEV
    b.setup(0, 5, 15)
    assert b.get(U + 8) == 15
    assert b.setup(128, 6, 256, 0, 18) == DEV
    assert len(b.setup(128, 6, 512, 0, 255)) == 91
    b.setup(0, 9, 1)
    assert b.packet(2) == bytes(21)
    assert b.packet(3) == bytes(3)
    b.cmd(1)
    assert not b.ops


def race(Board):
    b = bios(Board)
    busreset(b, True)
    windows(b)


def elapse(b, ms):
    # Never skip a 24-bit SysTick revolution. Hold acquisition current to
    # isolate the unconfigured transport timer from the scan watchdog.
    while ms:
        step = min(50, ms)
        ms -= step
        b.cycle = (b.cycle - step * 48000) & 0xFFFFFF
        b.put(b.sy["last_valid"], b.cycle)
        b.poll()


def pullup(cpu, access, a, n, v, writes):
    writes.append(bool(v & 256))


def stale_out(Board):
    from struct import pack

    from board import buf, crc, dn, ep

    for resume in (True, False):
        b = bios(Board)
        if resume:
            b.bus(2)
        # A cancelled SAVE still in endpoint SRAM must not be processed when
        # its completion arrives together with a new configuration or wake.
        request = bytearray(dn + bytes([3, 42])).ljust(32, b"\0")
        request[31] = crc(request)
        b.u.mem_write(buf + b.get(ep + 5 * 16), bytes(request))
        if resume:
            b.put(U + 16, 0x7D4)
            b.poll(1 | (1 << 21))
            b.put(U + 16, 0x7D0)
        else:
            b.u.mem_write(buf, pack("<BBHHH", 0, 9, 1, 0, 0))
            b.poll(0x80000002 | (1 << 21))
            assert not b.packet(0)
        assert not b.ops and 4 not in b.ready and 5 in b.ready
        b.cmd(1)
    print(
        "PASS stale vendor OUT ignored at simultaneous USB resume or configuration, no flash"
    )


def run(Board):
    race(Board)
    stale_out(Board)
    for tries in (1, 3):
        b = bios(Board)
        writes = []

        b.u.hook_add(UC_HOOK_MEM_WRITE, pullup, writes, begin=U + 16, end=U + 16)
        for i in range(tries):
            busreset(b)
            b.put(U + 16, 0x7D0)
            if i:
                assert b.setup(128, 6, 256, 0, 8) == DEV[:8]
            elapse(b, 500)
        elapse(b, 1450)
        assert not writes
        elapse(b, 100)
        assert writes == [False], writes
        elapse(b, 250)
        assert writes == [False, True], writes
        busreset(b)
        elapse(b, 6000)
        assert writes == [False, True]
        windows(b)
        elapse(b, 3500)
        assert writes == [False, True]
        assert b.cmd(4)[:3] == bytes((0x92, tries + 2, 1))
    # Even a very slow host must be able to complete standard control traffic.
    b = bios(Board)
    writes = []
    b.u.hook_add(UC_HOOK_MEM_WRITE, pullup, writes, begin=U + 16, end=U + 16)
    busreset(b)
    for length in (8, 18, 64):
        elapse(b, 1750)
        assert b.setup(128, 6, 256, 0, length) == DEV[:length]
    windows(b)
    elapse(b, 3500)
    assert not writes and b.cmd(4)[:3] == bytes((0x92, 2, 0))
    # Normal configured sleep, detached cable, successful and service paths.
    for case in ("sleep", "detach", "quick", "service"):
        b = bios(Board) if case != "service" else Board(0, esc=True)
        writes = []
        b.u.hook_add(UC_HOOK_MEM_WRITE, pullup, writes, begin=U + 16, end=U + 16)
        b.put(U + 20, 1)
        if case == "sleep":
            b.put(U + 16, 0x7D2)
            b.poll(1)
        else:
            busreset(b)
            if case == "quick":
                windows(b)
            if case == "detach":
                b.put(U + 20, 0)
                b.poll(4)
        elapse(b, 4500)
        assert not writes and not b.ops, (case, writes)
    print(
        "PASS ATTR/BUSIF race, BIOS boot -> Windows NKRO, stalled EP0 one bounded D+ retry, no detach in configured suspend, normal enumeration or service, zero writes"
    )
