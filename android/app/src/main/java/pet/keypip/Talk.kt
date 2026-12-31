package pet.keypip

import android.content.Context
import android.media.AudioFormat
import android.os.Bundle
import android.speech.tts.TextToSpeech
import android.speech.tts.UtteranceProgressListener
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Close
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import org.json.JSONObject
import org.vosk.Model
import org.vosk.Recognizer
import java.io.File
import java.io.FileOutputStream
import java.net.HttpURLConnection
import java.net.URL
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Locale
import java.util.zip.ZipInputStream
import kotlin.concurrent.thread

data class Bubble(val mine: Boolean, val text: String)

class TalkSession(private val app: Context, private val hub: PipHub) {
    var status by mutableStateOf("Нажмите и держите, чтобы говорить")
        private set
    var error by mutableStateOf("")
        private set
    var modelNote by mutableStateOf("")
        private set
    var modelProgress by mutableStateOf(-1f)
        private set
    val bubbles = mutableStateListOf<Bubble>()
    private val up = Adpcm()
    private val pcm = ArrayList<Short>()
    private val history = ArrayList<Pair<String, String>>()
    private var tts: TextToSpeech? = null
    @Volatile private var gen = 0
    @Volatile private var working = false

    init {
        val saved = PipStore.history(app)
        history.addAll(saved)
        for ((role, text) in saved) bubbles.add(Bubble(role == "user", text))
    }

    private var vosk: Model? = null
    private var lastTalk = 0L
    private var idleWatch = false

    fun attach() {
        hub.onAudio = { pkt -> onUp(pkt) }
        hub.onTalkLine = { line -> onLine(line) }
        if (tts == null) tts = TextToSpeech(app) { status -> if (status == TextToSpeech.SUCCESS) tune(tts!!) }
        ensureModel()
    }

    fun watchIdle() {
        if (idleWatch) return
        idleWatch = true
        thread {
            while (idleWatch) {
                try { Thread.sleep(30_000) } catch (_: InterruptedException) { break }
                if (vosk != null && lastTalk > 0 && System.currentTimeMillis() - lastTalk > 10 * 60 * 1000L) {
                    vosk?.close()
                    vosk = null
                    hub.note("talk service: vosk unloaded after idle")
                }
            }
        }
    }

    fun detach() {
        hub.onAudio = null
        hub.onTalkLine = null
    }

    fun hold(on: Boolean) {
        if (hub.phase != Phase.Connected) {
            error = "Пип не на связи"
            return
        }
        hub.send(Protocol.op("ptt", mapOf("on" to if (on) "1" else "0")))
        status = if (on) "Слушаю" else "Распознаю"
    }

    private fun onLine(line: String) {
        if (!line.contains("\"t\":\"ptt\"")) return
        val ev = Protocol.strField(line, "ev")
        if (ev == "cancel" || ev == "start") {
            gen++
            working = false
            try { tts?.stop() } catch (_: Exception) {}
            up.reset()
            pcm.clear()
            if (ev == "start") {
                status = "Слушаю"
                error = ""
                lastTalk = System.currentTimeMillis()
                val bg = (app as? PipApp)?.uiVisible != true
                hub.note(if (bg) "talk service: ptt received in background" else "talk service: ptt received")
                val cfg = PipMind.cfg(app)
                val hour = java.util.Calendar.getInstance().get(java.util.Calendar.HOUR_OF_DAY)
                morningArmed = cfg.morning && PipMind.inMorning(hour, cfg.morningFrom, cfg.morningTo)
            }
        } else if (ev == "stop") {
            status = "Распознаю"
            val samples = pcm.toShortArray()
            val mine = gen
            thread { finish(samples, mine) }
            thread {
                Thread.sleep(12000)
                if (mine == gen && working) {
                    hub.note("разговор: таймаут")
                    gen++
                    miss(gen, "таймаут")
                }
            }
        }
    }

    private fun onUp(pkt: ByteArray) {
        if (pkt.size < 7 || pkt[0] != 'A'.code.toByte() || pkt[1].toInt() != 1) return
        val flags = pkt[4].toInt() and 0xff
        val n = (pkt[5].toInt() and 0xff) or ((pkt[6].toInt() and 0xff) shl 8)
        if (flags and 1 != 0) { up.reset(); pcm.clear() }
        if (n > 0 && 7 + n <= pkt.size) {
            val decoded = up.decode(pkt, 7, n)
            for (s in decoded) pcm.add(s)
        }
    }

    private fun finish(samples: ShortArray, mine: Int) {
        if (mine != gen) return
        working = true
        try {
            if (samples.size < 1600) {
                hub.note("разговор: короткая запись")
                miss(mine, "короткая запись")
                return
            }
            val said = recognize(samples)
            if (mine != gen) return
            if (said.isBlank()) {
                hub.note("разговор: пустое распознавание")
                miss(mine, "пустое распознавание")
                return
            }
            bubbles.add(Bubble(true, said))
            status = "Думаю"
            val key = Secret.load(app)
            val brain: Brain = if (key.isBlank()) DemoBrain() else GigaChatBrain(key, prefsBase(), app.getSharedPreferences("pip", Context.MODE_PRIVATE))
            val memoryOn = PipStore.enabled(app)
            val cfg = PipMind.cfg(app)
            PipSay.limit = if (cfg.story && said.contains("сказк")) 900 else cfg.replyMax
            if (brain is GigaChatBrain) brain.scene = scene() + "\n" + PipMemory.prompt(if (memoryOn) PipStore.facts(app) else emptyList(), memoryOn) + "\n" + PipMind.prompt(cfg) + summaryHint(cfg)
            val morning = takeMorning(cfg)
            val reply = if (morning != null) morningReply(brain, key, morning) else brain.answer(history, said)
            if (mine != gen) return
            val shown = PipSay.shown(reply.text).ifBlank { "Я слушаю." }
            val spoken = reply.speak.ifBlank { shown }
            if (brain is GigaChatBrain) hub.note("модель ${brain.lastModel}")
            history.add("user" to said)
            history.add("assistant" to shown)
            val kept = PipMemory.trimHistory(history)
            history.clear()
            history.addAll(kept)
            PipStore.saveHistory(app, history)
            if (memoryOn) PipStore.saveFacts(app, PipMemory.apply(PipStore.facts(app), reply.memory))
            bubbles.add(Bubble(false, shown))
            while (bubbles.size > PipMemory.HISTORY) bubbles.removeAt(0)
            status = "Пип говорит"
            val voice = speak(spoken)
            if (mine != gen) return
            stream(voice, mine)
            if (mine != gen) return
            hub.send(Protocol.op("say", mapOf("mood" to reply.mood, "gest" to reply.gesture)))
            if (morning == null) applyAction(reply.action, said, cfg)
            status = "Нажмите и держите, чтобы говорить"
        } catch (e: Exception) {
            if (mine != gen) return
            val why = talkWhy(e)
            hub.note("разговор: $why")
            fail(why)
        } finally {
            if (mine == gen) working = false
        }
    }

    private fun miss(mine: Int, why: String) {
        if (mine != gen) return
        working = true
        try {
            val line = "Не расслышал, скажи ещё раз"
            bubbles.add(Bubble(false, line))
            status = "Пип говорит"
            stream(speak(line), mine)
            if (mine == gen) hub.send(Protocol.op("say", mapOf("mood" to "sad", "gest" to "no")))
            if (mine == gen) status = "Нажмите и держите, чтобы говорить"
        } catch (e: Exception) {
            if (mine == gen) {
                hub.note("разговор: $why, ${talkWhy(e)}")
                fail(talkWhy(e))
            }
        } finally {
            if (mine == gen) working = false
        }
    }

    private fun fail(why: String) {
        error = why
        status = "Ошибка"
        hub.send(Protocol.op("oops"))
    }

    fun preview() {
        attach()
        thread {
            try {
                var wait = 0
                while (tts == null && wait < 30) { Thread.sleep(100); wait++ }
                Thread.sleep(400)
                status = "Пип говорит"
                stream(speak("Привет! Я Пип, я живу на твоих ключах. Возьмёшь меня гулять?"), gen)
                hub.send(Protocol.op("say", mapOf("mood" to "happy", "gest" to "yes")))
                status = "Нажмите и держите, чтобы говорить"
            } catch (e: Exception) {
                fail(talkWhy(e))
            }
        }
    }

    private fun scene(): String {
        val s = hub.state
        val w = hub.weather
        val hour = java.util.Calendar.getInstance().get(java.util.Calendar.HOUR_OF_DAY)
        val day = when (hour) {
            in 5..11 -> "утро"
            in 12..17 -> "день"
            in 18..22 -> "вечер"
            else -> "ночь"
        }
        val weather = if (w.temp != null && w.city.isNotBlank()) "Погода сейчас: ${w.city}, ${w.temp} градусов."
        else "Погода сейчас приложению неизвестна."
        val bat = if (s.bat < 0) "заряд неизвестен" else "заряд ${s.bat} процентов" + if (s.chg) ", идёт зарядка" else ""
        return "Сейчас у Пипа лицо ${s.mood}, шагов ${s.steps}, $bat, время суток: $day. $weather " +
            "Сытость, силы, веселье, любовь и желание гулять приложение с Пипа пока не получает, не выдумывай точные цифры. " +
            "Вплетай состояние иногда, не в каждом ответе. На вопрос о погоде отвечай настоящей погодой, если она известна."
    }

    private fun tune(engine: TextToSpeech) {
        val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
        engine.setPitch(prefs.getFloat("pip_pitch", 1.3f))
        engine.setSpeechRate(prefs.getFloat("pip_rate", 1.07f))
        val want = prefs.getString("pip_voice", null)
        val voices = try { engine.voices } catch (_: Exception) { null } ?: return
        val ru = voices.filter { it.locale.language == "ru" }
        val chosen = ru.firstOrNull { it.name == want } ?: ru
            .sortedWith(compareByDescending<android.speech.tts.Voice> { !it.isNetworkConnectionRequired }.thenByDescending { it.quality })
            .let { ranked ->
                ranked.firstOrNull { v ->
                    val n = (v.name + " " + (v.features?.joinToString(" ") ?: "")).lowercase()
                    n.contains("female") || n.contains("woman") || n.contains("girl") || n.contains("milena") || n.contains("alyona")
                } ?: ranked.firstOrNull()
            }
        if (chosen != null) engine.voice = chosen
    }

    private fun prefsBase(): String =
        app.getSharedPreferences("pip", Context.MODE_PRIVATE).getString("giga", null)?.ifBlank { null }
            ?: GigaUrl.DEFAULT

    private fun recognize(samples: ShortArray): String {
        val dir = File(app.filesDir, "vosk-model-small-ru")
        if (dir.isDirectory) {
            val model = vosk ?: Model(dir.absolutePath).also {
                vosk = it
                hub.note("talk service: vosk loaded")
            }
            lastTalk = System.currentTimeMillis()
            val rec = Recognizer(model, 16000f)
            val bytes = ByteArray(samples.size * 2)
            ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().put(samples)
            rec.acceptWaveForm(bytes, bytes.size)
            val text = JSONObject(rec.finalResult).optString("text")
            rec.close()
            if (text.isNotBlank()) return text
        }
        throw TalkFail(if (dir.isDirectory) "Не разобрал речь." else "Модель распознавания ещё не скачана.")
    }

    fun sayNow(text: String, quiet: Boolean) {
        thread {
            try {
                attach()
                val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
                val was = prefs.getFloat("pip_rate", 1.07f)
                if (quiet) prefs.edit().putFloat("pip_rate", 0.9f).apply()
                stream(speak(text), gen)
                if (quiet) prefs.edit().putFloat("pip_rate", was).apply()
            } catch (e: Exception) {
                hub.note("разговор: ${talkWhy(e)}")
            }
        }
    }

    fun proactive(text: String, mood: String) {
        if (hub.phase != Phase.Connected) return
        bubbles.add(Bubble(false, PipSay.shown(text)))
        sayNow(text, quiet = false)
        hub.send(Protocol.op("say", mapOf("mood" to mood, "gest" to "")))
    }

    private var morningArmed = false
    private var diaryWait = false
    private var game = ""
    private var score = 0

    private fun takeMorning(cfg: MindCfg): String? {
        if (!cfg.morning || !morningArmed) return null
        morningArmed = false
        val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
        val day = PipMind.dayKey()
        if (prefs.getString("nn_morning_day", "") == day) return null
        prefs.edit().putString("nn_morning_day", day).apply()
        val w = hub.weather
        val weather = if (w.temp != null) "Сейчас ${w.city}, ${w.temp} градусов." else "Погоду я пока не знаю."
        val notes = PipAlarms.all(app).joinToString(". ") { it.text }.ifBlank { "напоминаний на сегодня нет" }
        val diary = if (cfg.diary) PipDiary.yesterday(app)?.let { " Вчера ты говорил: $it." }.orEmpty() else ""
        hub.note("talk service: morning")
        return "Утреннее приветствие. $weather Цель на сегодня ${cfg.stepGoal} шагов. Напоминания: $notes.$diary Скажи это коротко, в своём характере, и добавь одну новую шутку."
    }

    private fun morningReply(brain: Brain, key: String, ask: String): Reply {
        if (key.isNotBlank()) {
            try {
                return brain.answer(emptyList(), ask)
            } catch (e: Exception) {
                hub.note("утро: ${talkWhy(e)}, шаблон")
            }
        } else hub.note("утро: нет ключа, шаблон")
        val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
        val used = prefs.getStringSet("nn_jokes", emptySet()).orEmpty().mapNotNull { it.toIntOrNull() }.toSet()
        val (at, next) = PipMind.nextJoke(used, (System.currentTimeMillis() % 97).toInt())
        prefs.edit().putStringSet("nn_jokes", next.map { it.toString() }.toSet()).apply()
        val body = ask.removePrefix("Утреннее приветствие. ").substringBefore(" Скажи это")
        return Reply("Доброе утро. $body ${PipMind.jokes[at]}", "happy", "yes")
    }

    private fun summaryHint(cfg: MindCfg): String {
        if (!cfg.summary) return ""
        val notes = PipNotesStore.peek(app)
        if (notes.isEmpty()) return ""
        return "\nПропущенные уведомления, без банков и кодов: " + notes.takeLast(8).joinToString("; ") { "${it.first}: ${it.second}" }
    }

    private fun applyAction(action: MindAction, said: String, cfg: MindCfg) {
        when (action.type) {
            "remind", "timer" -> if (cfg.reminders) {
                val at = PipMind.dueAt(action) ?: return
                val text = action.text.ifBlank { said }
                PipAlarms.add(app, at, text)
                hub.note("talk service: remind set")
            }
            "list_reminders" -> if (cfg.reminders) {
                val list = PipAlarms.all(app)
                val line = if (list.isEmpty()) "Напоминаний нет." else list.joinToString(". ") { it.text }
                proactive(line, "curious")
            }
            "cancel_reminder" -> if (cfg.reminders) PipAlarms.cancelMatch(app, action.text)
            "summary" -> if (cfg.summary) {
                val notes = PipNotesStore.take(app)
                val line = if (notes.isEmpty()) "Новых уведомлений нет." else notes.takeLast(5).joinToString(". ") { "${it.first}: ${it.second.ifBlank { it.third }}" }
                proactive(line, "curious")
            }
            "game" -> if (cfg.games) {
                game = action.game.ifBlank { "riddle" }
                score = 0
                hub.note("talk service: game $game")
            }
            "story" -> if (cfg.story) {
                hub.send(Protocol.op("sleep"))
                hub.note("talk service: story")
            }
            "diary" -> if (cfg.diary) {
                PipDiary.add(app, action.text.ifBlank { said })
                diaryWait = false
            }
            "media" -> if (cfg.phone) media(action.cmd)
            "volume" -> if (cfg.phone) volume(action.cmd.ifBlank { action.text })
            "find_phone" -> if (cfg.phone) findPhone()
        }
        if (cfg.diary && diaryWait && action.type.isBlank()) {
            PipDiary.add(app, said)
            diaryWait = false
        }
        if (cfg.games && game.isNotBlank() && said.contains("сдаюсь")) game = ""
    }

    private fun media(cmd: String) {
        val code = when (cmd) {
            "pause", "play" -> android.view.KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE
            "next" -> android.view.KeyEvent.KEYCODE_MEDIA_NEXT
            "prev", "previous" -> android.view.KeyEvent.KEYCODE_MEDIA_PREVIOUS
            else -> android.view.KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE
        }
        val audio = app.getSystemService(android.media.AudioManager::class.java)
        audio.dispatchMediaKeyEvent(android.view.KeyEvent(android.view.KeyEvent.ACTION_DOWN, code))
        audio.dispatchMediaKeyEvent(android.view.KeyEvent(android.view.KeyEvent.ACTION_UP, code))
    }

    private fun volume(cmd: String) {
        val audio = app.getSystemService(android.media.AudioManager::class.java)
        val dir = if (cmd.contains("down") || cmd.contains("тише")) android.media.AudioManager.ADJUST_LOWER else android.media.AudioManager.ADJUST_RAISE
        audio.adjustStreamVolume(android.media.AudioManager.STREAM_MUSIC, dir, android.media.AudioManager.FLAG_SHOW_UI)
    }

    private fun findPhone() {
        thread {
            try {
                val tone = android.media.RingtoneManager.getRingtone(app, android.media.RingtoneManager.getDefaultUri(android.media.RingtoneManager.TYPE_ALARM))
                if (android.os.Build.VERSION.SDK_INT >= 28) tone.isLooping = true
                tone.play()
                Thread.sleep(30_000)
                tone.stop()
            } catch (e: Exception) {
                hub.note("разговор: найти телефон ${e.javaClass.simpleName}")
            }
        }
    }

    fun speakAndPlay(kind: String) {
        var wait = 0
        while (tts == null && wait < 30) { Thread.sleep(100); wait++ }
        Thread.sleep(400)
        stream(speakAs(kind, "Привет! Я Пип, я живу на твоих ключах."), gen)
    }

    fun speakAs(kind: String, text: String): ShortArray {
        val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
        val was = prefs.getString("pip_salute_voice", SaluteVoice.FEMALE)
        prefs.edit().putString("pip_salute_voice", kind).apply()
        return try {
            speak(text)
        } finally {
            prefs.edit().putString("pip_salute_voice", was).apply()
        }
    }

    private fun speak(text: String): ShortArray {
        val salute = Secret.loadSalute(app)
        val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
        if (salute.isNotBlank()) {
            try {
                val voice = SaluteVoice.id(prefs.getString("pip_salute_voice", SaluteVoice.FEMALE))
                return SaluteSpeech(salute, saluteCache(app)).synth(text, voice)
            } catch (e: Exception) {
                hub.note("голос: ${talkWhy(e)}, запасной голос Android")
            }
        } else hub.note("голос: нет ключа SaluteSpeech, запасной голос Android")
        return speakAndroid(PipSay.shown(text))
    }

    private fun speakAndroid(text: String): ShortArray {
        val engine = tts ?: throw TalkFail("Голос Android ещё не готов.")
        engine.language = Locale("ru", "RU")
        tune(engine)
        val wav = File(app.cacheDir, "pip-reply.wav")
        val done = Object()
        var ok = false
        engine.setOnUtteranceProgressListener(object : UtteranceProgressListener() {
            override fun onStart(id: String?) {}
            override fun onDone(id: String?) { synchronized(done) { ok = true; done.notifyAll() } }
            @Deprecated("old") override fun onError(id: String?) { synchronized(done) { done.notifyAll() } }
        })
        val params = Bundle()
        engine.synthesizeToFile(text, params, wav, "pip")
        synchronized(done) { done.wait(20000) }
        if (!ok || !wav.isFile) throw TalkFail("Не удалось произнести ответ.")
        return resample(readWav(wav), 16000)
    }

    private fun stream(pcm16: ShortArray, mine: Int) {
        val enc = Adpcm()
        var seq = 0
        hub.sendAudio(audioPacket(2, seq++, 1, ByteArray(0)))
        var at = 0
        while (at < pcm16.size) {
            if (mine != gen) return
            val n = minOf(320, pcm16.size - at) and 1.inv()
            if (n <= 0) break
            val slice = pcm16.copyOfRange(at, at + n)
            hub.sendAudio(audioPacket(2, seq++, 0, enc.encode(slice)))
            at += n
            Thread.sleep(18)
        }
        if (mine == gen) hub.sendAudio(audioPacket(2, seq, 2, ByteArray(0)))
    }

    private fun ensureModel() {
        val dir = File(app.filesDir, "vosk-model-small-ru")
        if (dir.isDirectory) { modelNote = "Распознавание на телефоне готово"; return }
        thread {
            try {
                modelNote = "Скачиваю русскую модель распознавания"
                modelProgress = 0f
                val zip = File(app.cacheDir, "vosk-ru.zip")
                val c = URL("https://alphacephei.com/vosk/models/vosk-model-small-ru-0.22.zip").openConnection() as HttpURLConnection
                c.connectTimeout = 20000
                c.readTimeout = 30000
                val total = c.contentLength.coerceAtLeast(1)
                c.inputStream.use { input ->
                    FileOutputStream(zip).use { out ->
                        val buf = ByteArray(32 * 1024)
                        var got = 0
                        while (true) {
                            val n = input.read(buf)
                            if (n < 0) break
                            out.write(buf, 0, n)
                            got += n
                            modelProgress = got.toFloat() / total
                        }
                    }
                }
                unzip(zip, app.filesDir)
                zip.delete()
                val unpacked = app.filesDir.listFiles()?.firstOrNull { it.isDirectory && it.name.startsWith("vosk-model-small-ru") }
                if (unpacked != null && unpacked.name != dir.name) unpacked.renameTo(dir)
                modelProgress = -1f
                modelNote = if (dir.isDirectory) "Распознавание на телефоне готово" else "Модель скачалась, но папка не нашлась"
            } catch (_: Exception) {
                modelProgress = -1f
                modelNote = "Модель не скачалась. Нужен интернет при первом запуске."
            }
        }
    }

    private fun unzip(zip: File, dest: File) {
        ZipInputStream(zip.inputStream()).use { z ->
            while (true) {
                val e = z.nextEntry ?: break
                val out = File(dest, e.name)
                if (e.isDirectory) out.mkdirs()
                else {
                    out.parentFile?.mkdirs()
                    out.outputStream().use { z.copyTo(it) }
                }
            }
        }
    }
}

private fun readWav(file: File): Pair<Int, ShortArray> {
    val bytes = file.readBytes()
    if (bytes.size < 44) return 16000 to ShortArray(0)
    val rate = ByteBuffer.wrap(bytes, 24, 4).order(ByteOrder.LITTLE_ENDIAN).int
    var at = 12
    var dataAt = 44
    var dataLen = bytes.size - 44
    while (at + 8 <= bytes.size) {
        val id = String(bytes, at, 4)
        val len = ByteBuffer.wrap(bytes, at + 4, 4).order(ByteOrder.LITTLE_ENDIAN).int
        if (id == "data") { dataAt = at + 8; dataLen = len; break }
        at += 8 + len
    }
    val n = (dataLen / 2).coerceAtMost((bytes.size - dataAt) / 2)
    val pcm = ShortArray(n)
    ByteBuffer.wrap(bytes, dataAt, n * 2).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(pcm)
    return rate to pcm
}

private fun resample(src: Pair<Int, ShortArray>, want: Int): ShortArray {
    val (rate, pcm) = src
    if (rate == want || pcm.isEmpty()) return pcm
    val n = (pcm.size.toLong() * want / rate).toInt().coerceAtLeast(1)
    val out = ShortArray(n)
    for (i in 0 until n) {
        val x = i.toDouble() * (pcm.size - 1) / (n - 1).coerceAtLeast(1)
        val a = x.toInt()
        val b = (a + 1).coerceAtMost(pcm.size - 1)
        val f = x - a
        out[i] = (pcm[a] * (1 - f) + pcm[b] * f).toInt().toShort()
    }
    return out
}

@Composable
fun TalkScreen(hub: PipHub) {
    val ctx = LocalContext.current
    val session = (ctx.applicationContext as? PipApp)?.talk ?: remember { TalkSession(ctx.applicationContext, hub) }
    var tick by remember { mutableStateOf(0) }
    DisposableEffect(session) {
        val prev = hub.heard
        hub.heard = { st -> tick++; prev(st) }
        onDispose { hub.heard = prev }
    }
    Screen("Разговор") {
        if (tick >= 0) Text(session.status, color = Acc, style = MaterialTheme.typography.titleMedium)
        if (session.modelNote.isNotBlank()) Text(session.modelNote, color = Dim, modifier = Modifier.padding(top = 6.dp))
        if (session.modelProgress >= 0f) LinearProgressIndicator(progress = { session.modelProgress }, modifier = Modifier.fillMaxWidth().padding(top = 6.dp))
        if (session.error.isNotBlank()) Text(session.error, color = Acc, modifier = Modifier.padding(top = 6.dp))
        Column(Modifier.fillMaxWidth().padding(top = 8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            session.bubbles.forEach { b ->
                Row(Modifier.fillMaxWidth(), horizontalArrangement = if (b.mine) Arrangement.End else Arrangement.Start) {
                    Text(
                        b.text,
                        color = Ink,
                        modifier = Modifier.clip(RoundedCornerShape(16.dp)).background(if (b.mine) Acc.copy(alpha = 0.35f) else Card).padding(12.dp),
                    )
                }
            }
        }
        Spacer(Modifier.height(12.dp))
        Button(
            onClick = {},
            modifier = Modifier.fillMaxWidth().pointerInput(Unit) {
                detectTapGestures(onPress = {
                    session.hold(true)
                    tryAwaitRelease()
                    session.hold(false)
                })
            },
        ) { Text("Держите, чтобы говорить") }
    }
}

@Composable
fun TalkSettings() {
    val ctx = LocalContext.current
    val prefs = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
    var key by remember { mutableStateOf("") }
    var base by remember { mutableStateOf(GigaUrl.migrate(prefs.getString("giga", GigaUrl.DEFAULT))) }
    var saved by remember { mutableStateOf(Secret.load(ctx)) }
    var hint by remember { mutableStateOf("") }
    var check by remember { mutableStateOf("") }
    var modelPick by remember { mutableStateOf(prefs.getString("giga_model", "auto") ?: "auto") }
    var modelList by remember { mutableStateOf(prefs.getString("giga_models", null)?.let { GigaChatBrain.parseModels(it) } ?: emptyList()) }
    val shownModel = if (modelList.isEmpty()) "модель ещё не запрошена" else GigaPick.pick(modelList, modelPick)
    CardBox {
        Text("Разговор", style = MaterialTheme.typography.titleMedium)
        if (saved.isNotBlank()) {
            Row(Modifier.padding(top = 8.dp), verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
                Box(Modifier.size(10.dp).clip(CircleShape).background(Color(0xFF3DDC84)))
                Text("Ключ подключён", color = Ink, modifier = Modifier.padding(start = 8.dp))
            }
            Text(GigaKey.mask(saved), color = Dim, modifier = Modifier.padding(top = 4.dp))
            GigaKey.clientId(saved)?.let { Text("Client ID $it", color = Dim, modifier = Modifier.padding(top = 2.dp)) }
            val at = Secret.savedAt(ctx)
            if (at > 0) Text(
                "Сохранён " + java.text.SimpleDateFormat("d MMMM yyyy, HH:mm", java.util.Locale("ru")).format(java.util.Date(at)),
                color = Dim,
                modifier = Modifier.padding(top = 2.dp),
            )
        } else {
            Text("Ключа нет: ответы будут учебные, без сети", color = Dim, modifier = Modifier.padding(top = 6.dp))
        }
        OutlinedTextField(key, { key = it }, label = { Text("Ключ авторизации GigaChat") }, modifier = Modifier.fillMaxWidth().padding(top = 8.dp), singleLine = true)
        OutlinedTextField(base, { base = it }, label = { Text("Адрес сервера") }, modifier = Modifier.fillMaxWidth().padding(top = 8.dp), singleLine = true)
        if (hint.isNotBlank()) Text(hint, color = Acc, modifier = Modifier.padding(top = 6.dp))
        if (check.isNotBlank()) Text(check, color = Ink, modifier = Modifier.padding(top = 6.dp))
        Text("Модель: $shownModel", color = Dim, modifier = Modifier.padding(top = 8.dp))
        AccButton(if (modelPick == "auto") "Авто, Lite" else "Авто") {
            modelPick = "auto"
            prefs.edit().putString("giga_model", "auto").apply()
        }
        GigaPick.chat(modelList).forEach { m ->
            AccButton(if (modelPick == m.id) "Сейчас ${m.id}" else m.id) {
                modelPick = m.id
                prefs.edit().putString("giga_model", m.id).apply()
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Сохранить ключ") {
            val why = GigaKey.problem(key)
            if (why != null) hint = why
            else {
            val clean = GigaKey.clean(key)
            Secret.save(ctx, clean)
            prefs.edit().putString("giga", GigaUrl.migrate(base)).apply()
            key = ""
            hint = ""
            check = ""
            saved = Secret.load(ctx)
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Проверить ключ") {
            val current = Secret.load(ctx)
            if (current.isBlank()) check = "Сначала сохраните ключ"
            else {
            check = "Проверяю…"
            thread {
                val result = try {
                    val brain = GigaChatBrain(current, GigaUrl.migrate(base), prefs)
                    val result = brain.check()
                    android.os.Handler(android.os.Looper.getMainLooper()).post {
                        modelList = brain.models(force = false)
                    }
                    result
                } catch (e: Exception) { talkWhy(e) }
                android.os.Handler(android.os.Looper.getMainLooper()).post { check = result }
            }
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Удалить ключ") {
            Secret.clear(ctx)
            saved = ""
            check = ""
            hint = ""
        }
    }
    SaluteSettings()
    VoiceSettings()
    MemorySettings()
}

@Composable
fun SaluteSettings() {
    val ctx = LocalContext.current
    val prefs = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
    val hub = (ctx.applicationContext as? PipApp)?.hub
    var key by remember { mutableStateOf("") }
    var saved by remember { mutableStateOf(Secret.loadSalute(ctx)) }
    var hint by remember { mutableStateOf("") }
    var check by remember { mutableStateOf("") }
    var voice by remember { mutableStateOf(prefs.getString("pip_salute_voice", SaluteVoice.FEMALE) ?: SaluteVoice.FEMALE) }
    CardBox {
        Text("Голос SaluteSpeech", style = MaterialTheme.typography.titleMedium)
        if (saved.isNotBlank()) {
            Row(Modifier.padding(top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.size(10.dp).clip(CircleShape).background(Color(0xFF3DDC84)))
                Text("Ключ SaluteSpeech подключён", color = Ink, modifier = Modifier.padding(start = 8.dp))
            }
            Text(GigaKey.mask(saved), color = Dim, modifier = Modifier.padding(top = 4.dp))
            GigaKey.clientId(saved)?.let { Text("Client ID $it", color = Dim, modifier = Modifier.padding(top = 2.dp)) }
            val at = Secret.saluteAt(ctx)
            if (at > 0) Text(
                "Сохранён " + java.text.SimpleDateFormat("d MMMM yyyy, HH:mm", java.util.Locale("ru")).format(java.util.Date(at)),
                color = Dim,
                modifier = Modifier.padding(top = 2.dp),
            )
        } else {
            Text("Ключа нет: Пип говорит запасным голосом Android", color = Dim, modifier = Modifier.padding(top = 6.dp))
        }
        OutlinedTextField(key, { key = it }, label = { Text("Ключ авторизации SaluteSpeech") }, modifier = Modifier.fillMaxWidth().padding(top = 8.dp), singleLine = true)
        if (hint.isNotBlank()) Text(hint, color = Acc, modifier = Modifier.padding(top = 6.dp))
        if (check.isNotBlank()) Text(check, color = Ink, modifier = Modifier.padding(top = 6.dp))
        Spacer(Modifier.height(8.dp))
        AccButton("Сохранить ключ SaluteSpeech") {
            val clean = GigaKey.clean(key)
            if (clean.isBlank() || GigaKey.clientId(clean) == null) hint = "Нужен «Ключ авторизации» из проекта SaluteSpeech API в Studio, а не Client ID."
            else {
                Secret.saveSalute(ctx, clean)
                key = ""
                hint = ""
                check = ""
                saved = Secret.loadSalute(ctx)
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Проверить ключ SaluteSpeech") {
            val current = Secret.loadSalute(ctx)
            if (current.isBlank()) check = "Сначала сохраните ключ"
            else {
                check = "Проверяю…"
                thread {
                    val result = try { SaluteSpeech(current).check() } catch (e: Exception) { talkWhy(e) }
                    android.os.Handler(android.os.Looper.getMainLooper()).post { check = result }
                }
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Удалить ключ SaluteSpeech") {
            Secret.clearSalute(ctx)
            saved = ""
            check = ""
            hint = ""
        }
        Text("Голос Пипа", color = Dim, modifier = Modifier.padding(top = 12.dp))
        listOf(SaluteVoice.FEMALE, SaluteVoice.NEUTRAL, SaluteVoice.MALE).forEach { kind ->
            AccButton(if (voice == kind) "Сейчас ${SaluteVoice.label(kind)}" else SaluteVoice.label(kind)) {
                voice = kind
                prefs.edit().putString("pip_salute_voice", kind).apply()
            }
            Spacer(Modifier.height(8.dp))
            AccButton("Послушать: ${SaluteVoice.label(kind)}") {
                if (hub != null) thread {
                    val session = (ctx.applicationContext as? PipApp)?.talk ?: TalkSession(ctx.applicationContext, hub)
                    session.attach()
                    try {
                        session.speakAndPlay(kind)
                    } catch (_: Exception) {
                    }
                }
            }
            Spacer(Modifier.height(8.dp))
        }
    }
}

@Composable
fun MemorySettings() {
    val ctx = LocalContext.current
    var on by remember { mutableStateOf(PipStore.enabled(ctx)) }
    val facts = remember { mutableStateListOf<String>().also { it.addAll(PipStore.facts(ctx)) } }
    var askFacts by remember { mutableStateOf(false) }
    var askHistory by remember { mutableStateOf(false) }
    CardBox {
        Text("Память Пипа", style = MaterialTheme.typography.titleMedium)
        Row(Modifier.fillMaxWidth().padding(top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Text("Память", color = Ink, modifier = Modifier.weight(1f))
            Switch(on, {
                on = it
                PipStore.setEnabled(ctx, it)
            })
        }
        Text(
            if (on) "Пип помнит факты о хозяине и прошлые реплики. Факты хранятся только на телефоне."
            else "Память выключена: новые факты не записываются, старые Пипу не читаются.",
            color = Dim,
            modifier = Modifier.padding(top = 6.dp),
        )
        if (facts.isEmpty()) Text("Пока ничего не запомнено.", color = Dim, modifier = Modifier.padding(top = 8.dp))
        facts.toList().forEach { fact ->
            FactRow(fact) {
                facts.remove(fact)
                PipStore.saveFacts(ctx, facts)
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Очистить память") { askFacts = true }
        Spacer(Modifier.height(8.dp))
        AccButton("Очистить историю") { askHistory = true }
    }
    if (askFacts) AlertDialog(
        onDismissRequest = { askFacts = false },
        title = { Text("Очистить память?") },
        text = { Text("Пип забудет все факты о хозяине.") },
        confirmButton = {
            TextButton({
                facts.clear()
                PipStore.clearFacts(ctx)
                askFacts = false
            }) { Text("Очистить") }
        },
        dismissButton = { TextButton({ askFacts = false }) { Text("Отмена") } },
    )
    if (askHistory) AlertDialog(
        onDismissRequest = { askHistory = false },
        title = { Text("Очистить историю?") },
        text = { Text("Прошлые реплики разговора будут стёрты.") },
        confirmButton = {
            TextButton({
                PipStore.clearHistory(ctx)
                askHistory = false
            }) { Text("Очистить") }
        },
        dismissButton = { TextButton({ askHistory = false }) { Text("Отмена") } },
    )
}

@Composable
private fun FactRow(text: String, onDelete: () -> Unit) {
    var dx by remember { mutableFloatStateOf(0f) }
    Row(
        Modifier.fillMaxWidth().padding(top = 6.dp).pointerInput(text) {
            detectHorizontalDragGestures(
                onDragEnd = {
                    if (dx < -80f) onDelete()
                    dx = 0f
                },
                onHorizontalDrag = { _, amount -> dx += amount },
            )
        },
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(text, color = Ink, modifier = Modifier.weight(1f))
        IconButton(onDelete) { Icon(Icons.Filled.Close, contentDescription = "удалить факт") }
    }
}

@Composable
fun VoiceSettings() {
    val ctx = LocalContext.current
    val prefs = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
    val hub = (ctx.applicationContext as? PipApp)?.hub
    var pitch by remember { mutableStateOf(prefs.getFloat("pip_pitch", 1.3f)) }
    var rate by remember { mutableStateOf(prefs.getFloat("pip_rate", 1.07f)) }
    var voice by remember { mutableStateOf(prefs.getString("pip_voice", "") ?: "") }
    var voices by remember { mutableStateOf(listOf<String>()) }
    var hint by remember { mutableStateOf("") }
    DisposableEffect(Unit) {
        var engine: TextToSpeech? = null
        engine = TextToSpeech(ctx) { status ->
            if (status != TextToSpeech.SUCCESS) { hint = "Голосовой движок не запустился."; return@TextToSpeech }
            val ru = try { engine?.voices?.filter { it.locale.language == "ru" }.orEmpty() } catch (_: Exception) { emptyList() }
            voices = ru.map { it.name }
            hint = if (ru.isEmpty()) "Русского голоса нет. Установите голосовой пакет в настройках синтеза речи телефона."
            else if (ru.none { !it.isNetworkConnectionRequired }) "Есть только сетевой русский голос. Для речи без сети установите голосовой пакет."
            else ""
        }
        onDispose { engine?.shutdown() }
    }
    CardBox {
        Text("Голос Пипа", style = MaterialTheme.typography.titleMedium)
        Text("Высота ${"%.2f".format(pitch)}, скорость ${"%.2f".format(rate)}", color = Dim, modifier = Modifier.padding(top = 6.dp))
        androidx.compose.material3.Slider(pitch, { pitch = it; prefs.edit().putFloat("pip_pitch", it).apply() }, valueRange = 0.8f..1.6f)
        androidx.compose.material3.Slider(rate, { rate = it; prefs.edit().putFloat("pip_rate", it).apply() }, valueRange = 0.8f..1.3f)
        if (hint.isNotBlank()) Text(hint, color = Acc, modifier = Modifier.padding(top = 6.dp))
        voices.forEach { name ->
            AccButton(if (voice == name) "Сейчас $name" else name) {
                voice = name
                prefs.edit().putString("pip_voice", name).apply()
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Послушать") {
            if (hub != null) ((ctx.applicationContext as? PipApp)?.talk ?: TalkSession(ctx.applicationContext, hub)).preview()
        }
    }
}
