#include "AudioEngine.h"
#include <android/log.h>

#define LOG_TAG "RiyazAudio"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace riyaz {

AudioEngine::AudioEngine() {
    mixer_.addSource(&testTone_);
    mixer_.addSource(&tanpura_);
}
AudioEngine::~AudioEngine() { stop(); }

bool AudioEngine::openStream() {
    oboe::AudioStreamBuilder b;
    b.setDirection(oboe::Direction::Output)
     ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
     ->setSharingMode(oboe::SharingMode::Exclusive)
     ->setFormat(oboe::AudioFormat::Float)
     ->setChannelCount(oboe::ChannelCount::Stereo)
     ->setUsage(oboe::Usage::Media)
     ->setContentType(oboe::ContentType::Music)
     ->setDataCallback(this)
     ->setErrorCallback(this);

    oboe::Result r = b.openStream(stream_);
    if (r != oboe::Result::OK) {
        LOGE("openStream failed: %s", oboe::convertToText(r));
        return false;
    }
    // Two bursts of buffering: low latency but tolerant of a scheduling hiccup.
    stream_->setBufferSizeInFrames(stream_->getFramesPerBurst() * 2);
    mixer_.prepare(stream_->getSampleRate());

    LOGI("Stream open: %s, %d Hz, burst %d, buffer %d, sharing %s",
         stream_->getAudioApi() == oboe::AudioApi::AAudio ? "AAudio" : "OpenSL ES",
         stream_->getSampleRate(), stream_->getFramesPerBurst(),
         stream_->getBufferSizeInFrames(), oboe::convertToText(stream_->getSharingMode()));
    return true;
}

void AudioEngine::closeStream() {
    if (stream_) {
        stream_->stop();
        stream_->close();
        stream_.reset();
    }
}

bool AudioEngine::start() {
    std::lock_guard<std::mutex> g(lock_);
    if (playing_) return true;
    if (!openStream()) return false;
    if (stream_->requestStart() != oboe::Result::OK) { closeStream(); return false; }
    playing_ = true;
    return true;
}

void AudioEngine::stop() {
    std::lock_guard<std::mutex> g(lock_);
    closeStream();
    playing_ = false;
}

oboe::DataCallbackResult AudioEngine::onAudioReady(oboe::AudioStream*, void* audioData,
                                                   int32_t numFrames) {
    mixer_.render(static_cast<float*>(audioData), numFrames);
    return oboe::DataCallbackResult::Continue;
}

void AudioEngine::onErrorAfterClose(oboe::AudioStream*, oboe::Result error) {
    LOGE("Stream error: %s", oboe::convertToText(error));
    if (error == oboe::Result::ErrorDisconnected) {
        std::lock_guard<std::mutex> g(lock_);
        stream_.reset();
        if (playing_ && openStream()) stream_->requestStart();
    }
}

bool AudioEngine::addTanpuraSample(int role, double rootHz, const uint8_t* wav, size_t len) {
    if (role < 0 || role >= static_cast<int>(StringRole::Count) || rootHz <= 0) return false;
    PluckSample s;
    if (!parseWav(wav, len, s.audio)) { LOGE("tanpura sample: unsupported WAV"); return false; }
    // Level-match every pluck to the same peak so mixed sample sets sit together.
    float peak = 1e-6f;
    for (size_t i = 0; i < s.audio.frames(); ++i)
        peak = std::fmax(peak, std::fmax(std::fabs(s.audio.L[i]), std::fabs(s.audio.R[i])));
    s.gain = 0.5f / peak;
    s.role = static_cast<StringRole>(role);
    s.rootHz = rootHz;
    std::lock_guard<std::mutex> g(lock_);
    if (!building_) building_ = std::make_unique<SampleBank>();
    building_->add(std::move(s));
    return true;
}

int AudioEngine::commitTanpuraBank() {
    std::lock_guard<std::mutex> g(lock_);
    if (!building_) return 0;
    const int n = static_cast<int>(building_->size());
    tanpura_.setBank(building_.get());
    banks_.push_back(std::move(building_));
    LOGI("tanpura bank committed: %d samples", n);
    return n;
}

int32_t AudioEngine::sampleRate() const {
    std::lock_guard<std::mutex> g(lock_); return stream_ ? stream_->getSampleRate() : 0; }
int32_t AudioEngine::framesPerBurst() const {
    std::lock_guard<std::mutex> g(lock_); return stream_ ? stream_->getFramesPerBurst() : 0; }
int32_t AudioEngine::bufferSizeFrames() const {
    std::lock_guard<std::mutex> g(lock_); return stream_ ? stream_->getBufferSizeInFrames() : 0; }
bool AudioEngine::isAAudio() const {
    std::lock_guard<std::mutex> g(lock_);
    return stream_ && stream_->getAudioApi() == oboe::AudioApi::AAudio; }
int32_t AudioEngine::xRunCount() const {
    std::lock_guard<std::mutex> g(lock_);
    if (!stream_) return 0;
    auto r = stream_->getXRunCount();
    return r ? r.value() : -1;
}

} // namespace riyaz
