# Riyaz

An Android practice companion for Indian classical music. It has a C++ audio engine built on Oboe/AAudio, a Tanpura drone, a Tabla sequencer and raga-aware microtuning.

## Roadmap

| Phase | Scope | Status |
|---|---|---|
| 1 | Audio engine: Oboe stream, mixer, click-free parameters, JNI bridge, test bench UI | **Done** |
| 2 | Synthesized tanpura with exact pitch: additive strings, jawari, Pa/Ma/Ni/Sa first string, cycle speed | **Done** |
| 3 | Synthesized tabla + loop sequencer (theka), raga scale engine (shruti offsets) | Next |
| 4 | Three tabs (Studio / Ragas / Settings) and a persistent playback bar wired to C++ | |

## Layout

```
app/src/main/cpp/
  core/      platform-independent DSP (compiles anywhere, tested on desktop)
    AudioSource.h    interface every sound generator implements
    SmoothedValue.h  lock-free UI→audio parameter with click-free ramps
    Pitch.h          Sa + cents → Hz (all pitch is "Sa + cents")
    SineSource.h     Phase 1 test tone
    TanpuraSource.h  additive tanpura: 4 strings, just-intonation tuning, jawari bloom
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

## Design decision: no phase vocoder

Pitch shifting only applies to Riyaz's own instruments, and both are synthesized, so a change of Sa is a change of the frequencies they're generated at: exact, instant and cheap. A phase vocoder would only be needed for recorded audio, which Riyaz doesn't play.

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

Tanpura check (`g++ -std=c++17 -O2 -ffast-math -o tanpura_test tanpura_test.cpp && ./tanpura_test && python3 verify_tanpura.py`): every string is within ±1.2 cents of just intonation, before and after a +30 cent retune. There are no clicks, the peak is 0.47 and it fades out cleanly. It uses 4.4% of the burst budget on desktop with up to 9 overlapping plucks.

Phase 1 results: Sa came out at 261.63 Hz (0.00 cents error) and +100 cents at 277.19 Hz (0.00 cents error). No clicks on start, glide or stop, and no clipping. Average CPU is 0.07% of the 4 ms burst budget on desktop.
