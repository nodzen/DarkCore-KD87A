"""Replay the observed late column, with additional MMIO cost as a sensitivity test.
The board reported P=694, start=80 and setup=544. Neither the preceding
period nor the bus wait states are present in the report. Do not treat as a trace.
"""

from gaming import new
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from verify import T, WallClock, readings


class BusClock(WallClock):
    def __init__(self, board, wait):
        super().__init__(board, 2)
        self.wait = wait
        self.hooks.append(
            board.u.hook_add(
                UC_HOOK_MEM_WRITE | UC_HOOK_MEM_READ,
                self.mmio,
                begin=0x40000000,
                end=0x4005FFFF,
            )
        )

    def mmio(self, cpu, access, address, size, value, user):
        self.cycles += self.wait


def exercise(Board, rgb_first=False, level=50, save=True, wait=8, delay=4):
    b, settings = new(Board, 1 if rgb_first else 2, 2, 2, True)
    settings[6:11] = bytes([int(bool(level)), 255, 128, 0, level])
    b.cmd(2, settings)
    for _ in range(3):
        b.frame()
    if rgb_first:
        settings[0] = 2
        b.cmd(2, settings)
    if save:
        b.cmd(3)
        assert b.ops
        cold = Board(127, bytes(b.u.mem_read(0x9C00, 1024)))
        cold.start()
        cold.frame()
        assert cold.cmd(1) == settings and cold.get(T + 4) == 706
    else:
        assert not b.ops
    b.setup(33, 9, 512, n=1, data=b"\x06")  # Caps + Scroll
    samples = []
    for attempt in range(3):
        b.put(T + 12, 0)
        for _ in range(3 if not attempt or b.get(b.sy["missed"]) else 0):
            b.call(b.sy["light_sof"])
            b.frame()
        assert b.get(b.sy["col"]) == 0
        b.put(b.sy["age"], 1)
        b.put(b.sy["period"], 706)
        b.put(b.sy["next_period"], 694)
        b.put(T + 4, 706)
        clock = BusClock(b, wait)
        b.call(b.sy["light_sof"])
        for i in range(34):
            clock.base = i * 1388
            t = clock.slot(delay=delay)
            samples.append((i, clock.cnt[0], clock.cnt[-1], t))
            if b.get(b.sy["missed"]) > attempt:
                break
            assert b.get(T + 4) == 694 and t < 1388, (i, t, clock.cnt)
            if i % 17 == 16:
                b.poll()
        clock.unhook()

    _, timing, incident = readings(b)
    assert b.cmd(1) == settings
    return b.stats, timing, incident, samples


def run(Board):
    n, worst = 0, 0
    for level in (50, 100, 75, 25, 0):
        for first in (False, True):
            for save in (True, False):
                stats, timing, incident, samples = exercise(Board, first, level, save)
                assert stats[1] == 0 and stats[2] & 4 and not timing[-1], (
                    "requested=2000",
                    "actual flags",
                    stats[2],
                    "timing",
                    timing,
                    "first",
                    incident,
                    "RGB first",
                    first,
                    "brightness",
                    level,
                    "save",
                    save,
                )
                worst = max(worst, max(v[2] for v in samples))
                n += 1
    print(
        "PASS",
        n,
        "profile paths: both RGB/2k orders, levels 0..100, apply/save + restart; model2 +8 MMIO +4 IRQ, P706->694. Peak setup",
        worst,
        "of 534 ticks",
    )


def verify_protection(Board):
    """Force the old timer observations, independent of instruction weights."""
    from unicorn import UC_HOOK_MEM_READ

    b, settings = new(Board, 2, 2, 2, True)
    settings[6:11] = bytes((1, 255, 128, 0, 100))
    b.cmd(2, settings)
    b.cmd(3)
    for index in range(3):
        b.put(T + 12, 0)
        b.frame()
        assert b.get(b.sy["col"]) == 0
        b.put(b.sy["period"], 706)
        b.put(b.sy["age"], 1)
        b.put(b.sy["next_period"], 694)
        b.put(T + 4, 706)
        # start, phase_boundary guard, setup; the old incident recorded 80 and 544.
        observed = [80, 270, 544]

        def inject(cpu, access, address, size, value, user, observed=observed):
            b.put(address, observed.pop(0))

        h = b.u.hook_add(UC_HOOK_MEM_READ, inject, begin=T + 12, end=T + 12)
        b.pending = 1
        b.call(b.irq)
        b.u.hook_del(h)
        assert not observed and b.get(b.sy["missed"]) == index + 1
        b.put(T + 12, 0)
        assert b.get(T + 4) == (1412 if index == 2 else 694)
    _, timing, first = readings(b)
    assert first[1:4] == (694, 80, 544) and first[6:8] == (8, 0), first
    assert timing[:4] == (0, 0, 3, 0) and timing[-1] == 8, timing
    assert not b.stats[2] & 4 and b.cmd(1) == settings
    b.cmd(2, settings)
    b.cmd(3)
    assert b.get(T + 4) == 1412
    print(
        "PASS forced P694 start80 setup544: 3 late column-0 faults, active 1k latched, saved request 2k"
    )
