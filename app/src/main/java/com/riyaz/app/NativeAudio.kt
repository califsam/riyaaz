package com.riyaz.app

/** Kotlin face of the C++ engine. All calls are cheap and safe from the UI thread. */
object NativeAudio {
    init { System.loadLibrary("riyaz") }

    external fun start(): Boolean
    external fun stop()
    external fun isPlaying(): Boolean
    external fun setMasterGain(gain: Float)
    external fun setToneEnabled(on: Boolean)
    external fun setSaHz(hz: Float)
    external fun setToneCents(cents: Float)
    /** [sampleRate, framesPerBurst, bufferFrames, isAAudio(0/1), xRuns] */
    external fun streamInfo(): IntArray
}
