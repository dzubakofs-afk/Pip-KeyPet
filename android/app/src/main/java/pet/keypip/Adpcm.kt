package pet.keypip

/** IMA ADPCM, same tables as ui/adpcm.c. One state per stream. */
class Adpcm {
    private var pred = 0
    private var index = 0

    fun reset() { pred = 0; index = 0 }

    fun decode(src: ByteArray, from: Int, n: Int): ShortArray {
        val out = ShortArray(n * 2)
        var o = 0
        for (i in 0 until n) {
            val b = src[from + i].toInt() and 0xff
            out[o++] = one(b and 15)
            out[o++] = one(b shr 4)
        }
        return out
    }

    fun encode(pcm: ShortArray): ByteArray {
        val out = ByteArray(pcm.size / 2)
        var o = 0
        var i = 0
        while (i + 1 < pcm.size) {
            val lo = pack(pcm[i].toInt())
            val hi = pack(pcm[i + 1].toInt())
            out[o++] = (lo or (hi shl 4)).toByte()
            i += 2
        }
        return out
    }

    private fun pack(sample: Int): Int {
        val step = STEP[index]
        var diff = sample - pred
        var code = 0
        if (diff < 0) { code = 8; diff = -diff }
        var delta = step shr 3
        if (diff >= step) { code = code or 4; diff -= step; delta += step }
        var s = step shr 1
        if (diff >= s) { code = code or 2; diff -= s; delta += s }
        s = s shr 1
        if (diff >= s) { code = code or 1; delta += s }
        pred = (if (code and 8 != 0) pred - delta else pred + delta).coerceIn(-32768, 32767)
        index = (index + INDEX[code]).coerceIn(0, 88)
        return code
    }

    private fun one(code: Int): Short {
        val step = STEP[index]
        var delta = step shr 3
        if (code and 4 != 0) delta += step
        if (code and 2 != 0) delta += step shr 1
        if (code and 1 != 0) delta += step shr 2
        pred = (if (code and 8 != 0) pred - delta else pred + delta).coerceIn(-32768, 32767)
        index = (index + INDEX[code and 15]).coerceIn(0, 88)
        return pred.toShort()
    }

    companion object {
        private val INDEX = intArrayOf(-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8)
        private val STEP = intArrayOf(
            7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
            50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
            337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
            2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
            15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
        )
    }
}

fun audioPacket(kind: Int, seq: Int, flags: Int, payload: ByteArray): ByteArray {
    val out = ByteArray(7 + payload.size)
    out[0] = 'A'.code.toByte()
    out[1] = kind.toByte()
    out[2] = (seq and 0xff).toByte()
    out[3] = (seq shr 8).toByte()
    out[4] = flags.toByte()
    out[5] = (payload.size and 0xff).toByte()
    out[6] = (payload.size shr 8).toByte()
    payload.copyInto(out, 7)
    return out
}
