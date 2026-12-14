"""Check the rendered WAV: correct pitches, no clicks, no clipping."""
import sys, wave, numpy as np
w = wave.open(sys.argv[1] if len(sys.argv) > 1 else "phase1_test.wav")
sr = w.getframerate()
x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, 2)[:, 0] / 32767.0

def pitch(a, b):
    seg = x[int(a*sr):int(b*sr)] * np.hanning(int(b*sr) - int(a*sr))
    spec = np.abs(np.fft.rfft(seg, 1 << 20)); k = np.argmax(spec)
    y0, y1, y2 = np.log(spec[k-1:k+2]); k += 0.5 * (y0 - y2) / (y0 - 2*y1 + y2)
    return k * sr / (1 << 20)

checks = []
f1, f2 = pitch(0.3, 1.4), pitch(1.7, 2.4)
exp1, exp2 = 261.63, 261.63 * 2 ** (100/1200)
cents = lambda f, e: 1200 * np.log2(f / e)
checks.append(("Sa pitch", f"{f1:.2f} Hz (expect {exp1:.2f}, err {cents(f1,exp1):+.2f} c)", abs(cents(f1,exp1)) < 1))
checks.append(("+100 cents pitch", f"{f2:.2f} Hz (expect {exp2:.2f}, err {cents(f2,exp2):+.2f} c)", abs(cents(f2,exp2)) < 1))
jump = np.max(np.abs(np.diff(x)))
max_ok = 2 * np.pi * 277.2 / sr * 0.5 * 1.05      # steepest legit slope of a 0.5-amp sine
checks.append(("No clicks", f"max sample jump {jump:.4f} (sine limit {max_ok:.4f})", jump <= max_ok))
checks.append(("Silent at start/end", f"first {abs(x[0]):.4f}, last 0.4 s peak {np.max(np.abs(x[int(2.6*sr):])):.5f}",
               abs(x[0]) < 1e-3 and np.max(np.abs(x[int(2.6*sr):])) < 1e-4))
checks.append(("No clipping", f"peak {np.max(np.abs(x)):.3f}", np.max(np.abs(x)) < 0.99))
for name, detail, ok in checks: print(f"{'PASS' if ok else 'FAIL'}  {name:20s} {detail}")
sys.exit(0 if all(c[2] for c in checks) else 1)
