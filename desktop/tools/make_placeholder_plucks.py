"""Writes PLACEHOLDER single-string tanpura plucks until real recordings are available.

Built from what a real tanpura's spectrum does (measured against a reference recording):
  * jawari: the string grazes the curved bridge, which acts like a pluck point that keeps
    moving. That puts comb-filter notches in the spectrum at f0/beta that slide downward
    over the first seconds, seen as dark bands drifting down around 2-4 kHz.
  * the buzz keeps the upper harmonics strong and sustained (most energy sits 300 Hz-3 kHz),
    instead of the dark, fast-fading highs of a guitar.
  * finger-pad plucks: soft attack, and the high harmonics bloom in over ~100 ms.
  * slow shimmer: every partial drifts in level a little, so the drone is never static.
  * the pitch starts a few cents sharp and settles (tension relaxes after the pluck).

Usage: python3 make_placeholder_plucks.py [SaHz=220] [outdir=placeholder_samples] [softness=0.6]
  softness 0 = bright, buzzy (matches the reference); 1 = mellow
"""
import sys, os, wave
import numpy as np

SR, SEC = 48000, 9.0
SA = float(sys.argv[1]) if len(sys.argv) > 1 else 220.0
OUT = sys.argv[2] if len(sys.argv) > 2 else "placeholder_samples"
SOFT = float(sys.argv[3]) if len(sys.argv) > 3 else 0.6
ROLES = {"pa": 0.75, "ma": 2 / 3, "ni": 15 / 16, "sa": 1.0, "lowsa": 0.5,
         "re": 9 / 16, "ga": 5 / 8, "dha": 5 / 6}


def tilt_db(f):
    """Spectral balance of tanpura + gourd: the buzz peaks around 0.8-2.5 kHz."""
    lf = np.log2(np.maximum(f, 20) / 1400.0)
    side = np.where(lf < 0, -1.6, -3.0)          # gentle toward the bass, steeper toward the top
    soft = -SOFT * 4.0 * np.clip(np.log2(np.maximum(f, 1) / 1500.0), 0, None)   # mellower highs
    return side * lf ** 2 - 6.0 * np.clip(np.log2(np.maximum(f, 1) / 6000.0), 0, None) + soft


def pluck(f0, seed):
    rng = np.random.default_rng(seed)
    t = np.arange(int(SEC * SR)) / SR
    K = int(11000 / f0)
    out = np.zeros_like(t)
    # moving contact point: notch frequency f0/beta slides from ~4.2 kHz down to ~1.8 kHz
    n_start, n_end = 4200.0, 1800.0
    notch = n_end + (n_start - n_end) * np.exp(-t / 1.1)
    beta = f0 / notch
    # pitch: +6 cents at the pluck, settling in 0.25 s
    f_inst = f0 * 2 ** ((6 * np.exp(-t / 0.25)) / 1200)
    phase0 = 2 * np.pi * np.cumsum(f_inst) / SR
    for k in range(1, K + 1):
        fk = f0 * k
        comb = (0.12 + 0.25 * SOFT) + np.abs(np.sin(np.pi * k * beta))           # sliding jawari notches
        bloom = 1 - np.exp(-t / ((0.012 + 0.0025 * min(k, 40)) * (1 + 1.5 * SOFT)))   # highs arrive later
        decay = np.exp(-t / (7.5 / (1 + 0.012 * k)))             # long sustain, highs a bit shorter
        # shimmer: two slow random wobbles per partial, about +/-1.5 dB
        r1, r2 = rng.uniform(0.3, 1.6, 2); p1, p2 = rng.uniform(0, 2 * np.pi, 2)
        shimmer = 10 ** ((1 - 0.4 * SOFT) * (0.9 * np.sin(2 * np.pi * r1 * t + p1) + 0.6 * np.sin(2 * np.pi * r2 * t + p2)) / 20)
        amp = 10 ** (tilt_db(fk) / 20) * comb * bloom * decay * shimmer
        out += amp * np.sin(k * phase0 + rng.uniform(0, 2 * np.pi))
    # finger contact: a soft low-passed thump, 30 ms
    n = int(0.03 * SR)
    thump = rng.standard_normal(n) * np.hanning(2 * n)[n:] * 0.15 * (1 - 0.6 * SOFT)
    thump = np.convolve(thump, np.ones(24) / 24, "same")
    out[:n] += thump * np.abs(out).max()
    fade = np.ones_like(t); m = int(0.5 * SR); fade[-m:] = np.linspace(1, 0, m)
    out *= fade
    return out / np.abs(out).max() * 0.7


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for name, r in ROLES.items():
        x = pluck(SA * r, abs(hash(name)) & 0xFFFF)
        lead = np.zeros(int(0.01 * SR))
        x = np.concatenate([lead, x])
        st = np.stack([x, 0.97 * x], 1)
        path = f"{OUT}/{name}_{SA * r:.2f}.wav"
        with wave.open(path, "wb") as w:
            w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
            w.writeframes((st * 32767).astype(np.int16).tobytes())
        print("wrote", path)
