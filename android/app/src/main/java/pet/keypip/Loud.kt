package pet.keypip

import kotlin.math.abs
import kotlin.math.sqrt

/** Makes a quiet reply loud enough for the keychain, without clipping. */
object Loud {
    const val TARGET = 0.708f /* about -3 dBFS */

    fun normalize(pcm: ShortArray, gainPct: Int = 100): ShortArray {
        if (pcm.isEmpty()) return pcm
        var peak = 1
        var sum = 0.0
        for (s in pcm) {
            val a = abs(s.toInt())
            if (a > peak) peak = a
            sum += s.toDouble() * s
        }
        val rms = sqrt(sum / pcm.size).toFloat().coerceAtLeast(1f)
        val peakGain = (TARGET * 32767f) / peak
        val rmsGain = (TARGET * 0.45f * 32767f) / rms
        var gain = minOf(peakGain, rmsGain).coerceIn(0.4f, 8f)
        gain *= (gainPct.coerceIn(50, 200) / 100f)
        val out = ShortArray(pcm.size)
        val limit = TARGET * 32767f
        for (i in pcm.indices) {
            var y = pcm[i] * gain
            val a = abs(y)
            if (a > limit) {
                val over = (a - limit) / (32767f - limit).coerceAtLeast(1f)
                val soft = limit + (32767f - limit) * (over / (1f + over))
                y = if (y < 0) -soft else soft
            }
            out[i] = y.toInt().coerceIn(-32767, 32767).toShort()
        }
        return out
    }

    fun peak(pcm: ShortArray): Int {
        var peak = 0
        for (s in pcm) {
            val a = abs(s.toInt())
            if (a > peak) peak = a
        }
        return peak
    }
}
