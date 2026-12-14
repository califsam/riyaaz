// Desktop harness: runs the exact same core (Mixer + sources) the phone uses,
// in burst-sized blocks like the Oboe callback, and writes a WAV to inspect.
#include "../app/src/main/cpp/core/Mixer.h"
#include "../app/src/main/cpp/core/SineSource.h"
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <vector>

using namespace riyaz;

static void writeWav(const char* path, const std::vector<float>& st, int sr) {
    FILE* f = std::fopen(path, "wb");
    const uint32_t n = st.size(), dataBytes = n * 2;
    auto w32 = [&](uint32_t v){ std::fwrite(&v, 4, 1, f); };
    auto w16 = [&](uint16_t v){ std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(dataBytes);
    for (float s : st) { int16_t v = (int16_t)(s * 32767.f); w16((uint16_t)v); }
    std::fclose(f);
}

int main() {
    const int sr = 48000, burst = 192, seconds = 3;
    Mixer mixer; SineSource tone;
    mixer.addSource(&tone);
    mixer.prepare(sr);
    mixer.setMasterGain(1.0f);
    tone.setSaHz(261.63f); tone.setLevel(0.5f);

    std::vector<float> out(sr * seconds * 2);
    std::vector<float> block(burst * 2);
    double worstUs = 0, totalUs = 0; int blocks = 0;

    for (int frame = 0; frame < sr * seconds; frame += burst) {
        const double t = (double)frame / sr;
        if (frame == 0)                 tone.setEnabled(true);       // fade in
        if (t >= 1.5 && t < 1.5 + 1e-3 + (double)burst / sr) tone.setCents(100.f); // Sa -> komal Re (+100c)
        if (t >= 2.5 && t < 2.5 + 1e-3 + (double)burst / sr) tone.setEnabled(false); // fade out

        auto t0 = std::chrono::steady_clock::now();
        mixer.render(block.data(), burst);
        double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        worstUs = us > worstUs ? us : worstUs; totalUs += us; ++blocks;
        std::copy(block.begin(), block.end(), out.begin() + frame * 2);
    }
    writeWav("phase1_test.wav", out, sr);
    const double budgetUs = 1e6 * burst / sr;
    std::printf("blocks=%d  avg=%.2f us  worst=%.2f us  budget=%.0f us/burst  avg load=%.2f%%\n",
                blocks, totalUs / blocks, worstUs, budgetUs, 100.0 * (totalUs / blocks) / budgetUs);
}
