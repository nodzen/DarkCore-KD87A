import struct

from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ

T = 0x40051000
SYSTICK = 0xE000E018


class Clock:
    """Sensitivity only. Instruction weights, emulated CNT samples and injected lateness."""

    def __init__(self, b, scale):
        self.b = b
        self.scale = scale
        self.md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
        self.cost = {}
        self.atomic = {}
        self.masked = None
        self.intervals = []
        self.cycles = 0
        self.cnt = []
        self.hooks = [b.u.hook_add(UC_HOOK_CODE, self.step)]
        for address in (T + 12, SYSTICK):
            self.hooks.append(
                b.u.hook_add(UC_HOOK_MEM_READ, self.read, begin=address, end=address)
            )
        b.u.ctl_flush_tb()

    def step(self, cpu, a, n, _):
        if a not in self.cost:
            ins = next(self.md.disasm(cpu.mem_read(a, n), a))
            op = ins.mnemonic
            if op in ("cpsid", "cpsie"):
                self.atomic[a] = op
            extra = 0
            if op.startswith(("ldr", "str")):
                extra = 1
            if op.startswith(("b", "cb")):
                extra = 2
            if op.startswith(("push", "pop", "stm", "ldm")):
                extra = 1 + ins.op_str.count(",")
            self.cost[a] = self.scale + extra
        self.cycles += self.cost[a]
        if a in self.atomic:
            if self.atomic[a] == "cpsid":
                self.masked = self.cycles
            else:
                self.intervals.append(self.cycles - self.masked)
                self.masked = None

    def read(self, cpu, access, address, n, v, _):
        if address == SYSTICK:
            self.b.put(address, (-self.cycles) & 0xFFFFFF)
        else:
            self.b.put(address, self.cycles // 2)
            self.cnt.append(self.cycles // 2)

    def slot(self, delay=0):
        self.cycles = 16 + delay
        self.cnt = []
        self.b.pending = 1
        self.b.call(self.b.irq)
        return self.cycles + 16

    def unhook(self):
        for hook in self.hooks:
            self.b.u.hook_del(hook)


def readings(b):
    b.cmd(4)
    health = struct.unpack("<5IB", b.cmd(5))
    timing = struct.unpack("<4IHHB", b.cmd(6))
    incident = struct.unpack("<I5H7B", b.cmd(7))
    assert health[0] == b.get(0x9800)
    assert health[-1] == timing[-1] == incident[-1]
    assert b.stats[1] == sum(timing[:4])
    return health, timing, incident


class WallClock(Clock):
    # Clock.slot() resets its local cycle counter (TMR2); the independent
    # watchdog must see continuous SysTick across IRQs and foreground polls.
    base = 0

    def __init__(self, b, scale):
        self.origin = b.cycle
        super().__init__(b, scale)

    def unhook(self):
        self.b.cycle = (self.origin - self.base - self.cycles) & 0xFFFFFF
        super().unhook()

    def read(self, cpu, access, address, n, v, _):
        if address == SYSTICK:
            self.b.put(address, (self.origin - self.base - self.cycles) & 0xFFFFFF)
        else:
            super().read(cpu, access, address, n, v, _)
