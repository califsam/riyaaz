#pragma once
#include <cstdint>

namespace riyaz {

// Anything that makes sound (sine test tone, tanpura, tabla, vocal pitch-shifter)
// implements this. render() ADDS into an interleaved stereo float buffer.
// Rules for render(): runs on the real-time audio thread, so no locks,
// no allocation, no logging, no file I/O.
class AudioSource {
public:
    virtual ~AudioSource() = default;
    virtual void prepare(double sampleRate) = 0;              // called before streaming starts
    virtual void render(float* stereoOut, int32_t numFrames) = 0;
};

} // namespace riyaz
