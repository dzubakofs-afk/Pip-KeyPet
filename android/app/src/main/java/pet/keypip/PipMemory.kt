package pet.keypip

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

data class MemoryDelta(
    val remember: List<String> = emptyList(),
    val forget: List<String> = emptyList(),
    val replaceOld: String = "",
    val replaceNew: String = "",
)

/** Facts and recent lines stay in app private files. Callers must not put facts into the log. */
object PipMemory {
    const val FACTS = 40
    const val FACT_LEN = 100
    const val HISTORY = 20
    const val SEND = 8
    const val ON = "pip_memory"

    fun clip(text: String): String = text.replace(Regex("\\s+"), " ").trim().take(FACT_LEN)

    fun key(text: String): String = clip(text).lowercase()

    fun unique(facts: List<String>): List<String> {
        val out = ArrayList<String>()
        val seen = HashSet<String>()
        for (raw in facts) {
            val fact = clip(raw)
            if (fact.isBlank()) continue
            if (seen.add(key(fact))) out.add(fact)
        }
        while (out.size > FACTS) out.removeAt(0)
        return out
    }

    fun trimHistory(lines: List<Pair<String, String>>): List<Pair<String, String>> =
        lines.filter { it.second.isNotBlank() }.takeLast(HISTORY)

    fun apply(facts: List<String>, delta: MemoryDelta): List<String> {
        val cur = unique(facts).toMutableList()
        for (raw in delta.forget) {
            val want = key(raw)
            if (want.isBlank()) continue
            cur.removeAll { hit(key(it), want) }
        }
        val old = key(delta.replaceOld)
        val neu = clip(delta.replaceNew)
        if (old.isNotBlank() && neu.isNotBlank()) {
            val at = cur.indexOfFirst { hit(key(it), old) }
            if (at >= 0) cur[at] = neu
            else if (cur.none { key(it) == key(neu) }) cur.add(neu)
        }
        for (raw in delta.remember.take(2)) {
            val fact = clip(raw)
            if (fact.isBlank()) continue
            if (cur.any { key(it) == key(fact) }) continue
            cur.add(fact)
        }
        return unique(cur)
    }

    fun parse(raw: String): MemoryDelta {
        val json = jsonObject(raw) ?: return MemoryDelta()
        val remember = ArrayList<String>()
        var replaceOld = ""
        var replaceNew = ""
        when (val field = json.opt("remember")) {
            is JSONArray -> {
                val n = minOf(2, field.length())
                for (i in 0 until n) remember.add(field.optString(i))
            }
            is String -> if (field.isNotBlank()) remember.add(field)
            is JSONObject -> {
                replaceOld = field.optString("replace").ifBlank { field.optString("old") }
                replaceNew = field.optString("with").ifBlank { field.optString("new") }
                val add = field.optJSONArray("add")
                if (add != null) {
                    val n = minOf(2, add.length())
                    for (i in 0 until n) remember.add(add.optString(i))
                }
            }
        }
        val forget = ArrayList<String>()
        when (val field = json.opt("forget")) {
            is JSONArray -> for (i in 0 until field.length()) forget.add(field.optString(i))
            is String -> if (field.isNotBlank()) forget.add(field)
        }
        return MemoryDelta(
            remember = remember.map { clip(it) }.filter { it.isNotBlank() }.take(2),
            forget = forget.map { clip(it) }.filter { it.isNotBlank() },
            replaceOld = clip(replaceOld),
            replaceNew = clip(replaceNew),
        )
    }

    fun prompt(facts: List<String>, on: Boolean): String {
        if (!on) return "Память выключена: не возвращай remember и forget и не опирайся на прошлые факты."
        if (facts.isEmpty()) {
            return "Пока ты ничего не знаешь о хозяине. Если он назовёт имя, вкус, питомца, план или договорённость, верни это в remember."
        }
        val lines = unique(facts).joinToString("\n") { "- $it" }
        return "Что ты знаешь о хозяине:\n$lines\n" +
            "Пользуйся этим естественно: зови по имени, если оно известно, помни вкусы, питомцев, планы и о чём договорились. " +
            "Не перечисляй эти факты списком и не зачитывай их, пока хозяин сам не спросит, что ты помнишь."
    }

    private fun hit(fact: String, want: String): Boolean {
        if (fact == want) return true
        if (want.length >= 4 && fact.contains(want)) return true
        if (fact.length >= 4 && want.contains(fact)) return true
        return false
    }

    private fun jsonObject(text: String): JSONObject? {
        val start = text.indexOf('{')
        val end = text.lastIndexOf('}')
        if (start < 0 || end <= start) return null
        return try {
            JSONObject(text.substring(start, end + 1))
        } catch (_: Exception) {
            null
        }
    }
}

object PipStore {
    fun enabled(ctx: Context): Boolean =
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getBoolean(PipMemory.ON, true)

    fun setEnabled(ctx: Context, on: Boolean) {
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).edit().putBoolean(PipMemory.ON, on).apply()
    }

    fun facts(ctx: Context): List<String> = readArray(File(ctx.filesDir, "pip-facts.json")).map { it }

    fun saveFacts(ctx: Context, facts: List<String>) {
        val arr = JSONArray()
        for (fact in PipMemory.unique(facts)) arr.put(fact)
        write(File(ctx.filesDir, "pip-facts.json"), arr.toString())
    }

    fun clearFacts(ctx: Context) {
        File(ctx.filesDir, "pip-facts.json").delete()
    }

    fun history(ctx: Context): List<Pair<String, String>> {
        val file = File(ctx.filesDir, "pip-history.json")
        if (!file.isFile) return emptyList()
        return try {
            val arr = JSONArray(file.readText())
            val out = ArrayList<Pair<String, String>>()
            for (i in 0 until arr.length()) {
                val o = arr.optJSONObject(i) ?: continue
                val role = o.optString("role")
                val text = o.optString("text")
                if ((role == "user" || role == "assistant") && text.isNotBlank()) out.add(role to text)
            }
            PipMemory.trimHistory(out)
        } catch (_: Exception) {
            emptyList()
        }
    }

    fun saveHistory(ctx: Context, lines: List<Pair<String, String>>) {
        val arr = JSONArray()
        for ((role, text) in PipMemory.trimHistory(lines)) {
            arr.put(JSONObject().put("role", role).put("text", text))
        }
        write(File(ctx.filesDir, "pip-history.json"), arr.toString())
    }

    fun clearHistory(ctx: Context) {
        File(ctx.filesDir, "pip-history.json").delete()
    }

    private fun readArray(file: File): List<String> {
        if (!file.isFile) return emptyList()
        return try {
            val arr = JSONArray(file.readText())
            val out = ArrayList<String>()
            for (i in 0 until arr.length()) out.add(arr.optString(i))
            PipMemory.unique(out)
        } catch (_: Exception) {
            emptyList()
        }
    }

    private fun write(file: File, text: String) {
        val tmp = File(file.parentFile, file.name + ".tmp")
        tmp.writeText(text)
        if (!tmp.renameTo(file)) {
            file.writeText(text)
            tmp.delete()
        }
    }
}
