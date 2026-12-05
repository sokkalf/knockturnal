#!/usr/bin/env python3
"""Control the Knockturnal ATtiny85 RGB LED over I2C (run on the Pi).

  knockturnal.py colour ff8000 -b 200
  knockturnal.py pulse 0000ff --period 3 --min 0
  knockturnal.py blink ff0000 --period 0.5
  knockturnal.py off
  knockturnal.py info
  knockturnal.py wb 1.0 0.88 0.69

Needs smbus2 (pip install smbus2) or python3-smbus.
"""
import argparse, sys

ADDR = 0x23
REG_MODE, REG_WB, REG_VERSION = 0x00, 0x08, 0x0E
MODES = {"colour": 0, "pulse": 1, "blink": 2}


def parse_colour(s):
    s = s.lstrip("#")
    if len(s) != 6:
        raise argparse.ArgumentTypeError("colour must be RRGGBB hex")
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


class Bus:
    def __init__(self, bus, addr, dry_run):
        self.addr, self.dry = addr, dry_run
        if not dry_run:
            try:
                from smbus2 import SMBus
            except ImportError:
                from smbus import SMBus
            self.bus = SMBus(bus)

    def write(self, reg, data):
        if self.dry:
            print(f"write 0x{self.addr:02x} reg 0x{reg:02x}: " + " ".join(f"{b:02x}" for b in data))
        else:
            self.bus.write_i2c_block_data(self.addr, reg, list(data))

    def read(self, reg, n):
        if self.dry:
            print(f"read 0x{self.addr:02x} reg 0x{reg:02x} x{n}")
            return [0] * n
        return self.bus.read_i2c_block_data(self.addr, reg, n)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bus", type=int, default=1, help="I2C bus number (default 1)")
    ap.add_argument("--addr", type=lambda x: int(x, 0), default=ADDR)
    ap.add_argument("--dry-run", action="store_true", help="print the bytes instead of sending")
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in MODES:
        p = sub.add_parser(name)
        p.add_argument("rgb", type=parse_colour, help="sRGB colour, RRGGBB")
        p.add_argument("-b", "--brightness", type=int, default=255, help="perceptual 0..255")
        p.add_argument("--min", type=int, default=0, help="trough brightness for pulse/blink")
        p.add_argument("--period", type=float, default=3.0 if name == "pulse" else 1.0, help="seconds")
    sub.add_parser("off")
    sub.add_parser("info")
    p = sub.add_parser("wb", help="set white-balance gains (RAM only, lost on reset)")
    p.add_argument("gains", type=float, nargs=3)
    a = ap.parse_args()

    bus = Bus(a.bus, a.addr, a.dry_run)
    if a.cmd in MODES:
        period = max(1, min(65535, round(a.period * 100)))
        r, g, b = a.rgb
        bus.write(REG_MODE, [MODES[a.cmd], r, g, b, a.brightness & 0xFF, a.min & 0xFF,
                             period & 0xFF, period >> 8])
    elif a.cmd == "off":
        bus.write(REG_MODE, [0, 0, 0, 0, 0])
    elif a.cmd == "wb":
        data = []
        for gain in a.gains:
            q = max(0, min(65535, round(gain * 65535)))
            data += [q & 0xFF, q >> 8]
        bus.write(REG_WB, data)
    elif a.cmd == "info":
        version, ident = bus.read(REG_VERSION, 2)
        regs = bus.read(0x00, 16)
        print(f"id 0x{ident:02x} ({'ok' if ident == 0x4B else 'unexpected'}), firmware v{version}")
        print("registers:", " ".join(f"{b:02x}" for b in regs))


if __name__ == "__main__":
    sys.exit(main())
