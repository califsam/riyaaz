#pragma once
#include "WavFile.h"
#include <cmath>
#include <vector>

namespace riyaz {

// What a recorded pluck is, musically. The same recording can serve any Sa:
// the player retunes it by changing playback rate.
enum class StringRole : int { Pa = 0, Ma = 1, Ni = 2, Sa = 3, LowSa = 4, Re = 5, Ga = 6, Dha = 7, Count = 8 };

struct PluckSample {
    AudioData audio;
    StringRole role = StringRole::Sa;
    double rootHz = 0;      // pitch the string was recorded at
    float gain = 1.f;       // per-sample level trim
};

// An immutable set of plucks. Built on the UI/loader thread, then handed to the
// audio thread as a whole. Several recordings per role (at different pitches
// and/or different plucks) give smaller retuning and natural variation.
class SampleBank {
public:
    void add(PluckSample s) { samples_.push_back(std::move(s)); }
    bool empty() const { return samples_.empty(); }
    size_t size() const { return samples_.size(); }
    const PluckSample& at(size_t i) const { return samples_[i]; }

    // Best sample for a role at a target pitch: among recordings of that role,
    // those within 60 cents of the closest one are equally good, and `variation`
    // rotates through them (round robin) so repeated plucks aren't identical.
    // Falls back to a Sa recording if the role is missing. Real-time safe.
    const PluckSample* pick(StringRole role, double targetHz, unsigned variation) const {
        const PluckSample* r = pickExact(role, targetHz, variation);
        if (!r && role != StringRole::Sa) r = pickExact(StringRole::Sa, targetHz, variation);
        return r;
    }

private:
    const PluckSample* pickExact(StringRole role, double hz, unsigned variation) const {
        double best = 1e9;
        for (auto& s : samples_)
            if (s.role == role) best = std::fmin(best, std::fabs(cents(s.rootHz, hz)));
        if (best > 1e8) return nullptr;
        unsigned count = 0;
        for (auto& s : samples_)
            if (s.role == role && std::fabs(cents(s.rootHz, hz)) <= best + 60.0) ++count;
        unsigned want = variation % count;
        for (auto& s : samples_)
            if (s.role == role && std::fabs(cents(s.rootHz, hz)) <= best + 60.0 && want-- == 0) return &s;
        return nullptr;
    }
    static double cents(double from, double to) { return 1200.0 * std::log2(to / from); }

    std::vector<PluckSample> samples_;
};

} // namespace riyaz
