package pet.keypip

import android.content.Context
import com.k2fsa.sherpa.onnx.OfflineTts
import com.k2fsa.sherpa.onnx.OfflineTtsConfig
import com.k2fsa.sherpa.onnx.OfflineTtsModelConfig
import com.k2fsa.sherpa.onnx.OfflineTtsVitsModelConfig
import org.apache.commons.compress.archivers.tar.TarArchiveInputStream
import org.apache.commons.compress.compressors.bzip2.BZip2CompressorInputStream
import org.json.JSONObject
import java.io.BufferedInputStream
import java.io.File
import java.io.FileOutputStream
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

data class PipVoice(
    val id: String,
    val title: String,
    val note: String,
    val kind: String,
    val archive: String,
    val sha256: String,
    val bytes: Long,
    val speed: Float = 1f,
    val pitch: Float = 1f,
    val natasha: Boolean = false,
)

object PiperVoices {
    const val PREF = "pip_piper_voice"
    val all = listOf(
        PipVoice("natasha", "Наташа", "звонкий женский", "женский", "", "e8b6fda373e043e0e45d806c92eb782aec3b92e7c04633f44eecde6cd9538b7e", 63221984, natasha = true),
        PipVoice("irina", "Ирина", "тёплый женский", "женский", "vits-piper-ru_RU-irina-medium.tar.bz2", "1fc0f54e5e084fe287c07909f2f6e0ba6d857864cf800e3ab80286a4e8233008", 67153308),
        PipVoice("dmitri", "Дмитрий", "нейтральный", "нейтральный", "vits-piper-ru_RU-dmitri-medium.tar.bz2", "c86d0803737de13d441923ff3b3f309482fab8d7af3ec85949942809eb9a3660", 67188551, speed = 1.02f, pitch = 1.06f),
        PipVoice("denis", "Денис", "мужской", "мужской", "vits-piper-ru_RU-denis-medium.tar.bz2", "efa4c18e0b5e32b81d1b6df36b9d312831e5d545200e27848ef926a4cd930300", 67190991),
        PipVoice("ruslan", "Руслан", "низкий мужской", "мужской", "vits-piper-ru_RU-ruslan-medium.tar.bz2", "0690b1cad01f86e8db9ba988af24898bdc1af774e23cb2e46b9c730269b6fd83", 67210684),
    )

    fun chosen(ctx: Context): PipVoice {
        val id = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getString(PREF, "natasha")
        return all.firstOrNull { it.id == id } ?: all.first()
    }

    fun dir(ctx: Context, voice: PipVoice) = File(ctx.filesDir, "piper/${voice.id}")
    fun espeak(ctx: Context) = File(ctx.filesDir, "piper/espeak-ng-data")

    fun ready(ctx: Context, voice: PipVoice): Boolean {
        val dir = dir(ctx, voice)
        val onnx = dir.listFiles()?.firstOrNull { it.name.endsWith(".onnx") && it.length() > 1_000_000 }
        val tokens = File(dir, "tokens.txt")
        if (tokens.isFile) PiperTokens.repair(tokens)
        return onnx != null && tokens.isFile && espeak(ctx).isDirectory
    }
}

/** sherpa-onnx принимает в tokens.txt только односимвольные фонемы. Составные ключи Piper (`aɪ`) роняют процесс через exit. */
object PiperTokens {
    fun keep(key: String): Boolean = key != "\n" && key.codePointCount(0, key.length) == 1

    fun repair(file: File) {
        val lines = file.readLines()
        val kept = lines.filter { line ->
            val cut = line.lastIndexOf(' ')
            if (cut <= 0) return@filter false
            val key = line.substring(0, cut)
            val id = line.substring(cut + 1)
            keep(key) && id.toIntOrNull() != null
        }
        if (kept.size != lines.size) file.writeText(kept.joinToString("\n", postfix = "\n"))
    }
}

class PiperEngine(private val app: Context) {
    private var tts: OfflineTts? = null
    private var loaded = ""

    fun synth(text: String, voice: PipVoice, speed: Float): ShortArray {
        val engine = load(voice)
        val audio = engine.generate(text, 0, (speed * voice.speed).coerceIn(0.6f, 1.6f))
        val pcm = ShortArray(audio.samples.size) { i ->
            (audio.samples[i] * 32767f).toInt().coerceIn(-32768, 32767).toShort()
        }
        val pitched = if (voice.pitch == 1f) pcm else pitch(pcm, voice.pitch)
        return resample(audio.sampleRate, pitched, 16000)
    }

    fun release() {
        try { tts?.release() } catch (_: Throwable) {}
        tts = null
        loaded = ""
    }

    private fun load(voice: PipVoice): OfflineTts {
        if (tts != null && loaded == voice.id) return tts!!
        release()
        if (!PiperVoices.ready(app, voice)) throw TalkFail("Голос ещё не скачан")
        val dir = PiperVoices.dir(app, voice)
        PiperTokens.repair(File(dir, "tokens.txt"))
        val onnx = dir.listFiles()!!.first { it.name.endsWith(".onnx") && it.length() > 1_000_000 }
        val vits = OfflineTtsVitsModelConfig(
            model = onnx.absolutePath,
            lexicon = "",
            tokens = File(dir, "tokens.txt").absolutePath,
            dataDir = PiperVoices.espeak(app).absolutePath,
            dictDir = "",
            noiseScale = 0.667f,
            noiseScaleW = 0.8f,
            lengthScale = 1f,
        )
        val model = OfflineTtsModelConfig(
            vits = vits,
            matcha = com.k2fsa.sherpa.onnx.OfflineTtsMatchaModelConfig(),
            kokoro = com.k2fsa.sherpa.onnx.OfflineTtsKokoroModelConfig(),
            zipvoice = com.k2fsa.sherpa.onnx.OfflineTtsZipVoiceModelConfig(),
            kitten = com.k2fsa.sherpa.onnx.OfflineTtsKittenModelConfig(),
            pocket = com.k2fsa.sherpa.onnx.OfflineTtsPocketModelConfig(),
            supertonic = com.k2fsa.sherpa.onnx.OfflineTtsSupertonicModelConfig(),
            numThreads = 2,
            debug = false,
            provider = "cpu",
        )
        val config = OfflineTtsConfig(model, "", "", 1, 0.2f)
        tts = OfflineTts(null, config)
        loaded = voice.id
        return tts!!
    }

    companion object {
        fun sentences(text: String): List<String> {
            val parts = text.split(Regex("(?<=[.!?…])\\s+")).map { it.trim() }.filter { it.isNotEmpty() }
            return parts.ifEmpty { listOf(text.trim()) }.filter { it.isNotEmpty() }
        }

        fun download(ctx: Context, voice: PipVoice, progress: (Float) -> Unit) {
            if (voice.natasha) downloadNatasha(ctx, progress) else downloadArchive(ctx, voice, progress)
            if (!PiperVoices.espeak(ctx).isDirectory) throw TalkFail("Нет данных произношения")
        }

        private fun downloadArchive(ctx: Context, voice: PipVoice, progress: (Float) -> Unit) {
            val url = "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/${voice.archive}"
            val archive = File(ctx.cacheDir, voice.archive)
            fetch(url, archive, voice.bytes, progress)
            if (sha256(archive) != voice.sha256) {
                archive.delete()
                throw TalkFail("Контрольная сумма голоса не сошлась")
            }
            val dest = PiperVoices.dir(ctx, voice)
            dest.mkdirs()
            untar(archive, dest, ctx)
            archive.delete()
        }

        private fun downloadNatasha(ctx: Context, progress: (Float) -> Unit) {
            val voice = PiperVoices.all.first { it.natasha }
            val dir = PiperVoices.dir(ctx, voice)
            dir.mkdirs()
            val onnx = File(dir, "ru_RU-natasha-medium.onnx")
            val json = File(ctx.cacheDir, "natasha.onnx.json")
            fetch("https://huggingface.co/rhasspy/piper-voices/resolve/main/ru/ru_RU/natasha/medium/ru_RU-natasha-medium.onnx", onnx, voice.bytes, progress)
            if (sha256(onnx) != voice.sha256) {
                onnx.delete()
                throw TalkFail("Контрольная сумма голоса не сошлась")
            }
            fetch("https://huggingface.co/rhasspy/piper-voices/resolve/main/ru/ru_RU/natasha/medium/ru_RU-natasha-medium.onnx.json", json, 6205, {})
            val config = JSONObject(json.readText())
            writeTokens(config, File(dir, "tokens.txt"))
            stamp(onnx, config)
            json.delete()
            if (!PiperVoices.espeak(ctx).isDirectory) {
                val irina = PiperVoices.all.first { it.id == "irina" }
                downloadArchive(ctx, irina) { }
            }
        }

        private fun fetch(url: String, dest: File, expect: Long, progress: (Float) -> Unit) {
            val c = URL(url).openConnection() as HttpURLConnection
            c.instanceFollowRedirects = true
            c.connectTimeout = 20000
            c.readTimeout = 30000
            c.connect()
            if (c.responseCode !in 200..299) throw TalkFail("Голос не скачался (${c.responseCode})")
            val total = c.contentLength.toLong().takeIf { it > 0 } ?: expect
            dest.parentFile?.mkdirs()
            c.inputStream.use { input ->
                FileOutputStream(dest).use { out ->
                    val buf = ByteArray(32 * 1024)
                    var got = 0L
                    while (true) {
                        val n = input.read(buf)
                        if (n < 0) break
                        out.write(buf, 0, n)
                        got += n
                        if (total > 0) progress((got.toFloat() / total).coerceIn(0f, 1f))
                    }
                }
            }
            c.disconnect()
        }

        private fun untar(archive: File, dest: File, ctx: Context) {
            TarArchiveInputStream(BZip2CompressorInputStream(BufferedInputStream(archive.inputStream()))).use { tar ->
                while (true) {
                    val e = tar.nextEntry ?: break
                    val name = e.name.substringAfter('/')
                    if (name.isBlank()) continue
                    val out = if (name.startsWith("espeak-ng-data")) File(ctx.filesDir, "piper/$name") else File(dest, name)
                    if (e.isDirectory) out.mkdirs()
                    else {
                        out.parentFile?.mkdirs()
                        out.outputStream().use { tar.copyTo(it) }
                    }
                }
            }
        }

        private fun writeTokens(config: JSONObject, dest: File) {
            val map = config.getJSONObject("phoneme_id_map")
            dest.bufferedWriter().use { out ->
                val keys = map.keys()
                while (keys.hasNext()) {
                    val key = keys.next()
                    if (!PiperTokens.keep(key)) continue
                    val id = map.get(key).let { if (it is org.json.JSONArray) it.getInt(0) else (it as Number).toInt() }
                    out.write("$key $id\n")
                }
            }
        }

        private fun stamp(onnx: File, config: JSONObject) {
            val rate = config.getJSONObject("audio").optInt("sample_rate", 22050).let { if (it == 22500) 22050 else it }
            val voice = config.optJSONObject("espeak")?.optString("voice").orEmpty().ifBlank { "ru" }
            val speakers = config.optInt("num_speakers", 1)
            val meta = listOf(
                "model_type" to "vits",
                "comment" to "piper",
                "language" to "Russian",
                "voice" to voice,
                "version" to "1",
                "has_espeak" to "1",
                "has_g2pw" to "0",
                "n_speakers" to speakers.toString(),
                "sample_rate" to rate.toString(),
            )
            val extra = java.io.ByteArrayOutputStream()
            for ((k, v) in meta) {
                val entry = java.io.ByteArrayOutputStream()
                writeStr(entry, 1, k)
                writeStr(entry, 2, v)
                val body = entry.toByteArray()
                extra.write(0x72)
                writeVarint(extra, body.size)
                extra.write(body)
            }
            onnx.appendBytes(extra.toByteArray())
        }

        private fun writeStr(out: java.io.ByteArrayOutputStream, field: Int, value: String) {
            val bytes = value.toByteArray(Charsets.UTF_8)
            out.write((field shl 3) or 2)
            writeVarint(out, bytes.size)
            out.write(bytes)
        }

        private fun writeVarint(out: java.io.ByteArrayOutputStream, value: Int) {
            var v = value
            while (v >= 0x80) {
                out.write((v and 0x7f) or 0x80)
                v = v ushr 7
            }
            out.write(v)
        }

        fun sha256(file: File): String {
            val md = MessageDigest.getInstance("SHA-256")
            file.inputStream().use { input ->
                val buf = ByteArray(32 * 1024)
                while (true) {
                    val n = input.read(buf)
                    if (n < 0) break
                    md.update(buf, 0, n)
                }
            }
            return md.digest().joinToString("") { "%02x".format(it) }
        }

        private fun resample(rate: Int, pcm: ShortArray, want: Int): ShortArray {
            if (rate == want || pcm.isEmpty()) return pcm
            val n = (pcm.size.toLong() * want / rate).toInt().coerceAtLeast(1)
            val out = ShortArray(n)
            for (i in 0 until n) {
                val x = i.toDouble() * (pcm.size - 1) / (n - 1).coerceAtLeast(1)
                val a = x.toInt()
                val b = (a + 1).coerceAtMost(pcm.size - 1)
                val f = (x - a).toFloat()
                out[i] = (pcm[a] * (1 - f) + pcm[b] * f).toInt().toShort()
            }
            return out
        }

        private fun pitch(pcm: ShortArray, factor: Float): ShortArray {
            if (pcm.isEmpty() || factor == 1f) return pcm
            val n = (pcm.size / factor).toInt().coerceAtLeast(1)
            val out = ShortArray(n)
            for (i in 0 until n) {
                val x = i * factor
                val a = x.toInt().coerceAtMost(pcm.size - 1)
                val b = (a + 1).coerceAtMost(pcm.size - 1)
                val f = x - a
                out[i] = (pcm[a] * (1 - f) + pcm[b] * f).toInt().toShort()
            }
            return out
        }
    }
}
