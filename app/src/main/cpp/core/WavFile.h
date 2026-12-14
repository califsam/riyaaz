#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace riyaz {

// Decoded audio, de-interleaved to float. Mono files get R == L.
struct AudioData {
    std::vector<float> L, R;
    double sampleRate = 0;
    size_t frames() const { return L.size(); }
};

// Minimal RIFF/WAVE parser: PCM 16/24/32-bit and IEEE float 32-bit, 1 or 2 channels.
// Runs off the audio thread (it allocates). Returns false on anything unsupported.
// (Apple .caf files: convert to .wav or .flac for Android, e.g. `afconvert -f WAVE -d LEI16`.)
inline bool parseWav(const uint8_t* p, size_t n, AudioData& out) {
    auto u16 = [&](size_t o) { return (uint32_t)p[o] | ((uint32_t)p[o + 1] << 8); };
    auto u32 = [&](size_t o) { return u16(o) | (u16(o + 2) << 16); };
    if (n < 12 || std::memcmp(p, "RIFF", 4) || std::memcmp(p + 8, "WAVE", 4)) return false;

    uint32_t fmt = 0, ch = 0, sr = 0, bits = 0;
    size_t dataOff = 0, dataLen = 0;
    for (size_t o = 12; o + 8 <= n;) {
        const uint32_t len = u32(o + 4);
        if (!std::memcmp(p + o, "fmt ", 4) && o + 8 + 16 <= n) {
            fmt = u16(o + 8); ch = u16(o + 10); sr = u32(o + 12); bits = u16(o + 22);
            if (fmt == 0xFFFE && len >= 40) fmt = u16(o + 8 + 24);   // WAVE_FORMAT_EXTENSIBLE
        } else if (!std::memcmp(p + o, "data", 4)) {
            dataOff = o + 8;
            dataLen = (len <= n - dataOff) ? len : n - dataOff;
        }
        o += 8 + len + (len & 1);
    }
    if (!dataOff || (ch != 1 && ch != 2) || !sr) return false;
    const bool isFloat = fmt == 3 && bits == 32;
    if (!(fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) && !isFloat) return false;

    const size_t bps = bits / 8, frames = dataLen / (bps * ch);
    out.sampleRate = sr;
    out.L.resize(frames); out.R.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        for (uint32_t c = 0; c < ch; ++c) {
            const uint8_t* s = p + dataOff + (i * ch + c) * bps;
            float v;
            if (isFloat)          { std::memcpy(&v, s, 4); }
            else if (bits == 16)  { v = (int16_t)(s[0] | (s[1] << 8)) / 32768.f; }
            else if (bits == 24)  { int32_t x = (s[0] << 8) | (s[1] << 16) | (s[2] << 24); v = (x >> 8) / 8388608.f; }
            else                  { int32_t x; std::memcpy(&x, s, 4); v = x / 2147483648.f; }
            (c == 0 ? out.L : out.R)[i] = v;
        }
        if (ch == 1) out.R[i] = out.L[i];
    }
    return true;
}

} // namespace riyaz
