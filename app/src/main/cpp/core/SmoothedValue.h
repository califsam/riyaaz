#pragma once
#include <atomic>
#include <cstdint>

namespace riyaz {

// A parameter the UI thread sets and the audio thread reads.
// The audio thread ramps linearly toward the target, so changes never click.
class SmoothedValue {
public:
    explicit SmoothedValue(float initial = 0.f) : target_(initial), current_(initial) {}

    void prepare(double sampleRate, double rampSeconds) {
        rampSamples_ = static_cast<int32_t>(sampleRate * rampSeconds);
        if (rampSamples_ < 1) rampSamples_ = 1;
    }
    void setTarget(float v) { target_.store(v, std::memory_order_relaxed); }   // any thread
    float target() const { return target_.load(std::memory_order_relaxed); }
    void snapToTarget() { current_ = target(); remaining_ = 0; }

    // Audio thread only.
    inline float next() {
        const float t = target_.load(std::memory_order_relaxed);
        if (t != rampTarget_) {                 // new target arrived: start a fresh ramp
            rampTarget_ = t;
            remaining_ = rampSamples_;
            step_ = (t - current_) / static_cast<float>(rampSamples_);
        }
        if (remaining_ > 0) {
            current_ += step_;
            if (--remaining_ == 0) current_ = rampTarget_;
        }
        return current_;
    }

private:
    std::atomic<float> target_;
    float current_;
    float rampTarget_ = 0.f;
    float step_ = 0.f;
    int32_t remaining_ = 0;
    int32_t rampSamples_ = 480;
};

} // namespace riyaz
