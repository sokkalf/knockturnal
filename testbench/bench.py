"""Test-bench helper: drive the LED over serial, grab frames from the camera."""
import subprocess, threading, time, os, sys
import numpy as np, serial
sys.path.insert(0, os.path.dirname(__file__))
import v4l2ctl

W, H = 640, 480
FULL = 65535

class Cam:
    def __init__(self, dev="/dev/video0"):
        self.p = subprocess.Popen(["ffmpeg", "-hide_banner", "-loglevel", "error", "-f", "v4l2",
            "-input_format", "yuyv422", "-video_size", f"{W}x{H}", "-i", dev,
            "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE)
        self.lock = threading.Condition(); self.frame = None; self.n = 0
        threading.Thread(target=self._run, daemon=True).start()
    def _run(self):
        sz = W * H * 3
        while True:
            b = self.p.stdout.read(sz)
            if len(b) < sz: break
            with self.lock:
                self.frame = np.frombuffer(b, np.uint8).reshape(H, W, 3); self.n += 1; self.lock.notify_all()
    def grab(self, skip=6, avg=4):
        """Skip `skip` new frames (settling), then average `avg` frames (float)."""
        with self.lock:
            start = self.n
            self.lock.wait_for(lambda: self.n >= start + skip)
            acc = []
            for _ in range(avg):
                k = self.n; self.lock.wait_for(lambda: self.n > k); acc.append(self.frame.astype(np.float32))
        return np.mean(acc, axis=0)
    def close(self): self.p.kill()

def cam_ctrl(**kw):
    fd = os.open("/dev/video0", os.O_RDWR)
    c = v4l2ctl.list_ctrls(fd)
    for k, v in kw.items(): v4l2ctl.set_ctrl(fd, c[k]["id"], int(v))
    os.close(fd)

class Led:
    def __init__(self, port="/dev/ttyUSB0"):
        self.s = serial.Serial(port, 115200, timeout=2)
        time.sleep(2.0); self.s.reset_input_buffer()   # Uno resets on open
    def raw(self, r, g, b):
        self.s.write(f"{int(r)} {int(g)} {int(b)}\n".encode())
        resp = self.s.readline().strip()
        assert resp == b"ok", resp
    def cmd(self, line):
        self.s.write((line + "\n").encode()); return self.s.readline().decode().strip()

def save_png(img, path):
    img = np.clip(img, 0, 255).astype(np.uint8)
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24",
                    "-video_size", f"{img.shape[1]}x{img.shape[0]}", "-i", "-", path], input=img.tobytes(), check=True)
