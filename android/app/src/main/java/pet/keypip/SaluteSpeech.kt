package pet.keypip

import android.content.Context
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import java.util.UUID

/** SaluteSpeech voices. Female is Marfa: published descriptions call her warm, and she is the API default. */
object SaluteVoice {
    const val FEMALE = "female"
    const val NEUTRAL = "neutral"
    const val MALE = "male"

    fun id(kind: String?): String = when (kind) {
        NEUTRAL -> "Ost_24000" /* Александра, ровный дружелюбный голос */
        MALE -> "Tur_24000" /* Тарас */
        else -> "May_24000" /* Марфа */
    }

    fun label(kind: String): String = when (kind) {
        NEUTRAL -> "Нейтральный, Александра"
        MALE -> "Мужской, Тарас"
        else -> "Женский, Марфа"
    }
}

class SaluteSpeech(private val authKey: String, private val cacheDir: File? = null) {
    fun check(): String {
        token()
        return "SaluteSpeech работает"
    }

    fun synth(text: String, voice: String): ShortArray {
        val spoken = PipSay.spoken(text).ifBlank { "Я слушаю." }
        val cached = readCache(voice, spoken)
        if (cached != null) return cached
        val pcm24 = request(spoken, voice, fresh = false)
        val pcm16 = resample(pcm24, 24000, 16000)
        writeCache(voice, spoken, pcm16)
        return pcm16
    }

    private fun request(text: String, voice: String, fresh: Boolean): ShortArray {
        val q = "format=pcm16&voice=" + URLEncoder.encode(voice, "UTF-8")
        val url = "https://smartspeech.sber.ru/rest/v1/text:synthesize?$q"
        return try {
            postAudio(url, text, token(fresh))
        } catch (e: TalkHttp) {
            if (e.code == 401 && !fresh) {
                tokenValue = ""
                tokenUntil = 0
                postAudio(url, text, token(true))
            } else throw e
        }
    }

    private fun postAudio(url: String, text: String, bearer: String): ShortArray {
        val c = URL(url).openConnection() as HttpURLConnection
        c.requestMethod = "POST"
        c.connectTimeout = 15000
        c.readTimeout = 30000
        c.setRequestProperty("Authorization", "Bearer $bearer")
        c.setRequestProperty("Content-Type", "application/text")
        c.doOutput = true
        c.outputStream.use { it.write(text.toByteArray(Charsets.UTF_8)) }
        val code = c.responseCode
        if (code !in 200..299) {
            val err = c.errorStream?.bufferedReader()?.readText().orEmpty()
            throw TalkHttp(code, err)
        }
        val bytes = c.inputStream.use { it.readBytes() }
        if (bytes.size < 4) throw TalkFail("SaluteSpeech вернул пустой звук")
        val pcm = if (bytes[0] == 'R'.code.toByte() && bytes[1] == 'I'.code.toByte()) wavPcm(bytes) else rawPcm(bytes)
        if (pcm.isEmpty()) throw TalkFail("SaluteSpeech вернул пустой звук")
        return pcm
    }

    private fun token(fresh: Boolean = false): String {
        if (!fresh && tokenValue.isNotEmpty() && System.currentTimeMillis() < tokenUntil) return tokenValue
        val c = URL("https://ngw.devices.sberbank.ru:9443/api/v2/oauth").openConnection() as HttpURLConnection
        c.requestMethod = "POST"
        c.connectTimeout = 15000
        c.readTimeout = 20000
        c.setRequestProperty("Authorization", "Basic $authKey")
        c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded")
        c.setRequestProperty("Accept", "application/json")
        c.setRequestProperty("RqUID", UUID.randomUUID().toString())
        c.doOutput = true
        c.outputStream.use { it.write("scope=SALUTE_SPEECH_PERS".toByteArray()) }
        val code = c.responseCode
        val body = (if (code in 200..299) c.inputStream else c.errorStream)?.bufferedReader()?.readText().orEmpty()
        if (code !in 200..299) throw TalkHttp(code, body)
        val js = org.json.JSONObject(body)
        tokenValue = js.getString("access_token")
        val exp = js.optLong("expires_at", 0L)
        tokenUntil = if (exp > 0) exp - 60_000 else System.currentTimeMillis() + 25 * 60 * 1000
        return tokenValue
    }

    private fun readCache(voice: String, text: String): ShortArray? {
        val file = cacheFile(voice, text) ?: return null
        if (!file.isFile || file.length() < 4) return null
        val bytes = file.readBytes()
        val out = ShortArray(bytes.size / 2)
        ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(out)
        return out
    }

    private fun writeCache(voice: String, text: String, pcm: ShortArray) {
        if (text.length > 80) return
        val file = cacheFile(voice, text) ?: return
        val bytes = ByteArray(pcm.size * 2)
        ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().put(pcm)
        file.writeBytes(bytes)
    }

    private fun cacheFile(voice: String, text: String): File? {
        val dir = cacheDir ?: return null
        dir.mkdirs()
        val hash = MessageDigest.getInstance("SHA-256").digest("$voice\n$text".toByteArray())
            .joinToString("") { "%02x".format(it) }
        return File(dir, hash)
    }

    companion object {
        @Volatile private var tokenValue = ""
        @Volatile private var tokenUntil = 0L

        fun resample(src: ShortArray, from: Int, to: Int): ShortArray {
            if (src.isEmpty() || from == to) return src
            val n = (src.size.toLong() * to / from).toInt().coerceAtLeast(1)
            val out = ShortArray(n)
            for (i in 0 until n) {
                val x = i.toDouble() * (src.size - 1) / (n - 1).coerceAtLeast(1)
                val a = x.toInt()
                val b = (a + 1).coerceAtMost(src.size - 1)
                val f = x - a
                out[i] = (src[a] * (1 - f) + src[b] * f).toInt().toShort()
            }
            return out
        }

        private fun rawPcm(bytes: ByteArray): ShortArray {
            val n = bytes.size / 2
            val out = ShortArray(n)
            ByteBuffer.wrap(bytes, 0, n * 2).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(out)
            return out
        }

        private fun wavPcm(bytes: ByteArray): ShortArray {
            var at = 12
            while (at + 8 <= bytes.size) {
                val id = String(bytes, at, 4, Charsets.US_ASCII)
                val len = ByteBuffer.wrap(bytes, at + 4, 4).order(ByteOrder.LITTLE_ENDIAN).int
                if (id == "data") return rawPcm(bytes.copyOfRange(at + 8, (at + 8 + len).coerceAtMost(bytes.size)))
                at += 8 + len
            }
            return ShortArray(0)
        }
    }
}

fun saluteCache(ctx: Context): File = File(ctx.filesDir, "salute-cache")
