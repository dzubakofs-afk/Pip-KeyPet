package pet.keypip

import android.content.Context
import org.json.JSONObject
import java.util.Calendar

data class MindAction(
    val type: String = "",
    val text: String = "",
    val whenText: String = "",
    val minutes: Int = 0,
    val hour: Int = -1,
    val minute: Int = 0,
    val tomorrow: Boolean = false,
    val game: String = "",
    val cmd: String = "",
)

data class MindCfg(
    val reminders: Boolean = true,
    val morning: Boolean = true,
    val summary: Boolean = true,
    val games: Boolean = true,
    val story: Boolean = true,
    val walk: Boolean = true,
    val diary: Boolean = true,
    val phone: Boolean = true,
    val helper: Boolean = true,
    val morningFrom: Int = 6,
    val morningTo: Int = 11,
    val quietFrom: Int = 23,
    val quietTo: Int = 7,
    val walkHour: Int = 18,
    val walkSteps: Int = 4000,
    val walkPerDay: Int = 2,
    val diaryHour: Int = 21,
    val proactivePerDay: Int = 4,
    val replyMax: Int = 300,
    val stepGoal: Int = 6000,
    val proactive: Boolean = true,
)

object PipMind {
    fun cfg(ctx: Context): MindCfg {
        val p = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
        return MindCfg(
            reminders = p.getBoolean("nn_reminders", true),
            morning = p.getBoolean("nn_morning", true),
            summary = p.getBoolean("nn_summary", true),
            games = p.getBoolean("nn_games", true),
            story = p.getBoolean("nn_story", true),
            walk = p.getBoolean("nn_walk", true),
            diary = p.getBoolean("nn_diary", true),
            phone = p.getBoolean("nn_phone", true),
            helper = p.getBoolean("nn_helper", true),
            morningFrom = p.getInt("nn_morning_from", 6),
            morningTo = p.getInt("nn_morning_to", 11),
            quietFrom = p.getInt("nn_quiet_from", 23),
            quietTo = p.getInt("nn_quiet_to", 7),
            walkHour = p.getInt("nn_walk_hour", 18),
            walkSteps = p.getInt("nn_walk_steps", 4000),
            walkPerDay = walkMax(p),
            diaryHour = p.getInt("nn_diary_hour", 21),
            proactivePerDay = p.getInt("nn_proactive", 4),
            replyMax = p.getInt("nn_reply", 300).coerceIn(80, 600),
            stepGoal = p.getInt("nn_goal", 6000),
            proactive = p.getBoolean("nn_proactive_on", true),
        )
    }

    /** 2.0.0 wrote the daily walk counter into nn_walk_n, the same key as the setting. */
    const val WALK_MAX = "nn_walk_max"
    const val WALK_COUNT = "nn_walk_count"

    fun walkMaxFrom(max: Int?, legacy: Int?): Int {
        if (max != null) return max.coerceIn(1, 6)
        if (legacy != null && legacy in 1..6) return legacy
        return 2
    }

    fun walkMax(p: android.content.SharedPreferences): Int {
        val max = if (p.contains(WALK_MAX)) p.getInt(WALK_MAX, 2) else null
        val legacy = if (p.contains("nn_walk_n")) p.getInt("nn_walk_n", 2) else null
        val value = walkMaxFrom(max, legacy)
        if (max == null) p.edit()?.putInt(WALK_MAX, value)?.apply()
        return value
    }

    val jokes = listOf(
        "Я маленький, но ключи без меня скучают.",
        "Если меня не взять, я весь день буду драматично звенеть в кармане.",
        "Утро без прогулки — это просто длинная ночь на связке.",
        "Я уже моргнул два раза. Это почти зарядка.",
        "Сегодня можно геройствовать, я разрешаю.",
        "Шаги сами себя не нашагают, я проверял.",
        "Если день начнётся с улыбки, я сделаю вид, что это моя идея.",
        "Ключи на месте. Настроение тоже почти.",
        "Я не будильник, я совесть с глазками.",
        "Одна шутка утром бережёт меня от драмы до обеда.",
        "Пойдём, пока лужи ещё не решили стать озёрами.",
        "Я готов. Даже если ты ещё нет.",
    )

    fun nextJoke(used: Set<Int>, pick: Int): Pair<Int, Set<Int>> {
        val exhausted = jokes.indices.all { it in used }
        val free = if (exhausted) jokes.indices.toList() else jokes.indices.filter { it !in used }
        val at = free[pick.mod(free.size)]
        return at to if (exhausted) setOf(at) else used + at
    }

    fun set(ctx: Context, key: String, on: Boolean) {
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).edit().putBoolean(key, on).apply()
    }

    fun setInt(ctx: Context, key: String, value: Int) {
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).edit().putInt(key, value).apply()
    }

    fun quiet(hour: Int, from: Int, to: Int): Boolean {
        if (from == to) return false
        return if (from < to) hour in from until to else hour >= from || hour < to
    }

    fun inMorning(hour: Int, from: Int, to: Int): Boolean = hour in from until to

    fun dayKey(now: Long = System.currentTimeMillis()): String {
        val c = Calendar.getInstance().apply { timeInMillis = now }
        return "%04d-%02d-%02d".format(c.get(Calendar.YEAR), c.get(Calendar.MONTH) + 1, c.get(Calendar.DAY_OF_MONTH))
    }

    fun parseAction(raw: String): MindAction {
        val start = raw.indexOf('{')
        val end = raw.lastIndexOf('}')
        if (start < 0 || end <= start) return MindAction()
        return try {
            val root = JSONObject(raw.substring(start, end + 1))
            val a = root.optJSONObject("action") ?: return MindAction()
            MindAction(
                type = a.optString("type").lowercase(),
                text = a.optString("text").ifBlank { a.optString("say") },
                whenText = a.optString("when"),
                minutes = a.optInt("minutes", 0),
                hour = if (a.has("hour")) a.optInt("hour") else -1,
                minute = a.optInt("minute", 0),
                tomorrow = a.optBoolean("tomorrow", false) || a.optString("when").contains("завтра"),
                game = a.optString("game"),
                cmd = a.optString("cmd"),
            )
        } catch (_: Exception) {
            MindAction()
        }
    }

    fun dueAt(action: MindAction, now: Long = System.currentTimeMillis()): Long? {
        val c = Calendar.getInstance().apply { timeInMillis = now }
        if (action.minutes > 0) return now + action.minutes * 60_000L
        val whenText = action.whenText.lowercase()
        Regex("""через\s+(\d+)\s*мин""").find(whenText)?.let {
            return now + it.groupValues[1].toInt() * 60_000L
        }
        Regex("""через\s+(\d+)\s*час""").find(whenText)?.let {
            return now + it.groupValues[1].toInt() * 3_600_000L
        }
        var hour = action.hour
        var minute = action.minute
        Regex("""(\d{1,2})[:.](\d{2})""").find(whenText)?.let {
            hour = it.groupValues[1].toInt()
            minute = it.groupValues[2].toInt()
        }
        if (hour < 0) Regex("""в\s+(\d{1,2})""").find(whenText)?.let { hour = it.groupValues[1].toInt() }
        if (hour !in 0..23) return null
        c.set(Calendar.HOUR_OF_DAY, hour)
        c.set(Calendar.MINUTE, minute.coerceIn(0, 59))
        c.set(Calendar.SECOND, 0)
        c.set(Calendar.MILLISECOND, 0)
        if (action.tomorrow || c.timeInMillis <= now) c.add(Calendar.DAY_OF_YEAR, 1)
        return c.timeInMillis
    }

    fun prompt(cfg: MindCfg): String {
        val bits = ArrayList<String>()
        if (cfg.reminders) bits.add("напоминание или таймер: action type remind, поля text и when или minutes")
        if (cfg.reminders) bits.add("какие напоминания или отмени: action type list_reminders или cancel_reminder")
        if (cfg.summary) bits.add("что я пропустил: action type summary")
        if (cfg.games) bits.add("загадка, угадай, викторина, города: action type game, поле game riddle|think|quiz|cities")
        if (cfg.story) bits.add("сказка: action type story, ответ можно длиннее, до полутора минут")
        if (cfg.diary) bits.add("ответ на вопрос как прошёл день: action type diary, поле text")
        if (cfg.phone) bits.add("музыка, громкость, найди телефон: action type media|volume|find_phone, поле cmd")
        if (cfg.helper) bits.add("перевод, счёт, короткий рецепт: action type translate|calc|recipe")
        if (bits.isEmpty()) return "Дополнительные умения выключены, поле action не возвращай."
        return "Если хозяин просит умение, добавь в JSON поле action. " + bits.joinToString(". ") +
            ". Обычный разговор без action. Ответ say не длиннее ${cfg.replyMax} знаков, сказка может быть длиннее."
    }

    fun secretNote(app: String, title: String, body: String): Boolean {
        val pack = app.lowercase()
        val text = "$title $body".lowercase()
        val bank = listOf("bank", "банк", "sber", "сбер", "tinkoff", "тинькофф", "alfa", "альфа", "vtb", "втб", "райффайзен")
        if (bank.any { it in pack || it in text }) return true
        val sms = pack.contains("mms") || pack.contains("messaging") || pack.contains("sms") || "смс" in text
        if (sms && Regex("""\b\d{4,8}\b""").containsMatchIn("$title $body")) return true
        if (Regex("""(код|пароль|code)\D{0,12}\d{4,8}""").containsMatchIn(text)) return true
        return false
    }
}
