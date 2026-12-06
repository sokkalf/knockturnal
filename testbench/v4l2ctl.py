#!/usr/bin/env python3
"""Minimal V4L2 control lister/setter (no v4l2-ctl available)."""
import fcntl, struct, sys, os, ctypes

def _IOWR(t, nr, size): return (3 << 30) | (size << 16) | (ord(t) << 8) | nr
class queryctrl(ctypes.Structure):
    _fields_ = [("id", ctypes.c_uint32), ("type", ctypes.c_uint32), ("name", ctypes.c_char*32),
                ("minimum", ctypes.c_int32), ("maximum", ctypes.c_int32), ("step", ctypes.c_int32),
                ("default", ctypes.c_int32), ("flags", ctypes.c_uint32), ("reserved", ctypes.c_uint32*2)]
class control(ctypes.Structure):
    _fields_ = [("id", ctypes.c_uint32), ("value", ctypes.c_int32)]
VIDIOC_QUERYCTRL = _IOWR('V', 36, ctypes.sizeof(queryctrl))
VIDIOC_G_CTRL = _IOWR('V', 27, ctypes.sizeof(control))
VIDIOC_S_CTRL = _IOWR('V', 28, ctypes.sizeof(control))
NEXT = 0x80000000

def list_ctrls(fd):
    q = queryctrl(); q.id = NEXT; out = {}
    while True:
        try: fcntl.ioctl(fd, VIDIOC_QUERYCTRL, q)
        except OSError: break
        if not (q.flags & 1) and q.type != 6:
            c = control(q.id, 0)
            try: fcntl.ioctl(fd, VIDIOC_G_CTRL, c); v = c.value
            except OSError: v = None
            name = q.name.decode().lower().replace(' ', '_').replace(',', '').replace('(', '').replace(')', '')
            out[name] = dict(id=q.id, min=q.minimum, max=q.maximum, default=q.default, value=v, flags=q.flags)
        q.id |= NEXT
    return out

def set_ctrl(fd, cid, v): fcntl.ioctl(fd, VIDIOC_S_CTRL, control(cid, v))

if __name__ == "__main__":
    dev = "/dev/video0"; fd = os.open(dev, os.O_RDWR)
    ctrls = list_ctrls(fd)
    for a in sys.argv[1:]:
        k, v = a.split("="); set_ctrl(fd, ctrls[k]["id"], int(v))
    for k, c in list_ctrls(fd).items():
        print(f"{k:40s} val={c['value']} [{c['min']}..{c['max']}] def={c['default']} flags={c['flags']:#x}")
