"""Verifies sampler_test output: exact trigger timing, tempo change, pitch at A3 at two tempos."""
import sys, wave, numpy as np
SR = 48000; checks = []

# 1. timing: plucks at 0, .2, .4, .6 of the cycle (cycle 4 s -> gaps 0.8,0.8,0.8,1.6 s)
on = np.loadtxt("timing.txt", dtype=int)
gaps = np.diff(on)
exp4 = np.array([0.8, 0.8, 0.8, 1.6]) * SR
first = gaps[:8]; want = np.tile(exp4, 2)[:8]
checks.append(("Pluck timing, cycle 4 s", f"gaps {list(first)} samples", np.all(first == want)))
late = gaps[-6:]
ok25 = set(late.tolist()) <= {int(0.5 * SR), int(1.0 * SR)}
checks.append(("Tempo change to 2.5 s", f"last gaps {list(late)} (expect 24000/48000)", ok25))

# 2. pitch: Pa string is the first pluck. At Sa = A3 it must be 165.00 Hz, whatever the tempo.
def load(p):
    w = wave.open(p); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32767
    return x.mean(1)
def pitch(x, a, b, expect, h=1):
    seg = x[int(a*SR):int(b*SR)] * np.hanning(int(b*SR) - int(a*SR)); N = 1 << 20
    sp = np.abs(np.fft.rfft(seg, N)); fr = np.arange(len(sp)) * SR / N
    idx = np.where((fr > expect*h*0.98) & (fr < expect*h*1.02))[0]; k = idx[np.argmax(sp[idx])]
    y0, y1, y2 = np.log(sp[k-1:k+2]); k += 0.5 * (y0 - y2) / (y0 - 2*y1 + y2)
    return k * SR / N / h
cents = lambda f, e: 1200 * np.log2(f / e)
for name, win in [("pitch_cycle4.wav", 0.75), ("pitch_cycle2_5.wav", 0.45)]:
    x = load(name)
    f = pitch(x, 0.15, win, 165.0)   # after the pluck's natural +6 c settle
    checks.append((f"Pa at A3, {name[6:-4]}", f"{f:.2f} Hz (expect 165.00, err {cents(f,165):+.2f} c)", abs(cents(f, 165)) < 3))
x = load("pitch_cycle4.wav")
# Low Sa, measured on its 5th harmonic (550 Hz), which no other string shares.
f = pitch(x, 2.6, 3.95, 110.0, h=5)
checks.append(("Low Sa at A3", f"{f:.2f} Hz (expect 110.00, err {cents(f,110):+.2f} c)", abs(cents(f, 110)) < 3))
x = load("tanpura_A3.wav"); peak = np.abs(x).max()
checks.append(("Headroom", f"peak {peak:.3f}", 0.2 < peak < 0.95))
for n, d, ok in checks: print(f"{'PASS' if ok else 'FAIL'}  {n:26s} {d}")
sys.exit(0 if all(c[2] for c in checks) else 1)
