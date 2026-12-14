# Riyaz

An Android practice companion for Indian classical music. It has a C++ audio engine built on Oboe/AAudio, a Tanpura drone, a Tabla sequencer and raga-aware microtuning.

## Roadmap

| Phase | Scope | Status |
|---|---|---|
| 1 | Audio engine: Oboe stream, mixer, click-free parameters, JNI bridge, test bench UI | **Done** |
| 2 | DSP: phase-vocoder pitch shifting with cent-level control and no tempo change | Next |
| 3 | Tanpura drone, Tabla loop sequencer, raga scale engine (shruti offsets) | |
| 4 | Three tabs (Studio / Ragas / Settings) and a persistent playback bar wired to C++ | |

## Layout

```
app/src/main/cpp/
  core/      platform-independent DSP (compiles anywhere, tested on desktop)
    AudioSource.h    interface every sound generator implements
    SmoothedValue.h  lock-free UI→audio parameter with click-free ramps
    Pitch.h          Sa + cents → Hz (all pitch is "Sa + cents")
    SineSource.h     Phase 1 test tone
    Mixer.h          sums sources, master gain, soft limiter
  engine/    Oboe stream ownership, device-change recovery
  jni/       Kotlin ↔ C++ bridge
app/src/main/java/com/riyaz/app/
  NativeAudio.kt     external fun declarations
  MainActivity.kt    Phase 1 test bench (start/stop, Sa choice, ±100 cent slider, stream stats)
desktop/
  render_test.cpp    runs the same core in 192-frame bursts and writes a WAV
  verify.py          checks pitch accuracy, clicks, clipping
```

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

Phase 1 results: Sa came out at 261.63 Hz (0.00 cents error) and +100 cents at 277.19 Hz (0.00 cents error). No clicks on start, glide or stop, and no clipping. Average CPU is 0.07% of the 4 ms burst budget on desktop.
