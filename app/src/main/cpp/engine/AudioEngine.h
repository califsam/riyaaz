#pragma once
#include <cstring>  // Oboe's FullDuplexStream.h uses memset without including it
#include <oboe/Oboe.h>
#include <memory>
#include <mutex>
#include "../core/Mixer.h"
#include "../core/SineSource.h"
#include "../core/TanpuraSampler.h"
#include <vector>

namespace riyaz {

// Owns the Oboe output stream (AAudio underneath on Android 8.1+).
// The Oboe callback just asks the Mixer for the next block of audio.
class AudioEngine : public oboe::AudioStreamDataCallback,
                    public oboe::AudioStreamErrorCallback {
public:
    AudioEngine();
    ~AudioEngine() override;

    bool start();
    void stop();
    bool isPlaying() const { return playing_; }

    Mixer& mixer() { return mixer_; }
    SineSource& testTone() { return testTone_; }
    static constexpr int kTanpuras = 2;
    TanpuraSampler& tanpura(int i) { return tanpuras_[i < 0 ? 0 : (i >= kTanpuras ? kTanpuras - 1 : i)]; }

    // Tanpura samples: add plucks one by one (UI thread), then commit them as a bank.
    // Committed banks are kept alive for the engine's lifetime, because voices on the
    // audio thread may still be reading an older one.
    bool addTanpuraSample(int role, double rootHz, const uint8_t* wav, size_t len);
    int commitTanpuraBank();   // returns number of samples in the new bank

    // One Sa for every instrument, so the drone and tabla can never disagree.
    void setSaHz(float hz)      { testTone_.setSaHz(hz); for (auto& t : tanpuras_) t.setSaHz(hz); }
    void setFineCents(float c)  { testTone_.setCents(c); for (auto& t : tanpuras_) t.setFineCents(c); }

    int32_t sampleRate() const;
    int32_t framesPerBurst() const;
    int32_t bufferSizeFrames() const;
    bool isAAudio() const;
    int32_t xRunCount() const;

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* stream,
                                          void* audioData, int32_t numFrames) override;
    // Headphones plugged/unplugged, Bluetooth switch, etc: reopen on the new device.
    void onErrorAfterClose(oboe::AudioStream* stream, oboe::Result error) override;

private:
    bool openStream();
    void closeStream();

    mutable std::mutex lock_;
    std::shared_ptr<oboe::AudioStream> stream_;
    Mixer mixer_;
    SineSource testTone_;
    TanpuraSampler tanpuras_[kTanpuras];
    std::unique_ptr<SampleBank> building_;
    std::vector<std::unique_ptr<SampleBank>> banks_;
    bool playing_ = false;
};

} // namespace riyaz
