package com.riyaz.app

import android.content.Context
import android.util.Log

/**
 * Loads single-string tanpura plucks from assets/tanpura/.
 *
 * File names say what each pluck is: <role>_<recordedHz>[_<variant>].wav
 *   role: pa, ma, ni, sa, lowsa, re, ga, dha      e.g. pa_103.94.wav, sa_138.59_2.wav, lowsa_69.30.wav
 * Several recordings per role (different pitches or different plucks) are welcome:
 * the engine picks the closest pitch and rotates between equally close takes.
 */
object TanpuraSamples {
    private val ROLES = mapOf("pa" to 0, "ma" to 1, "ni" to 2, "sa" to 3, "lowsa" to 4, "re" to 5, "ga" to 6, "dha" to 7)
    private val NAME = Regex("""^(pa|ma|ni|sa|lowsa|re|ga|dha)_(\d+(?:\.\d+)?)(?:_\w+)?\.wav$""", RegexOption.IGNORE_CASE)

    /** Returns the number of plucks loaded (0 if the folder is missing or empty). Call off the UI thread. */
    fun load(context: Context): Int {
        val files = context.assets.list("tanpura").orEmpty()
        var added = 0
        for (f in files) {
            val m = NAME.matchEntire(f) ?: continue
            val role = ROLES.getValue(m.groupValues[1].lowercase())
            val hz = m.groupValues[2].toFloat()
            val bytes = context.assets.open("tanpura/$f").use { it.readBytes() }
            if (NativeAudio.addTanpuraSample(role, hz, bytes)) added++ else Log.w("Riyaz", "skipped $f")
        }
        return if (added > 0) NativeAudio.commitTanpuraBank() else 0
    }
}
