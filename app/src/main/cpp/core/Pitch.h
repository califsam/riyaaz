#pragma once
#include <cmath>

namespace riyaz {

// 1200 cents per octave. Everything pitch-related in Riyaz is expressed as
// "Sa frequency + cents", so microtonal shruti offsets (Phase 3) are just numbers.
inline double centsToRatio(double cents) { return std::pow(2.0, cents / 1200.0); }
inline double hzFromSa(double saHz, double cents) { return saHz * centsToRatio(cents); }

} // namespace riyaz
