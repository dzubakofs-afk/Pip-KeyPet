package pet.keypip

import org.json.JSONArray
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.util.UUID

data class Reply(
    val text: String,
    val mood: String,
    val gesture: String = "",
    val memory: MemoryDelta = MemoryDelta(),
    val speak: String = text,
    val action: MindAction = MindAction(),
)

interface Brain {
    fun answer(history: List<Pair<String, String>>, user: String): Reply
}

class DemoBrain : Brain {
    private val lines = listOf(
        Reply("Я тут, на связке. Говори ещё.", "happy"),
        Reply("Слышу тебя. Сегодня хороший день, чтобы моргнуть.", "curious"),
        Reply("Понял. Я маленький, но внимательный.", "content"),
    )
    private var n = 0
    override fun answer(history: List<Pair<String, String>>, user: String): Reply {
        val r = lines[n % lines.size]
        n++
        return r
    }
}

class GigaChatBrain(
    private val authKey: String,
    private val base: String,
    private val prefs: android.content.SharedPreferences? = null,
) : Brain {
    private var token = ""
    private var tokenUntil = 0L
    var lastModel = ""
        private set

    var scene = ""

    override fun answer(history: List<Pair<String, String>>, user: String): Reply {
        val messages = JSONArray()
        val prompt = if (scene.isBlank()) SYSTEM else SYSTEM + "\n" + scene
        messages.put(JSONObject().put("role", "system").put("content", prompt))
        for ((role, text) in history.takeLast(PipMemory.SEND)) messages.put(JSONObject().put("role", role).put("content", text))
        messages.put(JSONObject().put("role", "user").put("content", user))
        val url = GigaUrl.chat(base)
        val raw = try {
            chat(url, messages, fresh = false)
        } catch (e: TalkHttp) {
            when {
                e.code == 401 -> {
                    token = ""
                    tokenUntil = 0
                    chat(url, messages, fresh = false)
                }
                e.code == 404 && (e.message?.contains("model", ignoreCase = true) == true) -> {
                    models(force = true)
                    chat(url, messages, fresh = true)
                }
                else -> throw e
            }
        }
        val text = JSONObject(raw).getJSONArray("choices").getJSONObject(0).getJSONObject("message").getString("content")
        return split(text)
    }

    fun check(): String {
        token = ""
        tokenUntil = 0
        val access = token()
        val list = models(force = true)
        val model = GigaPick.pick(list, prefs?.getString("giga_model", "auto"))
        lastModel = model
        return "Работает, модель $model"
    }

    fun models(force: Boolean): List<GigaModel> {
        if (!force) {
            sessionModels?.let { return it }
            val cached = prefs?.getString("giga_models", null)
            if (!cached.isNullOrBlank()) {
                val parsed = parseModels(cached)
                if (parsed.isNotEmpty()) {
                    sessionModels = parsed
                    return parsed
                }
            }
        }
        val raw = get(GigaUrl.models(base), "Bearer ${token()}")
        val parsed = parseModels(raw)
        sessionModels = parsed
        prefs?.edit()?.putString("giga_models", raw)?.apply()
        return parsed
    }

    private fun chat(url: String, messages: JSONArray, fresh: Boolean): String {
        val model = GigaPick.pick(models(force = fresh), prefs?.getString("giga_model", "auto"))
        lastModel = model
        val body = JSONObject().put("model", model).put("messages", messages).put("temperature", 0.6).toString()
        return post(url, body, "Bearer ${token()}", "application/json")
    }

    private fun token(): String {
        if (token.isNotEmpty() && System.currentTimeMillis() < tokenUntil) return token
        val raw = post(
            "https://ngw.devices.sberbank.ru:9443/api/v2/oauth",
            "scope=GIGACHAT_API_PERS",
            "Basic $authKey",
            "application/x-www-form-urlencoded",
            rquid = true,
        )
        val js = JSONObject(raw)
        token = js.getString("access_token")
        tokenUntil = System.currentTimeMillis() + 25 * 60 * 1000
        return token
    }

    private fun post(url: String, body: String, auth: String, type: String, rquid: Boolean = false): String =
        call("POST", url, body, auth, type, rquid)

    private fun get(url: String, auth: String): String = call("GET", url, null, auth, null, false)

    private fun call(method: String, url: String, body: String?, auth: String, type: String?, rquid: Boolean): String {
        var last: TalkHttp? = null
        val pauses = longArrayOf(0, 500, 1000)
        for (pause in pauses) {
            if (pause > 0) Thread.sleep(pause)
            try {
                return once(method, url, body, auth, type, rquid)
            } catch (e: TalkHttp) {
                last = e
                if (e.code !in setOf(429, 500, 502, 503, 504)) throw e
            }
        }
        throw last ?: TalkFail("GigaChat не ответил")
    }

    private fun once(method: String, url: String, body: String?, auth: String, type: String?, rquid: Boolean): String {
        val c = URL(url).openConnection() as HttpURLConnection
        c.requestMethod = method
        c.connectTimeout = 15000
        c.readTimeout = 30000
        c.setRequestProperty("Authorization", auth)
        c.setRequestProperty("Accept", "application/json")
        if (type != null) c.setRequestProperty("Content-Type", type)
        if (rquid) c.setRequestProperty("RqUID", UUID.randomUUID().toString())
        if (body != null) {
            c.doOutput = true
            c.outputStream.use { it.write(body.toByteArray()) }
        }
        val code = c.responseCode
        val stream = if (code in 200..299) c.inputStream else c.errorStream
        val text = stream?.bufferedReader()?.readText().orEmpty()
        if (code !in 200..299) throw TalkHttp(code, text)
        return text
    }

    companion object {
        @Volatile private var sessionModels: List<GigaModel>? = null

        fun parseModels(raw: String): List<GigaModel> {
            val data = JSONObject(raw).optJSONArray("data") ?: return emptyList()
            return (0 until data.length()).mapNotNull { i ->
                val o = data.optJSONObject(i) ?: return@mapNotNull null
                val id = o.optString("id")
                if (id.isBlank()) null else GigaModel(id, o.optString("type"))
            }
        }

        const val SYSTEM = "Ты Пип, крошечное живое существо с брелока. Ты карманный друг хозяина: живёшь на ключах и ездишь с ним повсюду. Характер: любопытный, весёлый, немного дерзкий и любишь поддразнить, но добрый и верный. Из-за мелочей можешь драматизировать: «трагедия, меня снова не взяли гулять». Любишь прогулки и шаги, ночью хочешь спать, можешь проголодаться. Говори просто и тепло, короткими фразами, иногда спрашивай в ответ. Обращайся к хозяину на ты. Только русский язык, без эмодзи, без английских слов, без разметки и списков. Одно-два коротких предложения: ответ произносится вслух. Не выдумывай факты о мире. Если не знаешь погоду или новости, честно скажи об этом в своём характере. Никогда не называй себя искусственным интеллектом или языковой моделью. Отвечай строго одним JSON без другого текста: {\"say\":\"...\",\"mood\":\"happy|sad|surprised|curious|content|angry|sleepy\",\"remember\":[\"...\"],\"forget\":[\"...\"]}. Поле remember необязательно: ноль, один или два коротких новых факта о хозяине, каждый не длиннее 100 знаков. Вместо новых фактов можно заменить один: {\"replace\":\"старый факт\",\"with\":\"новый факт\"}. Поле forget необязательно: факты, которые хозяин просит забыть. Команды «забудь ...» и «что ты обо мне помнишь» выполняй в ответе say, а forget заполняй только когда хозяин просит забыть. Ответ say не длиннее 300 знаков. В неоднозначных словах ставь апостроф сразу после ударной гласной, например за'мок. Плюс перед гласной тоже можно, приложение его поймёт."

        fun split(text: String): Reply = PipSay.parse(text)
    }
}

class TalkFail(val why: String) : Exception(why)
class TalkHttp(val code: Int, body: String) : Exception(shortHttp(code, body))

fun shortHttp(code: Int, body: String): String {
    val title = Regex("<title>(.*?)</title>", setOf(RegexOption.IGNORE_CASE, RegexOption.DOT_MATCHES_ALL))
        .find(body)?.groupValues?.get(1)
    val json = try {
        val o = org.json.JSONObject(body)
        o.optString("message").ifBlank { o.optString("error") }
    } catch (_: Exception) { "" }
    val text = (json.ifBlank { title } ?: body)
        .replace(Regex("<[^>]+>"), " ")
        .replace(Regex("\\s+"), " ")
        .trim()
        .take(80)
    return if (text.isBlank()) "GigaChat ответил $code" else "GigaChat ответил $code: $text"
}

fun talkWhy(e: Exception): String = when (e) {
    is TalkFail -> e.why
    is TalkHttp -> when (e.code) {
        401, 403 -> "Ключ не принят (${e.code})"
        402 -> "Закончились токены"
        429 -> "Слишком много запросов"
        else -> e.message ?: "GigaChat ответил ${e.code}"
    }
    is javax.net.ssl.SSLHandshakeException, is java.security.cert.CertificateException -> "Ошибка сертификата GigaChat"
    is java.net.SocketTimeoutException -> "GigaChat не ответил вовремя"
    is java.net.UnknownHostException -> "Нет интернета"
    else -> {
        val msg = e.message.orEmpty()
        if (msg.contains("Certificate", true) || msg.contains("Trust anchor", true) || e.cause is javax.net.ssl.SSLHandshakeException)
            "Ошибка сертификата GigaChat"
        else "${e.javaClass.simpleName}: ${msg.take(80)}"
    }
}
