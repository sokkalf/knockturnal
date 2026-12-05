import bench, time, numpy as np, sys
cam = bench.Cam(); led = bench.Led()
duties = np.unique(np.round(np.geomspace(6, 200, 14)).astype(int))
out = {}
for ch, name in enumerate("RGBW"):
    fr = []
    for d in duties:
        v = [d] * 3 if name == "W" else [d if i == ch else 0 for i in range(3)]
        led.cmd("L %d %d %d" % tuple(v)); time.sleep(4); fr.append(cam.grab(skip=0, avg=8)[::2, ::2].astype(np.float32))
    # repeat the first point to detect AE drift
    v = [duties[0]] * 3 if name == "W" else [duties[0] if i == ch else 0 for i in range(3)]
    led.cmd("L %d %d %d" % tuple(v)); time.sleep(4); rep = cam.grab(skip=0, avg=8)[::2, ::2]
    print(name, "repeat diff", float(np.abs(rep - fr[0]).mean()), flush=True)
    out[name] = np.array(fr)
led.cmd("L 0 0 0"); cam.close()
np.savez_compressed(sys.argv[1], duties=duties, **out)
