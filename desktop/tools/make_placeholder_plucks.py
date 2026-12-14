"""Writes PLACEHOLDER single-string plucks (Karplus-Strong + jawari-style buzz) so the
sampler can be built and tested before real tanpura recordings exist.
They are not meant to sound realistic. Replace them with recorded plucks.
Recorded as if Sa = C#3 (138.59 Hz), 44.1 kHz stereo 16-bit, like typical field recordings."""
import numpy as np, wave, sys
SR, SA, SEC = 44100, 138.59, 7.0
roles = {"pa": 0.75, "ma": 2/3, "ni": 15/16, "sa": 1.0, "lowsa": 0.5}

def pluck(f, seed):
    rng = np.random.default_rng(seed)
    N = SR / f; n = int(N); frac = N - n
    buf = np.zeros(n + 2)
    apex = int(0.125 * n)
    shape = np.concatenate([np.linspace(0, 1, apex, endpoint=False), np.linspace(1, 0, n - apex)])
    buf[:n] = shape * 0.6 + 0.02 * rng.standard_normal(n)
    out = np.zeros(int(SEC * SR)); g = 10 ** (-3 / (10 * f)); prev = 0.0
    line = list(buf[:n]); idx = 0
    for i in range(len(out)):
        a = line[idx]; b = line[(idx + 1) % n]
        y = g * (0.82 * ((1 - frac) * a + frac * b) + 0.18 * prev)
        y += 0.002 * max(0.0, y) ** 2 * np.sign(y)  # tiny nonlinearity
        prev = (1 - frac) * a + frac * b
        line[idx] = y; idx = (idx + 1) % n; out[i] = y
    pre = np.zeros(int(0.03 * SR))                   # 30 ms lead-in like a real take
    x = np.concatenate([pre, out]); x /= np.abs(x).max() * 1.4
    return x

for name, r in roles.items():
    x = pluck(SA * r, hash(name) & 0xffff)
    st = np.stack([x, 0.97 * x], 1)
    with wave.open(f"placeholder_samples/{name}_138.59.wav", "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((st * 32767).astype(np.int16).tobytes())
    print("wrote", name)
