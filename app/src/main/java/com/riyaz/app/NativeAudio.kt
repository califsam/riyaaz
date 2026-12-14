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

    // Tanpura controls. `t` is the tanpura number: 0 = Tanpura 1, 1 = Tanpura 2.
    external fun setTanpuraEnabled(t: Int, on: Boolean)
    external fun setTanpuraLevel(t: Int, level: Float)
    /** -1 = left .. +1 = right */
    external fun setTanpuraPan(t: Int, pan: Float)
    /** 0 Pa, 1 Ma, 2 Ni, 3 Sa (low), 4 Re, 5 Ga, 6 Dha */
    external fun setTanpuraFirstString(t: Int, string: Int)
    /** Seconds for one full cycle (1.5 to 10). */
    external fun setTanpuraCycleSeconds(t: Int, seconds: Float)
    /** 5 = Pa Sa Sa sa + 1 rest beat, 6 = + 2 rest beats. */
    external fun setTanpuraPatternBeats(t: Int, beats: Int)
    /** 0 = machine-exact, 1 = natural variation in pluck timing and strength. */
    external fun setTanpuraHumanize(t: Int, amount: Float)

    /** role: 0 Pa, 1 Ma, 2 Ni, 3 Sa, 4 low Sa, 5 Re, 6 Ga, 7 Dha. rootHz: pitch the string was recorded at. */
    external fun addTanpuraSample(role: Int, rootHz: Float, wav: ByteArray): Boolean
    /** Publishes the samples added so far to the audio thread. Returns the sample count. */
    external fun commitTanpuraBank(): Int
    /** [sampleRate, framesPerBurst, bufferFrames, isAAudio(0/1), xRuns] */
    external fun streamInfo(): IntArray
}
