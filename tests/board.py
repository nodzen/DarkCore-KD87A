"""Run the linked image with scripted timer, USB SRAM and host events. No HID."""

from pathlib import Path
from struct import pack, unpack_from

from elftools.elf.elffile import ELFFile
from unicorn import (
    UC_ARCH_ARM,
    UC_HOOK_MEM_READ,
    UC_HOOK_MEM_WRITE,
    UC_MODE_MCLASS,
    UC_MODE_THUMB,
    Uc,
)
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP

if not __debug__:
    raise RuntimeError("requires assertions")
folder = Path(__file__).resolve().parents[1] / "build"
dn = b"DN\x10"
pins = [28, 29, 46, 48, 49, 50, 81, 80, 2, 63, 82, 83, 84, 85, 86, 16, 17]
usb = 0x400C0000
ep = usb + 0x500
buf = usb + 0x100
tmr = 0x40051008
tick = 0xE000E018


def crc(p):
    x = 0
    for b in p[:31]:
        x ^= b
        for _ in range(8):
            x = ((x << 1) ^ (7 if x & 128 else 0)) & 255
    return x


def reports(text):
    keys = bytearray(21)
    media = bytes(3)
    for part in text.split(","):
        if part.startswith("2:"):
            v = bytes.fromhex(part[2:])
            keys[0] = v[0]
            for code in filter(None, v[2:]):
                keys[1 + code // 8] |= 1 << (code % 8)
        elif part.startswith("3:02"):
            media = bytes.fromhex(part[4:])
    return keys, media


class Board:
    def put(self, a, v):
        self.u.mem_write(a, pack("<I", v))

    def get(self, a):
        return unpack_from("<I", self.u.mem_read(a, 4))[0]

    def __init__(
        self,
        polarity,
        saved=None,
        debug=False,
        pdid=0xF25210,
        identity=True,
        esc=False,
        damage=False,
    ):
        self.idle = polarity
        self.ice = debug
        self.ops = []
        self.fail = None
        self.corrupt = False
        self.ready = {}
        self.pending = 0
        self.expire = False
        self.cycle = 124
        self.calls = 0
        self.pinlog = []
        self.frames = 0
        self.pwm_starts = 0
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_MCLASS | UC_MODE_THUMB)
        for a, n in [
            (0, 65536),
            (0x20000000, 12288),
            (0x40000000, 65536),
            (0x40051000, 4096),
            (usb, 4096),
            (0xE000E000, 4096),
        ]:
            u.mem_map(a, n)
        u.mem_map(0x40058000, 0x4000)
        self.put(0x40000000, pdid)
        self.put(0xE000EDF0, int(debug))
        u.mem_write(0x20000000, b"\xa5" * 12288)
        with (folder / "core.elf").open("rb") as f:
            elf = ELFFile(f)
            text = elf.get_section_by_name(".text")
            addr = text["sh_addr"]
            image = text.data()
            self.sy = {
                s.name: s["st_value"]
                for s in elf.get_section_by_name(".symtab").iter_symbols()
            }
            self.stack, reset = unpack_from("<II", image)
            self.irq = unpack_from("<I", image, 200)[0]
            assert reset == self.sy["reset"] and self.irq == self.sy["timer_irq"]
            assert addr == 0 and self.stack == 0x20002000
            package = (folder / "DarkCore-KD87A.bin").read_bytes()
            assert package[: len(image)] == image
            u.mem_write(0, package)
            if identity is True:
                identity = (folder / "fixture-id.bin").read_bytes()
            if identity:
                u.mem_write(0xDE00, identity)
            if damage:
                self.put(0x5FFC, 0)
            if saved:
                u.mem_write(0x9C00, saved)

        def write(cpu, access, a, n, v, _):
            if 0x40058000 <= a < 0x4005C000 and a % 4096 == 0x114:
                assert a == 0x40058114 and v == 1 and not self.pwm_starts
                for j in range(4):
                    base = 0x40058000 + j * 4096
                    assert self.get(base + 0x110) == (21 if j < 2 else 1)
                    assert self.get(base + 0xB8) == self.get(base + 0xD8) == 63
                self.pwm_starts += 1
            if a == tmr:
                self.pending &= ~v
            if 0x40004800 <= a < 0x40004A00:
                pin = (a - 0x40004800) // 4
                assert pin in pins + [51] and (not self.ice or pin not in [80, 81])
                if not v:
                    self.pinlog.append(pin)
            if 0x4000C000 <= a < 0x4000D000 and a != 0x4000C04C:
                assert a <= 0x4000C010
                if a == 0x4000C010:
                    assert v == 1 and self.get(a - 16) & 9 == 9
            if a < 65536:
                raise AssertionError("direct APROM store")
            if ep <= a < ep + 96:
                i = (a - ep) // 16
                if a % 16 == 4:
                    self.ready[i] = v
                if a % 16 == 12 and v & 1:
                    self.ready.pop(i, None)
            if buf <= a < ep:
                assert n == 1 and a < buf + 304

        def read(cpu, access, a, n, v, _):
            if a == 0x4000C010 and self.get(a) & 1:
                cmd = self.get(a - 4)
                addr = self.get(a - 12)
                data = self.get(a - 8)
                assert (
                    0x9C00 <= addr < 0xA000
                    or (0xDE00 <= addr < 0xDE40 or addr == 0xFE00)
                ) and addr % 4 == 0
                assert cmd in [0x22, 0x21]
                self.ops.append((cmd, addr))
                self.put(a, 0)
                self.put(a - 16, 9)
                if self.fail == len(self.ops):
                    self.put(a - 16, 73)
                elif cmd == 0x22:
                    assert addr % 512 == 0
                    cpu.mem_write(addr, b"\xff" * 512)
                else:
                    assert self.get(addr) == 0xFFFFFFFF
                    self.put(addr, data ^ self.corrupt)
            if a == 0x400048CC and not hasattr(self, "callsp"):
                self.put(
                    a,
                    int(bool(polarity)) ^ int((not esc) and self.get(0x40004874) == 0),
                )
            if a == tick:
                self.cycle = (self.cycle - 240) & 0xFFFFFF
                self.put(a, self.cycle)
            if a == tmr:
                if self.expire:
                    self.pending = 1
                self.put(a, self.pending)

        u.hook_add(UC_HOOK_MEM_WRITE, write, begin=0x40000000, end=0x400C0FFF)
        u.hook_add(UC_HOOK_MEM_WRITE, write, begin=0, end=0xFFFF)
        for a in (tmr, tick, 0x4000C010):
            u.hook_add(UC_HOOK_MEM_READ, read, begin=a, end=a)
        u.hook_add(UC_HOOK_MEM_READ, read, begin=0x400048CC, end=0x400048CC)
        self.put(0x40000118, 0x1BD)
        self.put(0x40000058, 0xEE)
        self.put(0x40000250, 16)
        u.reg_write(UC_ARM_REG_SP, self.stack)
        if pdid != 0xF25210:
            stop = self.sy["halt"] & ~1
            u.emu_start(reset, stop, count=1000)
            assert (
                u.reg_read(UC_ARM_REG_PC) == stop
                and not self.get(usb + 16)
                and not self.ops
            )
            assert self.get(0x40000058) == 0xEE and not self.get(0x40000204)
            return
        stop = self.sy["poll_once"] & ~1
        u.emu_start(reset, stop, count=250000)
        assert u.reg_read(UC_ARM_REG_PC) == stop and self.get(0xE000ED08) == addr
        self.pinlog.clear()
        if esc or damage or identity is None or self.get(self.sy["service_mode"]):
            assert not self.get(tmr - 8) and self.get(0x40000058) == 0xEE
            assert self.get(ep + 80) == 240 and self.get(self.sy["service_mode"])
            self.callsp = u.reg_read(UC_ARM_REG_SP)
            return
        assert self.get(0x40000058) == (0xEE if self.ice else 0)
        assert self.get(tmr - 8) == 0x68100001
        assert self.get(tmr - 4) in (706, 1412)
        assert self.get(0xE000E104) == 4 and self.get(usb + 0x10) == 0x7D0
        assert [self.get(ep + 16 * i) for i in range(6)] == [8, 72, 136, 168, 176, 208]
        assert [self.get(ep + 16 * i + 8) for i in range(6)] == [
            0x240,
            0x220,
            0x41,
            0x42,
            0x43,
            0x24,
        ]
        self.callsp = u.reg_read(UC_ARM_REG_SP)
        self.pending = 1
        self.call(self.irq)
        assert self.pinlog == [pins[0]]

    def call(self, fn):
        self.calls += 1
        self.u.reg_write(UC_ARM_REG_LR, 0xF001)
        # Full profile CRC and service core checks run only in the foreground.
        self.u.emu_start(fn, 0xF000, count=160000 if fn == self.sy["poll_once"] else 50000)
        assert (
            self.u.reg_read(UC_ARM_REG_PC) == 0xF000
            and self.u.reg_read(UC_ARM_REG_SP) == self.callsp
        )

    def poll(self, flags=0):
        self.put(usb + 4, flags)
        self.call(self.sy["poll_once"])
        assert self.get(usb + 4) in (flags, flags & ~2)

    def bus(self, state):
        self.put(usb + 16, 0x7D0 | state)
        self.poll(1)
        self.put(usb + 16, 0x7D0)

    def packet(self, i):
        n = self.ready.pop(i)
        assert n <= [64, 64, 32, 8, 64, 64][i]
        data = bytes(self.u.mem_read(buf + self.get(ep + 16 * i), n))
        self.poll(2 | (1 << (16 + i)))
        return data

    def out(self, i, data):
        assert self.ready.pop(i) >= len(data)
        self.u.mem_write(buf + self.get(ep + 16 * i), data)
        self.put(ep + 16 * i + 4, len(data))
        self.poll(2 | (1 << (16 + i)))

    def setup(self, t, r, v=0, i=0, n=0, data=b"", stall=False):
        self.u.mem_write(buf, pack("<BBHHH", t, r, v, i, n))
        self.poll(0x80000002)
        if data:
            self.out(1, data)
        if stall:
            assert self.get(ep + 12) == self.get(ep + 28) == 2
            return
        if t & 128:
            result = b""
            while 0 in self.ready:
                result += self.packet(0)
            assert len(result) <= n
            self.out(1, b"")
            return result
        assert self.packet(0) == b""

    def check_name(self):
        assert self.setup(128, 6, 256, n=64)[14:17] == bytes([1, 2, 0])
        assert self.setup(128, 6, 0x300, n=255) == bytes([4, 3, 9, 4])
        for i, name in enumerate(["Dark Project", "Dark Project KD87A"], 1):
            desc = bytes([2 + 2 * len(name), 3]) + name.encode("utf-16le")
            for n in (2, 3, len(desc), 255):
                assert self.setup(128, 6, 0x300 + i, 0x409, n) == desc[:n]
        self.setup(128, 6, 0x3EE, n=255, stall=True)
        self.setup(128, 6, 0x303, n=255, stall=True)

    def start(self):
        self.bus(1)
        assert self.get(usb + 8) == 0
        assert self.get(0x40000204) & 0x2F000000 == 0x2F000000
        assert self.get(usb) & 16
        for err in (2, 4, 6):
            self.poll(16)
            assert self.get(0x400000F0) == 0xA0601
            self.put(0x40000118, 0xDEAD)
            self.put(0x400000F8, err)
            self.poll(16)
            assert self.get(0x40000118) == 0x1BD and not self.get(0x400000F0)
            assert self.get(0x40000100) == 0 and self.get(0x400000F8) == err
            self.put(0x400000F8, 0)
            self.poll()
            assert not self.get(0x400000F0)
        self.poll(16)
        assert self.get(0x400000F0) == 0xA0601
        self.check_name()
        assert self.setup(128, 6, 256, n=64)[7:12] == bytes.fromhex("4009120100")
        self.u.mem_write(buf, pack("<BBHHH", 0, 5, 9, 0, 0))
        self.poll(0x80000002)
        assert self.get(usb + 8) == 0
        self.packet(0)
        assert self.get(usb + 8) == 9
        cfg = self.setup(128, 6, 512, n=255)
        assert len(cfg) == 91 and cfg[4] == 3
        self.setup(0, 9, 1)
        for i in range(3):
            assert len(self.setup(129, 6, 0x2200, i, 255)) == cfg[25 + 25 * i]
        assert self.packet(2) == bytes(21) and self.packet(3) == bytes(3)
        self.setup(33, 9, 512, n=1, data=b"\x03")
        assert self.setup(161, 1, 512, n=1) == b"\x03"
        self.setup(2, 3, i=129)
        assert self.setup(130, 0, i=129, n=2) == b"\x01\0"
        self.setup(2, 1, i=129)
        assert self.setup(130, 0, i=129, n=2) == bytes(2)

    def frame(self, keys=(), drain=True):
        if not self.u.mem_read(self.sy["primed"], 1)[0]:
            self.pending = 1
            self.call(self.irq)
        self.pinlog.clear()
        self.frames += 1
        raw = [self.idle] * 17
        for c, b in keys:
            raw[c] ^= 1 << b
        for c, r in enumerate(raw):
            self.put(0x40004090, r >> 1)
            self.put(0x400048CC, r & 1)
            self.pending = 1
            self.call(self.irq)
        order = pins[1:] + pins[:1]
        assert self.pinlog == [p for p in order if not self.ice or p not in (80, 81)], (
            self.pinlog
        )
        if drain:
            self.poll()

    def cmd(self, op, s=b"", ok=True, error=0):
        p = bytearray(dn + bytes([op, 123, 0]) + s).ljust(32, b"\0")
        p[31] = crc(p)
        self.out(5, bytes(p))
        if not ok:
            assert 4 not in self.ready and 5 in self.ready
            return
        reply = self.packet(4)
        assert (
            reply[:3] == dn
            and reply[3] == op + 128
            and reply[4] == 123
            and crc(reply) == reply[31]
        )
        assert reply[5] == error and reply[27:30] == b"DC\x01"
        if op == 10:
            assert not any(reply[18:27])
        if op in (1, 2, 3):
            assert not any(reply[22:27])
            self.generation = unpack_from("<I", reply, 18)[0]
        self.scans = reply[30]
        if 5 <= op <= 9 or op >= 11:
            return reply[6:27]
        if op == 1:
            self.cmd(4)
        if op == 4:
            self.causes = reply[22]
            self.stats = unpack_from("<IIB", reply, 13)
            return reply[6:13] + bytes(9) + reply[22:23]
        return reply[6:18]
