// Tests the sample-based tanpura through the same Mixer the phone uses, in 192-frame bursts.
//  1. timing:  impulse "plucks" must land on exact sample positions; tempo change takes effect.
//  2. pitch:   placeholder plucks recorded at Sa=C#3 must play at Sa=A3, at two tempos.
// Writes timing.txt, pitch_cycle4.wav, pitch_cycle2_5.wav and tanpura_A3.wav for verify_sampler.py.
#include "../app/src/main/cpp/core/Mixer.h"
#include "../app/src/main/cpp/core/TanpuraSampler.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

using namespace riyaz;
static const int SR = 48000, BURST = 192;

static std::vector<uint8_t> readFile(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static void writeWav(const char* path, const std::vector<float>& st) {
    FILE* f = std::fopen(path, "wb");
    const uint32_t n = st.size(), bytes = n * 2;
    auto w32 = [&](uint32_t v){ std::fwrite(&v, 4, 1, f); };
    auto w16 = [&](uint16_t v){ std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32(SR); w32(SR * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(bytes);
    for (float s : st) { float c = s > 1 ? 1 : (s < -1 ? -1 : s); w16((uint16_t)(int16_t)(c * 32767.f)); }
    std::fclose(f);
}

struct Run { std::vector<float> out; double avgUs = 0, worstUs = 0; };
template <class F>
static Run render(TanpuraSampler& t, double seconds, F atFrame) {
    Mixer mixer; mixer.addSource(&t); mixer.prepare(SR); mixer.setMasterGain(1.0f);
    Run r; r.out.resize(size_t(seconds * SR) * 2);
    std::vector<float> block(BURST * 2); int blocks = 0; double total = 0;
    for (size_t frame = 0; frame + BURST <= r.out.size() / 2; frame += BURST) {
        atFrame(frame);
        auto t0 = std::chrono::steady_clock::now();
        mixer.render(block.data(), BURST);
        double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        total += us; r.worstUs = us > r.worstUs ? us : r.worstUs; ++blocks;
        std::copy(block.begin(), block.end(), r.out.begin() + frame * 2);
    }
    r.avgUs = total / blocks;
    return r;
}

static SampleBank loadBank(const char* dir) {
    // Files named <role>_<recordedHz>[_variant].wav, as in the app's assets/tanpura folder.
    SampleBank bank;
    const std::pair<const char*, StringRole> roles[] = {
        {"lowsa_", StringRole::LowSa}, {"pa_", StringRole::Pa}, {"ma_", StringRole::Ma},
        {"ni_", StringRole::Ni}, {"sa_", StringRole::Sa}, {"re_", StringRole::Re},
        {"ga_", StringRole::Ga}, {"dha_", StringRole::Dha}};
    for (auto& e : std::filesystem::directory_iterator(dir)) {
        const std::string name = e.path().filename().string();
        for (auto& [prefix, role] : roles) {
            if (name.rfind(prefix, 0) != 0) continue;
            PluckSample s; s.role = role; s.rootHz = std::atof(name.c_str() + std::strlen(prefix));
            auto bytes = readFile(e.path().string());
            if (!parseWav(bytes.data(), bytes.size(), s.audio)) { std::printf("bad wav %s\n", name.c_str()); std::exit(1); }
            float peak = 1e-6f; for (float v : s.audio.L) peak = std::fmax(peak, std::fabs(v));
            s.gain = 0.5f / peak;   // same leveling as the app
            bank.add(std::move(s));
            break;
        }
    }
    return bank;
}

int main() {
    // ---- 1. timing with impulse plucks ----
    SampleBank clicks;
    for (int r = 0; r < 5; ++r) {
        PluckSample s; s.role = StringRole(r); s.rootHz = 100;
        s.audio.sampleRate = SR; s.audio.L.assign(2000, 0.f); s.audio.L[0] = 1.f; s.audio.R = s.audio.L;
        clicks.add(std::move(s));
    }
    {
        TanpuraSampler t; t.setBank(&clicks); t.setHumanize(0.f); t.setCycleSeconds(4.f);
        t.setSaHz(100.f); t.setEnabled(true);
        auto r = render(t, 16.0, [&](size_t f){
            if (f == size_t(8.5 * SR)) t.setCycleSeconds(2.5f);
            if (f == size_t(12.5 * SR)) t.setPatternBeats(6);
        });
        std::FILE* f = std::fopen("timing.txt", "w");
        bool prevHigh = false;
        for (size_t i = 0; i < r.out.size() / 2; ++i) {
            const float a = std::fabs(r.out[2 * i]) + std::fabs(r.out[2 * i + 1]);
            const bool high = a > 0.3f;
            if (high && !prevHigh) std::fprintf(f, "%zu\n", i);
            prevHigh = high;
        }
        std::fclose(f);
    }
    // ---- 2. pitch at A3, two tempos, real WAV loading ----
    SampleBank bank = loadBank("placeholder_samples");
    for (float cyc : {4.0f, 2.5f}) {
        TanpuraSampler t; t.setBank(&bank); t.setHumanize(0.5f); t.setCycleSeconds(cyc);
        t.setSaHz(220.f); t.setEnabled(true);
        auto r = render(t, 12.0, [](size_t){});
        writeWav(cyc == 4.0f ? "pitch_cycle4.wav" : "pitch_cycle2_5.wav", r.out);
        std::printf("cycle %.1f s: CPU avg %.1f us, worst %.1f us per burst (budget %.0f us)\n",
                    cyc, r.avgUs, r.worstUs, 1e6 * BURST / SR);
    }
    // ---- 3. the A3 demo: two tanpuras, Pa (left) and Ni (right, half a cycle later) ----
    {
        TanpuraSampler t1, t2;
        Mixer mixer; mixer.addSource(&t1); mixer.addSource(&t2); mixer.prepare(SR); mixer.setMasterGain(1.0f);
        t1.setFirstString(TanpuraSampler::Pa); t1.setPan(-0.45f); t1.setSeed(11);
        t2.setFirstString(TanpuraSampler::Ni); t2.setPan(0.45f);  t2.setSeed(29); t2.setStartOffset(0.5f);
        for (auto* t : {&t1, &t2}) {
            t->setBank(&bank); t->setCycleSeconds(3.43f); t->setSaHz(220.f); t->setFineCents(11.f);
            t->setLevel(0.6f); t->setEnabled(true);
        }
        std::vector<float> out(20 * SR * 2), block(BURST * 2);
        for (size_t f = 0; f + BURST <= out.size() / 2; f += BURST) {
            mixer.render(block.data(), BURST);
            std::copy(block.begin(), block.end(), out.begin() + f * 2);
        }
        writeWav("tanpura_A3.wav", out);
        writeWav("two_tanpuras.wav", out);
    }
    std::printf("done\n");
}
