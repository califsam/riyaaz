package com.riyaz.app

/** Kotlin face of the C++ engine. All calls are cheap and safe from the UI thread. */
object NativeAudio {
    init { System.loadLibrary("riyaz") }

    external fun start(): Boolean
    external fun stop()
    external fun isPlaying(): Boolean
    external fun setMasterGain(gain: Float)
    external fun setToneEnabled(on: Boolean)
    /** Sa and fine tuning apply to every instrument. */
    external fun setSaHz(hz: Float)
    external fun setFineCents(cents: Float)

    external fun setTanpuraEnabled(on: Boolean)
    external fun setTanpuraLevel(level: Float)
    /** 0 = Pa, 1 = Ma, 2 = Ni, 3 = Sa */
    external fun setTanpuraFirstString(string: Int)
    /** Seconds for one Pa-Sa-Sa-low Sa cycle (1.5 to 10). */
    external fun setTanpuraCycleSeconds(seconds: Float)
    /** 0 = plain string, 1 = strong jawari shimmer. */
    external fun setTanpuraJawari(amount: Float)
    /** [sampleRate, framesPerBurst, bufferFrames, isAAudio(0/1), xRuns] */
    external fun streamInfo(): IntArray
}
