#include <jni.h>
#include <memory>
#include "../engine/AudioEngine.h"

// Bridge between Kotlin (object com.riyaz.app.NativeAudio) and the C++ engine.
static std::unique_ptr<riyaz::AudioEngine> gEngine;
static riyaz::AudioEngine& engine() {
    if (!gEngine) gEngine = std::make_unique<riyaz::AudioEngine>();
    return *gEngine;
}

#define FN(name) Java_com_riyaz_app_NativeAudio_##name

extern "C" {
JNIEXPORT jboolean JNICALL FN(start)(JNIEnv*, jobject) { return engine().start(); }
JNIEXPORT void JNICALL FN(stop)(JNIEnv*, jobject) { engine().stop(); }
JNIEXPORT jboolean JNICALL FN(isPlaying)(JNIEnv*, jobject) { return engine().isPlaying(); }

JNIEXPORT void JNICALL FN(setMasterGain)(JNIEnv*, jobject, jfloat g) { engine().mixer().setMasterGain(g); }
JNIEXPORT void JNICALL FN(setToneEnabled)(JNIEnv*, jobject, jboolean on) { engine().testTone().setEnabled(on); }
JNIEXPORT void JNICALL FN(setSaHz)(JNIEnv*, jobject, jfloat hz) { engine().testTone().setSaHz(hz); }
JNIEXPORT void JNICALL FN(setToneCents)(JNIEnv*, jobject, jfloat c) { engine().testTone().setCents(c); }

// [sampleRate, framesPerBurst, bufferFrames, isAAudio(0/1), xRuns]
JNIEXPORT jintArray JNICALL FN(streamInfo)(JNIEnv* env, jobject) {
    auto& e = engine();
    jint v[5] = { e.sampleRate(), e.framesPerBurst(), e.bufferSizeFrames(),
                  e.isAAudio() ? 1 : 0, e.xRunCount() };
    jintArray arr = env->NewIntArray(5);
    env->SetIntArrayRegion(arr, 0, 5, v);
    return arr;
}
}
