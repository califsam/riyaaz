#pragma once
#include "AudioSource.h"
#include "SampleBank.h"
#include "SmoothedValue.h"
#include "Pitch.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace riyaz {

// Sample-based tanpura: recorded single-string plucks, triggered one by one
// (Pa - Sa - Sa - low Sa) by a sample-accurate scheduler.
//
// Tempo and pitch are independent:
//  * Tempo is only the gap between triggers, so changing the cycle never touches pitch.
//  * Pitch is the playback rate of each pluck: target Hz / recorded Hz. Each pluck's
//    length changes slightly with that rate, but not the timing, which belongs to the scheduler.
//
// Realism details: re-plucking a string damps its previous vibration (as a finger
// does), the two middle Sa strings are separate strings 1.2 cents apart, and every
// pluck has a little human variation in timing and strength.
class TanpuraSampler : public AudioSource {
public:
    // First-string tuning. Sa = low Sa as the first string.
    enum FirstString : int { Pa = 0, Ma = 1, Ni = 2, Sa = 3, Re = 4, Ga = 5, Dha = 6 };

    void prepare(double sampleRate) override {
        sr_ = sampleRate;
        saHz_.prepare(sampleRate, 0.080);  saHz_.snapToTarget();
        gain_.prepare(sampleRate, 0.300);  gain_.snapToTarget();
        for (auto& v : voices_) v.active = false;
        samplesToPluck_ = 0; nextSlot_ = 0;
    }

    // The bank must stay alive while this source may still use it: the owner keeps
    // every bank it has handed over until the stream is stopped.
    void setBank(const SampleBank* bank) { pendingBank_.store(bank); }

    // ---- UI-thread setters (lock-free) ----
    void setSaHz(float hz)         { baseHz_.store(hz); updateSa(); }
    void setFineCents(float c)     { cents_.store(c); updateSa(); }
    void setEnabled(bool on)       { enabled_.store(on); updateGain(); }
    void setLevel(float l)         { level_.store(l); updateGain(); }
    void setCycleSeconds(float s)  { cycle_.store(s < 1.5f ? 1.5f : (s > 10.f ? 10.f : s)); }
    void setFirstString(int fs)    { first_.store(fs); }
    void setHumanize(float h)      { humanize_.store(h < 0.f ? 0.f : (h > 1.f ? 1.f : h)); }
    // Beats per cycle: Pa, Sa, Sa, low Sa on beats 1-4, then (beats - 4) beats of rest.
    // 5 = one rest beat, 6 = two. (4 = no rest.)
    void setPatternBeats(int b)    { beats_.store(b < 4 ? 4 : (b > 8 ? 8 : b)); }
    // Where this tanpura sits in the stereo field (-1 left .. +1 right).
    void setPan(float p)           { pan_.store(p < -1.f ? -1.f : (p > 1.f ? 1.f : p)); }
    // Start this many cycles late when switched on (0..1), so two tanpuras don't pluck together.
    void setStartOffset(float f)   { startOffset_.store(f < 0.f ? 0.f : (f > 1.f ? 1.f : f)); }
    void setSeed(uint32_t seed)    { rng_ = seed ? seed : 1u; }

    // Role and just-intonation ratio (to middle Sa) of each of the four strings.
    static StringRole slotRole(int slot, int first) {
        if (slot == 0) {
            switch (first) {
                case Pa: return StringRole::Pa;
                case Ma: return StringRole::Ma;
                case Ni: return StringRole::Ni;
                case Re: return StringRole::Re;
                case Ga: return StringRole::Ga;
                case Dha: return StringRole::Dha;
                default: return StringRole::LowSa;
            }
        }
        return slot == 3 ? StringRole::LowSa : StringRole::Sa;
    }
    static double slotRatio(int slot, int first) {
        if (slot == 0) {
            switch (first) {
                case Pa: return 3.0 / 4.0;
                case Ma: return 2.0 / 3.0;
                case Ni: return 15.0 / 16.0;   // mandra Ni
                case Re: return 9.0 / 16.0;    // mandra Re
                case Ga: return 5.0 / 8.0;     // mandra Ga
                case Dha: return 5.0 / 6.0;    // mandra Dha
                default: return 0.5;
            }
        }
        if (slot == 1) return 1.0;
        if (slot == 2) return centsToRatio(1.2);
        return 0.5;
    }

    void render(float* out, int32_t numFrames) override {
        const SampleBank* nb = pendingBank_.load(std::memory_order_acquire);
        if (nb != bank_) {                       // new bank: old voices stop, start fresh
            bank_ = nb;
            for (auto& v : voices_) v.active = false;
        }
        const bool on = enabled_.load(std::memory_order_relaxed) && bank_ && !bank_->empty();
        if (on && !wasOn_) {
            if (activeVoices() == 0) gain_.snapToTarget();               // first pluck at full level
            samplesToPluck_ = static_cast<int64_t>(startOffset_.load() * cycle_.load() * sr_);
            nextSlot_ = 0;
        }
        wasOn_ = on;
        int32_t done = 0;
        while (done < numFrames) {
            if (on && samplesToPluck_ <= 0) { trigger(); continue; }
            int32_t len = numFrames - done;
            if (on && samplesToPluck_ < len) len = static_cast<int32_t>(samplesToPluck_);
            renderSegment(out + 2 * done, len);
            if (on) samplesToPluck_ -= len;
            done += len;
        }
        if (!on) { samplesToPluck_ = 0; nextSlot_ = 0; }
    }

    int activeVoices() const { int c = 0; for (auto& v : voices_) c += v.active; return c; }
    // Absolute sample time of each trigger, for tests.
    int64_t clock() const { return clock_; }

private:
    static constexpr int kMaxVoices = 16;
    static constexpr float kOut = 0.6f;    // headroom for several overlapping strings

    struct Voice {
        bool active = false;
        const PluckSample* s = nullptr;
        double pos = 0;            // read position in source frames
        double hzRatio = 1;        // target pitch / Sa
        double srRatio = 1;        // source rate / output rate
        float amp = 1, panL = 0.707f, panR = 0.707f;
        float fade = 1, fadeStep = 0;   // damping when the string is re-plucked
        int slot = 0;
    };

    void updateSa()   { saHz_.setTarget(static_cast<float>(hzFromSa(baseHz_.load(), cents_.load()))); }
    void updateGain() { gain_.setTarget(enabled_.load() ? level_.load() : 0.f); }
    float rand01() { rng_ = rng_ * 1664525u + 1013904223u; return (rng_ >> 8) * (1.0f / 16777216.0f); }

    void trigger() {
        const int first = first_.load(std::memory_order_relaxed);
        const int slot = nextSlot_;
        const double hz = saHz_.target() * slotRatio(slot, first);
        const PluckSample* s = bank_->pick(slotRole(slot, first), hz, variation_++);

        // Finger stops the same string's previous vibration over ~60 ms.
        for (auto& v : voices_)
            if (v.active && v.slot == slot && v.fadeStep == 0)
                v.fadeStep = 1.f / static_cast<float>(0.060 * sr_);

        if (s) {
            Voice* v = nullptr;
            for (auto& c : voices_) if (!c.active) { v = &c; break; }
            if (!v) { v = &voices_[0]; for (auto& c : voices_) if (c.pos > v->pos) v = &c; }
            const float h = humanize_.load(std::memory_order_relaxed);
            static constexpr float spread[4] = {-0.35f, -0.12f, 0.12f, 0.35f};
            const float c = pan_.load(std::memory_order_relaxed);
            float pan = c + spread[slot] * (1.f - 0.6f * std::fabs(c));   // narrower when panned hard
            pan = pan < -1.f ? -1.f : (pan > 1.f ? 1.f : pan);
            *v = Voice{};
            v->active = true; v->s = s; v->slot = slot;
            v->hzRatio = hz / saHz_.target() / s->rootHz;    // multiply by live Sa for Hz/rootHz
            v->srRatio = s->audio.sampleRate / sr_;
            v->amp = s->gain * (1.f + h * 0.3f * (rand01() - 0.5f));   // about +/-1.3 dB at full humanize
            v->panL = std::sqrt(0.5f * (1.f - pan));
            v->panR = std::sqrt(0.5f * (1.f + pan));
        }

        // One beat per string; the last string also gets the rest beats.
        const int beats = beats_.load(std::memory_order_relaxed);
        const double gapBeats = slot == 3 ? beats - 3 : 1;
        const float h = humanize_.load(std::memory_order_relaxed);
        const double jitter = h * 0.012 * (rand01() - 0.5);       // up to +/-6 ms
        samplesToPluck_ = static_cast<int64_t>((gapBeats / beats * cycle_.load() + jitter) * sr_);
        if (samplesToPluck_ < 1) samplesToPluck_ = 1;
        nextSlot_ = (slot + 1) & 3;
    }

    // 4-point, 3rd-order Hermite interpolation.
    static inline float hermite(const float* x, size_t n, double pos) {
        const size_t i = static_cast<size_t>(pos);
        const float t = static_cast<float>(pos - i);
        const float xm1 = i > 0 ? x[i - 1] : 0.f, x0 = x[i];
        const float x1 = i + 1 < n ? x[i + 1] : 0.f, x2 = i + 2 < n ? x[i + 2] : 0.f;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    void renderSegment(float* out, int32_t n) {
        float saBuf[64], gBuf[64];
        for (int32_t base = 0; base < n; base += 64) {
            const int32_t m = (n - base) < 64 ? (n - base) : 64;
            for (int32_t i = 0; i < m; ++i) { saBuf[i] = saHz_.next(); gBuf[i] = gain_.next(); }
            for (auto& v : voices_) {
                if (!v.active) continue;
                const float* L = v.s->audio.L.data();
                const float* R = v.s->audio.R.data();
                const size_t frames = v.s->audio.frames();
                for (int32_t i = 0; i < m; ++i) {
                    if (v.pos >= frames - 1) { v.active = false; break; }
                    const float a = kOut * v.amp * v.fade * gBuf[i];
                    out[2 * (base + i)]     += a * v.panL * 1.414f * hermite(L, frames, v.pos);
                    out[2 * (base + i) + 1] += a * v.panR * 1.414f * hermite(R, frames, v.pos);
                    v.pos += saBuf[i] * v.hzRatio * v.srRatio;
                    if (v.fadeStep > 0) {
                        v.fade -= v.fadeStep;
                        if (v.fade <= 0) { v.active = false; break; }
                    }
                }
            }
        }
        clock_ += n;
    }

    double sr_ = 48000.0;
    const SampleBank* bank_ = nullptr;
    std::atomic<const SampleBank*> pendingBank_{nullptr};
    std::array<Voice, kMaxVoices> voices_{};
    int64_t samplesToPluck_ = 0, clock_ = 0;
    int nextSlot_ = 0;
    bool wasOn_ = false;
    unsigned variation_ = 0;
    uint32_t rng_ = 0x2468aceu;

    std::atomic<float> baseHz_{220.0f};
    std::atomic<float> cents_{0.f};
    std::atomic<float> level_{0.8f};
    std::atomic<bool>  enabled_{false};
    std::atomic<float> cycle_{4.0f};
    std::atomic<float> humanize_{0.5f};
    std::atomic<int>   first_{Pa};
    std::atomic<int>   beats_{5};
    std::atomic<float> pan_{0.f};
    std::atomic<float> startOffset_{0.f};
    SmoothedValue saHz_{220.0f};
    SmoothedValue gain_{0.f};
};

} // namespace riyaz
