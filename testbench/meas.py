import bench, time, numpy as np
Y, X = np.mgrid[0:480, 0:640]; R = np.hypot(X - 300, Y - 155)
RINGS = [(60, 90), (90, 130), (130, 200), (200, 300)]
MASKS = [(R >= a) & (R < b) for a, b in RINGS]
class Meter:
    def __init__(self):
        self.cam = bench.Cam(); self.led = bench.Led()
    def rings(self, r, g, b, settle=2.4):
        self.led.raw(r, g, b); time.sleep(settle)
        f = self.cam.grab(skip=2, avg=3)
        return np.array([f[m].mean(0) for m in MASKS])
    def mid(self, vals, lo=50, hi=210):
        """camera RGB from the rings whose max channel is in the usable midtone range"""
        ok = [(v.max() < hi) and (v.min() > 8) and (v.max() > lo) for v in vals]
        return vals[ok] if any(ok) else None
    def close(self): self.led.raw(0, 0, 0); self.cam.close()

def tint_of(v):
    """log(R/G), log(B/G) averaged over midtone rings 2 and 3"""
    c = np.log(v[1:3]).mean(0); return np.array([c[0] - c[1], c[2] - c[1]])

def slow(m, r, g, b, settle=6.0, n=12):
    m.led.raw(r, g, b); time.sleep(settle)
    f = m.cam.grab(skip=0, avg=n)
    return np.array([f[k].mean(0) for k in MASKS])
