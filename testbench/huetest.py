import meas, bench, numpy as np, time, colorsys, sys, json
COLS = [(255,0,0),(255,128,0),(255,255,0),(128,255,0),(0,255,0),(0,255,128),(0,255,255),(0,128,255),
        (0,0,255),(128,0,255),(255,0,255),(255,0,128),(255,160,160),(160,255,160),(160,160,255),
        (255,200,120),(255,255,255),(200,200,255)]
def hs(c):
    h, s, v = colorsys.rgb_to_hsv(*(np.asarray(c, float) / 255)); return h * 360, s
m = meas.Meter(); res = []; crops = []
for c in COLS:
    m.led.cmd(f"C {c[0]} {c[1]} {c[2]} 255"); time.sleep(6)
    f = m.cam.grab(skip=0, avg=10)
    v = np.array([f[k].mean(0) for k in meas.MASKS])[1:3].mean(0)
    th, ts = hs(c); mh, ms = hs(v)
    dh = (mh - th + 180) % 360 - 180 if ts > 0 else 0
    res.append(dict(c=c, cam=v.round(1).tolist(), th=round(th), mh=round(mh), dh=round(dh), ts=round(ts, 2), ms=round(ms, 2)))
    print(res[-1], flush=True)
    crops.append(f[40:360:2, 140:460:2])
m.close()
json.dump(res, open(sys.argv[1] + ".json", "w"))
rows = [np.concatenate(crops[i:i+6], 1) for i in range(0, len(crops), 6)]
bench.save_png(np.concatenate(rows, 0)[::2, ::2], sys.argv[1] + ".png")
