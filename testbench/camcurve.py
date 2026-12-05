"""Debevec-Malik camera response recovery, using PWM duty as known exposure."""
import numpy as np, sys
z = np.load(sys.argv[1]); d = z["duties"]
tgt = np.round(d * 4080 / 65536)
use = [i for i, t in enumerate(tgt) if 1 <= t <= 4 and (i == 0 or tgt[i - 1] != t)]
print("levels used", tgt[use])
lnt = np.log(tgt[use])
w = lambda zv: np.minimum(zv - 0, 255 - zv) + 1
rng = np.random.default_rng(0)
curves = {}
for c in range(3):
    F = z["W"][use][..., c].reshape(len(use), -1)
    # choose pixels spread over values of the brightest level
    top = F[-1]; cand = np.where((top > 4) & (top < 250))[0]
    order = cand[np.argsort(top[cand])]; px = order[np.linspace(0, len(order) - 1, 250).astype(int)]
    Z = np.round(F[:, px].T).astype(int)          # N x P
    N, P = Z.shape; n = 256; lam = 60
    A = np.zeros((N * P + n + 1, n + N)); b = np.zeros(A.shape[0]); k = 0
    for i in range(N):
        for j in range(P):
            wij = w(Z[i, j]); A[k, Z[i, j]] = wij; A[k, n + i] = -wij; b[k] = wij * lnt[j]; k += 1
    A[k, 128] = 1; k += 1                          # fix g(128) = 0
    for zv in range(1, n - 1):
        A[k, zv - 1:zv + 2] = lam * w(zv) * np.array([1, -2, 1]); k += 1
    x = np.linalg.lstsq(A, b, rcond=None)[0]; g = x[:n]
    curves[c] = g
    # effective gamma: slope of ln(lin) vs ln(value) in midtones
    zz = np.arange(30, 220); gam = np.polyfit(np.log(zz), g[zz], 1)[0]
    print("ch", "RGB"[c], "effective gamma (30..220): %.2f" % gam,
          " g(z)-g(128) at z=16,32,64,96,192,240:", np.round(g[[16, 32, 64, 96, 192, 240]], 2))
np.save(sys.argv[2], np.array([curves[0], curves[1], curves[2]]))
