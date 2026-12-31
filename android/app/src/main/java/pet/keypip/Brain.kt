package pet.keypip

import org.json.JSONArray
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.util.UUID

data class Reply(val text: String, val mood: String, val gesture: String = "")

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

class GigaChatBrain(private val authKey: String, private val base: String) : Brain {
    private var token = ""
    private var tokenUntil = 0L

    override fun answer(history: List<Pair<String, String>>, user: String): Reply {
        val access = token()
        val messages = JSONArray()
        messages.put(JSONObject().put("role", "system").put("content", SYSTEM))
        for ((role, text) in history.takeLast(6)) messages.put(JSONObject().put("role", role).put("content", text))
        messages.put(JSONObject().put("role", "user").put("content", user))
        val body = JSONObject().put("model", "GigaChat").put("messages", messages).put("temperature", 0.6).toString()
        val root = base.trimEnd('/')
        val raw = post("$root/api/v1/chat/completions", body, "Bearer $access", "application/json")
        val text = JSONObject(raw).getJSONArray("choices").getJSONObject(0).getJSONObject("message").getString("content")
        return split(text)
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

    private fun post(url: String, body: String, auth: String, type: String, rquid: Boolean = false): String {
        val c = URL(url).openConnection() as HttpURLConnection
        c.requestMethod = "POST"
        c.connectTimeout = 15000
        c.readTimeout = 30000
        c.doOutput = true
        c.setRequestProperty("Authorization", auth)
        c.setRequestProperty("Content-Type", type)
        c.setRequestProperty("Accept", "application/json")
        if (rquid) c.setRequestProperty("RqUID", UUID.randomUUID().toString())
        c.outputStream.use { it.write(body.toByteArray()) }
        val code = c.responseCode
        val stream = if (code in 200..299) c.inputStream else c.errorStream
        val text = stream?.bufferedReader()?.readText().orEmpty()
        if (code !in 200..299) throw TalkFail(when (code) {
            401, 403 -> "GigaChat не принял ключ. Проверьте ключ в настройках."
            else -> "GigaChat ответил ошибкой $code."
        })
        return text
    }

    companion object {
        const val SYSTEM = "Ты Пип, милый питомец-брелок. Отвечай по-русски, коротко, одно-два предложения. В конце отдельной строкой поставь метку настроения: happy, sad, surprised, curious или content."

        fun split(text: String): Reply {
            val moods = listOf("happy", "sad", "surprised", "curious", "content", "angry")
            val lines = text.trim().lines()
            val last = lines.lastOrNull()?.trim()?.lowercase().orEmpty()
            val mood = moods.firstOrNull { last == it || last.contains(it) } ?: "happy"
            val spoken = if (moods.any { last == it }) lines.dropLast(1).joinToString(" ").trim() else text.trim()
            val gesture = when (mood) {
                "happy", "content" -> "yes"
                "sad" -> "no"
                else -> ""
            }
            return Reply(spoken.ifBlank { "Я слушаю." }, mood, gesture)
        }
    }
}

class TalkFail(val why: String) : Exception(why)
