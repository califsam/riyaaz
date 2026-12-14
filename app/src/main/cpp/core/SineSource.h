#pragma once
#include "AudioSource.h"
#include "SmoothedValue.h"
#include "Pitch.h"
#include <atomic>
#include <cmath>

namespace riyaz {

// Phase 1 test tone: proves the audio path works end to end.
// Plays Sa (+ optional cents offset) with click-free on/off and pitch glides.
class SineSource : public AudioSource {
public:
    void prepare(double sampleRate) override {
        sampleRate_ = sampleRate;
        gain_.prepare(sampleRate, 0.020);   // 20 ms fade in/out
        freq_.prepare(sampleRate, 0.050);   // 50 ms pitch glide
        freq_.snapToTarget();
    }
    void setSaHz(float hz)      { saHz_.store(hz); updateFreq(); }
    void setCents(float cents)  { cents_.store(cents); updateFreq(); }
    void setLevel(float level)  { level_.store(level); updateGain(); }
    void setEnabled(bool on)    { enabled_.store(on); updateGain(); }

    void render(float* out, int32_t numFrames) override {
        constexpr double kTwoPi = 6.283185307179586;
        for (int32_t i = 0; i < numFrames; ++i) {
            const float g = gain_.next();
            const double inc = kTwoPi * freq_.next() / sampleRate_;
            const float s = g * static_cast<float>(std::sin(phase_));
            phase_ += inc;
            if (phase_ >= kTwoPi) phase_ -= kTwoPi;
            out[2 * i]     += s;
            out[2 * i + 1] += s;
        }
    }

private:
    void updateFreq() { freq_.setTarget(static_cast<float>(hzFromSa(saHz_.load(), cents_.load()))); }
    void updateGain() { gain_.setTarget(enabled_.load() ? level_.load() : 0.f); }

    double sampleRate_ = 48000.0;
    double phase_ = 0.0;
    std::atomic<float> saHz_{261.63f};   // C4 by default
    std::atomic<float> cents_{0.f};
    std::atomic<float> level_{0.25f};
    std::atomic<bool>  enabled_{false};
    SmoothedValue gain_{0.f};
    SmoothedValue freq_{261.63f};
};

} // namespace riyaz
