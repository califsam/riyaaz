#pragma once
#include "AudioSource.h"
#include "SmoothedValue.h"
#include "Pitch.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace riyaz {

// Additive-synthesis tanpura.
//
// Each pluck is a voice made of harmonic partials at exact multiples of the
// string frequency, so tuning is exact to the cent. Retuning Sa moves every
// ringing string smoothly, which is all the "pitch shifting" a synthesized
// drone needs.
//
// The jawari (the curved bridge with the jiva thread) is what makes a tanpura
// shimmer: after a pluck, energy blooms up through the harmonics one after
// another. Here each partial k gets a bump in amplitude centred later in time
// as k rises. The jawari parameter (0..1) sets how strong that sweep is.
class TanpuraSource : public AudioSource {
public:
    // Tuning of the first string. The other three are always Sa, Sa, low Sa.
    enum FirstString : int { Pa = 0, Ma = 1, Ni = 2, Sa = 3 };

    void prepare(double sampleRate) override {
        sr_ = sampleRate;
        initTable();
        const double blockRate = sampleRate / kBlock;
        saHz_.prepare(blockRate, 0.080);     // 80 ms retune glide
        saHz_.snapToTarget();
        gain_.prepare(blockRate, 0.300);     // 300 ms fade in/out
        gain_.snapToTarget();
        for (auto& v : voices_) v.active = false;
        samplesToPluck_ = 0;
        nextString_ = 0;
    }

    // ---- UI-thread setters (lock-free) ----
    void setSaHz(float hz)         { baseHz_.store(hz); updateSa(); }
    void setFineCents(float c)     { cents_.store(c); updateSa(); }
    void setEnabled(bool on)       { enabled_.store(on); updateGain(); }
    void setLevel(float l)         { level_.store(l); updateGain(); }
    void setCycleSeconds(float s)  { cycle_.store(s < 1.5f ? 1.5f : (s > 10.f ? 10.f : s)); }
    void setJawari(float j)        { jawari_.store(j < 0.f ? 0.f : (j > 1.f ? 1.f : j)); }
    void setFirstString(int fs)    { first_.store(fs); }

    // Frequency ratio of each string relative to middle Sa, in just intonation,
    // because tanpuras are tuned by ear to pure intervals, not equal temperament.
    static double stringRatio(int stringIdx, int firstString) {
        if (stringIdx == 0) {
            switch (firstString) {
                case Pa: return 3.0 / 4.0;     // mandra Pa
                case Ma: return 2.0 / 3.0;     // mandra Ma
                case Ni: return 15.0 / 16.0;   // mandra Ni
                default: return 1.0 / 2.0;     // mandra Sa
            }
        }
        if (stringIdx == 1) return 1.0;
        if (stringIdx == 2) return centsToRatio(1.2);  // jodi: the pair beats very slightly
        return 0.5;                                     // kharaj (low) Sa
    }

    void render(float* out, int32_t numFrames) override {
        int32_t done = 0;
        while (done < numFrames) {
            const int32_t n = (numFrames - done) < kBlock ? (numFrames - done) : kBlock;
            renderBlock(out + 2 * done, n);
            done += n;
        }
    }

    int activeVoices() const {
        int c = 0; for (auto& v : voices_) c += v.active; return c;
    }

private:
    static constexpr int kBlock = 32;           // control-rate block
    static constexpr int kMaxVoices = 12;
    static constexpr int kMaxPartials = 40;
    static constexpr int kTable = 4096;
    static constexpr double kVoiceSeconds = 8.0;

    struct Voice {
        bool active = false;
        double ratio = 1.0;
        float amp = 1.f, panL = 0.7f, panR = 0.7f;
        int64_t age = 0;                       // samples since pluck
        std::array<float, kMaxPartials> phase{};
        std::array<float, kMaxPartials> envPrev{};
    };

    void initTable() {
        for (int i = 0; i <= kTable; ++i)
            table_[i] = static_cast<float>(std::sin(6.283185307179586 * i / kTable));
        for (int k = 1; k <= kMaxPartials; ++k) {
            base_[k] = 1.0 / std::pow(static_cast<double>(k), 0.9);
            decayRate_[k] = (1.0 + 0.06 * k) / 3.2;     // fundamental rings ~3 s
        }
    }
    void updateSa()   { saHz_.setTarget(static_cast<float>(hzFromSa(baseHz_.load(), cents_.load()))); }
    void updateGain() { gain_.setTarget(enabled_.load() ? level_.load() : 0.f); }

    float rand01() {                            // tiny deterministic LCG, audio-thread safe
        rng_ = rng_ * 1664525u + 1013904223u;
        return (rng_ >> 8) * (1.0f / 16777216.0f);
    }

    void pluck(int s) {
        Voice* v = nullptr;
        for (auto& c : voices_) if (!c.active) { v = &c; break; }
        if (!v) {                               // steal the oldest
            v = &voices_[0];
            for (auto& c : voices_) if (c.age > v->age) v = &c;
        }
        v->active = true;
        v->age = 0;
        v->ratio = stringRatio(s, first_.load());
        v->amp = 0.9f + 0.2f * rand01();        // human variation
        static constexpr float pans[4] = {-0.35f, -0.12f, 0.12f, 0.35f};
        v->panL = std::sqrt(0.5f * (1.f - pans[s]));
        v->panR = std::sqrt(0.5f * (1.f + pans[s]));
        for (int k = 0; k < kMaxPartials; ++k) { v->phase[k] = rand01(); v->envPrev[k] = 0.f; }
    }

    // Amplitude of partial k (1-based) at time t seconds after the pluck.
    inline float partialEnv(int k, double t, float jawari) const {
        const double base   = base_[k];
        const double attack = t < 0.05 ? 1.0 - std::exp(-t / 0.004) : 1.0;
        const double decay  = std::exp(-t * decayRate_[k]);
        double shape = 1.0;
        if (k >= 3) {
            const double centre = 0.08 + 0.045 * k;      // later bloom for higher partials
            const double width  = 0.18 + 0.010 * k;
            const double d = (t - centre) / width;
            const double still = k - 1 < 6 ? (k - 1) / 6.0 : 1.0;
            shape = (1.0 - 0.5 * jawari * still) + 2.5 * jawari * std::exp(-d * d);
        }
        return static_cast<float>(base * attack * decay * shape);
    }

    void renderBlock(float* out, int32_t n) {
        const float sa = saHz_.next();
        const float g = gain_.next();
        const float jaw = jawari_.load(std::memory_order_relaxed);
        const bool on = enabled_.load(std::memory_order_relaxed);

        // Pluck scheduler: strings at 0, 0.2, 0.4, 0.6 of the cycle, then a rest.
        if (on) {
            samplesToPluck_ -= n;
            if (samplesToPluck_ <= 0) {
                pluck(nextString_);
                static constexpr double gaps[4] = {0.2, 0.2, 0.2, 0.4};
                samplesToPluck_ += static_cast<int64_t>(gaps[nextString_] * cycle_.load() * sr_);
                nextString_ = (nextString_ + 1) & 3;
            }
        } else {
            samplesToPluck_ = 0; nextString_ = 0;   // next enable starts on string 1
        }

        float mono[kBlock];
        const double nyq = 0.45 * sr_;
        const float invN = 1.f / static_cast<float>(n);

        for (auto& v : voices_) {
            if (!v.active) continue;
            for (int i = 0; i < n; ++i) mono[i] = 0.f;
            const double f0 = sa * v.ratio;
            const double tEnd = (v.age + n) / sr_;
            for (int k = 1; k <= kMaxPartials; ++k) {
                const double fk = f0 * k;
                float& ph = v.phase[k - 1];
                const float eEnd = fk < nyq ? partialEnv(k, tEnd, jaw) : 0.f;
                const float eStart = v.envPrev[k - 1];
                v.envPrev[k - 1] = eEnd;
                if (eStart < 1e-5f && eEnd < 1e-5f) continue;
                const float inc = static_cast<float>(fk / sr_);
                const float de = (eEnd - eStart) * invN;
                float e = eStart;
                for (int i = 0; i < n; ++i) {
                    const float x = ph * kTable;
                    const int idx = static_cast<int>(x);
                    const float fr = x - idx;
                    mono[i] += e * (table_[idx] + fr * (table_[idx + 1] - table_[idx]));
                    e += de;
                    ph += inc;
                    if (ph >= 1.f) ph -= 1.f;
                }
            }
            const float a = v.amp * g * kVoiceGain;
            for (int i = 0; i < n; ++i) {
                out[2 * i]     += a * v.panL * mono[i];
                out[2 * i + 1] += a * v.panR * mono[i];
            }
            v.age += n;
            if (v.age > static_cast<int64_t>(kVoiceSeconds * sr_)) v.active = false;
        }
    }

    static constexpr float kVoiceGain = 0.14f;

    double sr_ = 48000.0;
    std::array<float, kTable + 1> table_{};
    std::array<double, kMaxPartials + 1> base_{}, decayRate_{};
    std::array<Voice, kMaxVoices> voices_{};
    int64_t samplesToPluck_ = 0;
    int nextString_ = 0;
    uint32_t rng_ = 0x1234567u;

    std::atomic<float> baseHz_{138.59f};   // C#3, a common male Sa
    std::atomic<float> cents_{0.f};
    std::atomic<float> level_{0.8f};
    std::atomic<bool>  enabled_{false};
    std::atomic<float> cycle_{4.0f};
    std::atomic<float> jawari_{0.6f};
    std::atomic<int>   first_{Pa};
    SmoothedValue saHz_{138.59f};
    SmoothedValue gain_{0.f};
};

} // namespace riyaz
