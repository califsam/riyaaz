# Riyaz

An Android practice companion for Indian classical music. It has a C++ audio engine built on Oboe/AAudio, a Tanpura drone, a Tabla sequencer and raga-aware microtuning.

## Roadmap

| Phase | Scope | Status |
|---|---|---|
| 1 | Audio engine: Oboe stream, mixer, click-free parameters, JNI bridge, test bench UI | **Done** |
| 2 | Sample-based tanpura: recorded single-string plucks, sample-accurate scheduler, retuning by playback rate | **Engine done, needs real recordings** |
| 2b | Two tanpuras (own first string, level, pan, pattern, cycle), 5/6-beat patterns, Re/Ga/Dha first strings | **Done** |
| Web | Browser preview: tanpuras, tabla + 6 taals, 20 ragas, user recordings | **Done** |
| 3 | Synthesized tabla + loop sequencer (theka), raga scale engine (shruti offsets) | Next |
| 4 | Three tabs (Studio / Ragas / Settings) and a persistent playback bar wired to C++ | |

## Web preview (validate before Android)

`web/` is a browser version of the same musical logic, for checking sound and behaviour before it goes into the app:

- two tanpuras with every control the app has
- a tabla with six taals and a taal circle
- 20 ragas in just intonation, with aroha and avaroha playback
- a button to load your own single-string recordings (`role_Hz.wav`)

```
node web/test/core.test.js     # 42 checks: tuning, ragas, taals, timing, pluck and dayan pitch
python3 web/build.py           # inlines src/core.js into dist/riyaz.html (one self-contained page)
```
`web/src/core.js` mirrors the C++ core (tanpura ratios, gap timing, pluck model, tabla stroke table, taals). Ragas currently live only here. They move into the C++ raga engine when Android Phase 3 resumes.

## Layout

```
app/src/main/cpp/
  core/      platform-independent DSP (compiles anywhere, tested on desktop)
    AudioSource.h    interface every sound generator implements
    SmoothedValue.h  lock-free UI→audio parameter with click-free ramps
    Pitch.h          Sa + cents → Hz (all pitch is "Sa + cents")
    SineSource.h     Phase 1 test tone
    WavFile.h        WAV decoder (16/24/32-bit PCM, float)
    SampleBank.h     recorded plucks by role (Pa/Ma/Ni/Sa/low Sa) and recorded pitch
    TanpuraSampler.h sample-accurate Pa-Sa-Sa-low Sa scheduler, Hermite retuning, string damping
    Biquad.h         filters (for later effects)
    Mixer.h          sums sources, master gain, soft limiter
  engine/    Oboe stream ownership, device-change recovery
  jni/       Kotlin ↔ C++ bridge
app/src/main/java/com/riyaz/app/
  NativeAudio.kt     external fun declarations
  TanpuraSamples.kt  loads assets/tanpura/<role>_<Hz>.wav into the engine
  MainActivity.kt    test bench (Sa, fine tune, tanpura on/off, first string, cycle, humanize, stream stats)
desktop/
  render_test.cpp    runs the same core in 192-frame bursts and writes a WAV
  verify.py          checks pitch accuracy, clicks, clipping
```

## Design decisions

**Tanpura = individual recorded plucks, not a loop.** Each string is a separate recording, triggered Pa – Sa – Sa – low Sa by a sample-accurate scheduler. Tempo is only the gap between triggers, so it never affects pitch. Pitch is each pluck's playback rate (target Hz ÷ recorded Hz), so any Sa works. Recording each role at two or three pitches keeps the retuning small, which keeps it natural. Patterns are 5-beat (Pa Sa Sa sa + one rest beat) or 6-beat (two rest beats). Two tanpuras run independently: by default Pa on the left and Ni on the right, the second starting half a cycle later. Re-plucking a string damps its previous ring, the two middle Sa strings are 1.2 cents apart, and humanize adds small timing and strength variation.

**No phase vocoder.** Plucks are retuned by resampling, which changes each pluck's length a little but not the rhythm, because the scheduler owns the timing. The tabla will be synthesized, so its pitch is just a parameter.

## Tanpura samples

Put WAVs in `app/src/main/assets/tanpura/`, named `<role>_<recordedHz>[_<variant>].wav` (role = `pa`, `ma`, `ni`, `sa`, `lowsa`, `re`, `ga`, `dha`). Each file is one pluck of one string with the others damped. Start at the attack and let it ring out for 6 to 10 s. Use .wav or .flac on Android, because .caf is Apple-only. Check the license of any recording you ship.

`desktop/tools/make_placeholder_plucks.py [SaHz] [outdir] [softness 0-1, default 0.6]` writes synthetic stand-in plucks, modeled on measurements of a reference tanpura:

- sliding jawari notches (a moving bridge contact point)
- sustained buzz with most energy between 300 Hz and 3 kHz
- soft finger attacks with the highs blooming in afterward
- slow per-harmonic shimmer
- pitch settling just after the pluck

Measured against that reference, each frequency band is within about 4 dB and the pluck loudness jump is 1.5 dB against its 1.2 dB. Real recordings will still sound better.

## Real-time rules (audio thread)

`render()` must never lock, allocate, log or touch files. The UI talks to the engine only through atomics (`SmoothedValue`). Sources are registered once, before the stream starts.

## Run

**Android:** open the folder in Android Studio (Ladybug or newer) with NDK and CMake 3.22.1 installed, then run on a device. The test bench shows the audio API (it should say AAudio), the sample rate, the burst size, the buffer latency and the xrun count.

**Desktop check of the core:**
```
cd desktop
g++ -std=c++17 -O2 -ffast-math -o render_test render_test.cpp
./render_test && python3 verify.py
```

Tanpura sampler check:
```
python3 tools/make_placeholder_plucks.py
g++ -std=c++17 -O2 -ffast-math -o sampler_test sampler_test.cpp && ./sampler_test && python3 verify_sampler.py
```
Plucks land on exact sample positions (38400/38400/38400/76800 at a 4 s cycle), and a tempo change to 2.5 s takes effect on the next pluck. A 138.59 Hz recording plays at exactly 165.000 Hz for Pa at Sa = A3, and the pitch is the same at both tempos. CPU is about 7 µs per 4 ms burst on desktop.

Phase 1 results: Sa came out at 261.63 Hz (0.00 cents error) and +100 cents at 277.19 Hz (0.00 cents error). No clicks on start, glide or stop, and no clipping. Average CPU is 0.07% of the 4 ms burst budget on desktop.
