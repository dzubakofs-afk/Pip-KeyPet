package pet.keypip

/** Turns a model reply into spoken Russian and a mood. The tag and emoji must not be shown or spoken. */
object PipSay {
    val moods = listOf("happy", "sad", "surprised", "curious", "content", "angry", "sleepy")
    private val keepLatin = setOf("bluetooth", "usb")

    fun parse(raw: String): Reply {
        val text = raw.trim()
        var mood = "content"
        var say = text
        val json = jsonObject(text)
        if (json != null) {
            say = json.optString("say").ifBlank { text }
            val m = json.optString("mood").lowercase()
            if (m in moods) mood = m
        } else {
            val found = moodAtEdge(text)
            if (found != null) {
                mood = found.first
                say = found.second
            }
        }
        val spoken = spoken(clean(say))
        say = shown(spoken)
        if (say.isBlank()) say = "Я слушаю."
        val gesture = when (mood) {
            "happy", "content" -> "yes"
            "sad", "angry" -> "no"
            else -> ""
        }
        return Reply(say, mood, gesture, PipMemory.parse(text), spoken.ifBlank { say }, PipMind.parseAction(text))
    }

    /** Stress is an apostrophe after the vowel. A plus before the vowel is accepted and converted. */
    fun spoken(text: String): String {
        val marked = StringBuilder()
        var i = 0
        while (i < text.length) {
            val c = text[i]
            if (c == '+' && i + 1 < text.length && vowel(text[i + 1])) {
                marked.append(text[i + 1]).append('\'')
                i += 2
                continue
            }
            marked.append(c)
            i++
        }
        return stress(marked.toString().replace(Regex("\\s+"), " ").trim()).take(limit)
    }

    /** espeak often misses these. Already marked words stay as they are. */
    fun stress(text: String): String {
        var out = text
        out = out.replace(Regex("(?<![\\p{L}'])замок(?![\\p{L}'])", RegexOption.IGNORE_CASE), "замо'к")
        out = out.replace(Regex("(?<![\\p{L}'])за́мок", RegexOption.IGNORE_CASE), "за'мок")
        for ((plain, vowelAt) in listOf("пип" to 1, "привет" to 4, "хозяин" to 3, "гулять" to 3)) {
            out = Regex("(?<![\\p{L}'])$plain(?![\\p{L}'])", RegexOption.IGNORE_CASE).replace(out) { m ->
                val w = m.value
                if (w.contains('\'')) w else w.substring(0, vowelAt + 1) + "'" + w.substring(vowelAt + 1)
            }
        }
        return out
    }

    /** Piper's espeak frontend wants the stress mark before the vowel. */
    fun piper(text: String): String {
        val src = spoken(text)
        val out = StringBuilder()
        var i = 0
        while (i < src.length) {
            val c = src[i]
            if (i + 1 < src.length && src[i + 1] == '\'' && vowel(c)) {
                out.append('+').append(c)
                i += 2
                continue
            }
            if (c != '\'') out.append(c)
            i++
        }
        return out.toString()
    }

    var limit = 300

    fun shown(text: String): String = text.replace("+", "").replace("'", "").replace(Regex("\\s+"), " ").trim()

    private fun vowel(c: Char): Boolean = c.lowercaseChar() in "аеёиоуыэюя"

    fun clean(text: String): String {
        val noEmoji = buildString {
            var i = 0
            while (i < text.length) {
                val cp = text.codePointAt(i)
                i += Character.charCount(cp)
                if (pictograph(cp)) continue
                appendCodePoint(cp)
            }
        }
        val noMark = noEmoji.replace(Regex("[*_#`]"), " ")
        val words = noMark.split(Regex("\\s+")).filter { word ->
            val latin = word.filter { it in 'A'..'Z' || it in 'a'..'z' }
            latin.isEmpty() || latin.lowercase() in keepLatin || word.any { it in 'А'..'я' || it == 'ё' || it == 'Ё' }
        }
        return words.joinToString(" ").replace(Regex("\\s+"), " ").trim()
    }

    private fun jsonObject(text: String): org.json.JSONObject? {
        val start = text.indexOf('{')
        val end = text.lastIndexOf('}')
        if (start < 0 || end <= start) return null
        return try {
            val o = org.json.JSONObject(text.substring(start, end + 1))
            if (o.has("say")) o else null
        } catch (_: Exception) {
            null
        }
    }

    private fun moodAtEdge(text: String): Pair<String, String>? {
        val moodAlt = moods.joinToString("|")
        val start = Regex("^\\s*\\[?($moodAlt)\\]?\\s*[:\\-]?\\s*", RegexOption.IGNORE_CASE).find(text)
        if (start != null) return start.groupValues[1].lowercase() to text.substring(start.range.last + 1)
        val end = Regex("\\s*\\[?($moodAlt)\\]?\\s*$", RegexOption.IGNORE_CASE).find(text)
        if (end != null) return end.groupValues[1].lowercase() to text.substring(0, end.range.first)
        return null
    }

    private fun pictograph(cp: Int): Boolean {
        if (cp == 0x200D || cp == 0xFE0E || cp == 0xFE0F || cp in 0x1F3FB..0x1F3FF) return true
        return cp in 0x1F300..0x1FAFF || cp in 0x2600..0x27BF || cp in 0x2300..0x23FF || cp in 0x2B50..0x2B55
    }
}
