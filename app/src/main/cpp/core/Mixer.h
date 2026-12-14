#pragma once
#include "AudioSource.h"
#include "SmoothedValue.h"
#include <array>
#include <cmath>
#include <cstring>

namespace riyaz {

// Sums every registered source, applies master volume and a soft limiter.
// Sources are registered once at startup (before streaming), so the
// audio thread never sees the list change.
class Mixer {
public:
    static constexpr int kMaxSources = 8;

    bool addSource(AudioSource* s) {
        if (count_ >= kMaxSources) return false;
        sources_[count_++] = s;
        return true;
    }
    void prepare(double sampleRate) {
        master_.prepare(sampleRate, 0.030);
        master_.snapToTarget();
        for (int i = 0; i < count_; ++i) sources_[i]->prepare(sampleRate);
    }
    void setMasterGain(float g) { master_.setTarget(g); }

    void render(float* out, int32_t numFrames) {
        std::memset(out, 0, sizeof(float) * 2 * numFrames);
        for (int i = 0; i < count_; ++i) sources_[i]->render(out, numFrames);
        for (int32_t i = 0; i < numFrames; ++i) {
            const float g = master_.next();
            out[2 * i]     = softClip(out[2 * i] * g);
            out[2 * i + 1] = softClip(out[2 * i + 1] * g);
        }
    }

private:
    // Transparent below ~0.8, gently rounds peaks above it, never exceeds 1.0.
    static inline float softClip(float x) {
        const float a = std::fabs(x);
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f);
        return x < 0 ? -y : y;
    }
    std::array<AudioSource*, kMaxSources> sources_{};
    int count_ = 0;
    SmoothedValue master_{0.8f};
};

} // namespace riyaz
