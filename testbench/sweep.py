import bench, time, numpy as np, sys
cam = bench.Cam(); led = bench.Led()
duties = np.unique(np.round(np.geomspace(32, 65535, 23)).astype(int))
out = {}
for ch, name in enumerate("RGBW"):
    frames = []
    for d in [0] + list(duties):
        v = [d, d, d] if name == "W" else [d if i == ch else 0 for i in range(3)]
        led.raw(*v); time.sleep(2.2); frames.append(cam.grab(skip=2, avg=3)[::4, ::4].astype(np.float16))
        print(name, d, frames[-1].reshape(-1, 3).astype(np.float32).mean(0).round(1), flush=True)
    out[name] = np.array(frames)
led.raw(0, 0, 0); cam.close()
np.savez_compressed(sys.argv[1], duties=np.concatenate([[0], duties]), **out)
