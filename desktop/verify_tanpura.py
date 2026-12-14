"""Checks the tanpura render: string pitches, +30 cent retune, clicks, clipping, fade-out.
Also saves a spectrogram showing the jawari harmonic bloom."""
import sys, wave, numpy as np

w = wave.open("tanpura_test.wav"); sr = w.getframerate()
st = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, 2) / 32767.0
x = st.mean(axis=1)
SA = 138.59
cents = lambda f, e: 1200 * np.log2(f / e)

def peak_near(a, b, expect, win_cents=40):
    seg = x[int(a*sr):int(b*sr)] * np.hanning(int(b*sr) - int(a*sr))
    N = 1 << 21
    spec = np.abs(np.fft.rfft(seg, N)); freqs = np.arange(len(spec)) * sr / N
    lo, hi = expect * 2**(-win_cents/1200), expect * 2**(win_cents/1200)
    idx = np.where((freqs > lo) & (freqs < hi))[0]
    k = idx[np.argmax(spec[idx])]
    y0, y1, y2 = np.log(spec[k-1:k+2] + 1e-12)
    k = k + 0.5 * (y0 - y2) / (y0 - 2*y1 + y2)
    return k * sr / N

checks = []
# (label, ratio, harmonic to measure). Low Sa's fundamental and 2nd/3rd/4th harmonics coincide
# with other strings, so it is measured on its 5th harmonic, which no other string shares.
# Middle Sa is a pair detuned by 1.2 c (jodi), so it reads ~+0.6 c by design.
strings = [("mandra Pa (3/4)", 0.75, 1), ("kharaj Sa (1/2)", 0.5, 5), ("middle Sa", 1.0, 1)]
for label, ratio, h in strings:
    for (a, b, off, tag) in [(1.0, 9.8, 0, "before"), (10.5, 17.9, 30, "after +30c")]:
        e = SA * ratio * 2**(off/1200)
        f = peak_near(a, b, e * h) / h
        err = cents(f, e)
        checks.append((f"{label} {tag}", f"{f:7.2f} Hz  expect {e:7.2f}  err {err:+.2f} c", abs(err) < 2))

# Clicks: compare biggest sample-to-sample step against the music's own scale
d = np.abs(np.diff(st, axis=0)).max()
checks.append(("No clicks", f"max step {d:.4f}", d < 0.05))
peak = np.abs(st).max()
checks.append(("Headroom", f"peak {peak:.3f} (want 0.3-0.85)", 0.3 < peak < 0.85))
tail = np.abs(st[int(19.5*sr):]).max()
checks.append(("Fades out after off", f"last 0.5 s peak {tail:.5f}", tail < 0.05))

for n, d_, ok in checks: print(f"{'PASS' if ok else 'FAIL'}  {n:28s} {d_}")

# Spectrogram of one 4 s cycle to see the jawari bloom
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
seg = x[int(4*sr):int(8*sr)]
fig, ax = plt.subplots(figsize=(10, 4.5), dpi=130)
ax.specgram(seg, NFFT=4096, Fs=sr, noverlap=3584, cmap="magma", vmin=-110)
ax.set_ylim(0, 3000); ax.set_xlabel("seconds into cycle"); ax.set_ylabel("Hz")
for t, lab in [(0, "Pa"), (0.8, "Sa"), (1.6, "Sa"), (2.4, "low Sa")]:
    ax.axvline(t, color="w", lw=0.6, alpha=0.6); ax.text(t + 0.03, 2850, lab, color="w", fontsize=9)
ax.set_title("Riyaz tanpura, one pluck cycle (Sa = C#3, jawari 0.6)")
fig.tight_layout(); fig.savefig("tanpura_spectrogram.png")
sys.exit(0 if all(c[2] for c in checks) else 1)
