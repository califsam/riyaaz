#pragma once
#include <cmath>

namespace riyaz {

// RBJ cookbook biquad (transposed direct form II). Coefficients are set off the
// audio thread or at prepare(), and process() is real-time safe.
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    inline float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }

    void bandpass(double sr, double f, double q) {          // 0 dB peak gain
        const double w = 2 * M_PI * f / sr, al = std::sin(w) / (2 * q), a0 = 1 + al;
        set(al / a0, 0, -al / a0, -2 * std::cos(w) / a0, (1 - al) / a0);
    }
    void peaking(double sr, double f, double q, double dB) {
        const double A = std::pow(10, dB / 40), w = 2 * M_PI * f / sr, al = std::sin(w) / (2 * q);
        const double a0 = 1 + al / A;
        set((1 + al * A) / a0, -2 * std::cos(w) / a0, (1 - al * A) / a0,
            -2 * std::cos(w) / a0, (1 - al / A) / a0);
    }
    void highpass(double sr, double f, double q) {
        const double w = 2 * M_PI * f / sr, al = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + al;
        set((1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0);
    }
private:
    void set(double B0, double B1, double B2, double A1, double A2) {
        b0 = (float)B0; b1 = (float)B1; b2 = (float)B2; a1 = (float)A1; a2 = (float)A2;
    }
};

} // namespace riyaz
