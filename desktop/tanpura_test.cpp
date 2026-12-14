// Renders 20 s of tanpura through the same Mixer the phone uses, in 192-frame bursts.
// 0-10 s: Sa = C#3 (138.59 Hz), first string Pa.  At 10 s: fine-tune +30 cents.
// At 18 s: tanpura switched off (fade out).
#include "../app/src/main/cpp/core/Mixer.h"
#include "../app/src/main/cpp/core/TanpuraSource.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace riyaz;

static void writeWav(const char* path, const std::vector<float>& st, int sr) {
    FILE* f = std::fopen(path, "wb");
    const uint32_t n = st.size(), bytes = n * 2;
    auto w32 = [&](uint32_t v){ std::fwrite(&v, 4, 1, f); };
    auto w16 = [&](uint16_t v){ std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(bytes);
    for (float s : st) w16((uint16_t)(int16_t)(s * 32767.f));
    std::fclose(f);
}

int main() {
    const int sr = 48000, burst = 192, seconds = 20;
    Mixer mixer; TanpuraSource tanpura;
    mixer.addSource(&tanpura);
    mixer.prepare(sr);
    mixer.setMasterGain(1.0f);
    tanpura.setSaHz(138.59f);
    tanpura.setFirstString(TanpuraSource::Pa);
    tanpura.setJawari(0.6f);
    tanpura.setCycleSeconds(4.0f);
    tanpura.setEnabled(true);

    std::vector<float> out(sr * seconds * 2), block(burst * 2);
    double worst = 0, total = 0; int blocks = 0, maxVoices = 0;
    for (int frame = 0; frame < sr * seconds; frame += burst) {
        if (frame == 10 * sr) tanpura.setFineCents(30.f);
        if (frame == 18 * sr) tanpura.setEnabled(false);
        auto t0 = std::chrono::steady_clock::now();
        mixer.render(block.data(), burst);
        double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        worst = us > worst ? us : worst; total += us; ++blocks;
        maxVoices = tanpura.activeVoices() > maxVoices ? tanpura.activeVoices() : maxVoices;
        std::copy(block.begin(), block.end(), out.begin() + frame * 2);
    }
    writeWav("tanpura_test.wav", out, sr);
    const double budget = 1e6 * burst / sr;
    std::printf("CPU: avg %.1f us, worst %.1f us per %d-frame burst (budget %.0f us) -> avg load %.1f%%, max voices %d\n",
                total / blocks, worst, burst, budget, 100.0 * total / blocks / budget, maxVoices);
}
