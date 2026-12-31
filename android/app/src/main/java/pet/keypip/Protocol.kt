package pet.keypip

/** Same flat JSON the firmware's pipproto.c speaks. Version 1. */
data class PipState(
    val fw: String = "1.6.8",
    val mood: String = "content",
    val react: String = "",
    val bat: Int = -1,
    val chg: Boolean = false,
    val bright: Int = 80,
    val power: Int = 30,
    val eco: Boolean = false,
    val chime: Boolean = true,
    val theme: Int = 1,
    val menu: Int = 2,
    val privacy: Int = 1,
    val vol: Int = 70,
    val mute: Boolean = false,
    val click: Boolean = true,
    val pttSound: Boolean = true,
    val snake: Int = 0,
    val mine: Int = 0,
    val tetris: Int = 0,
    val maze: Int = 1,
    val heap: Int = 0,
    val steps: Int = 0,
    val up: Int = 0,
    val crash: String = "",
    val loc: String = "",
    val updated: Long = 0L,
)

object Protocol {
    fun isP1(line: String) = line.trimStart().startsWith("P1 ")

    fun isGadgetbridge(line: String): Boolean {
        val s = line.trimStart()
        return s.startsWith("\u0010GB(") || s.startsWith("\u0010setTime(")
    }

    fun set(fields: Map<String, Int>) = p1(buildMap {
        put("op", "set")
        fields.forEach { (k, v) -> put(k, v.toString()) }
    })

    fun op(name: String, extra: Map<String, String> = emptyMap()) = p1(mapOf("op" to name) + extra)

    fun weather(tempK: Int, code: Int, hum: Int, hiK: Int, loK: Int, loc: String, txt: String) = p1(
        mapOf(
            "op" to "weather", "temp" to tempK.toString(), "code" to code.toString(), "hum" to hum.toString(),
            "hi" to hiK.toString(), "lo" to loK.toString(), "loc" to loc, "txt" to txt,
        )
    )

    fun parseState(json: String): PipState {
        fun i(k: String, d: Int) = intField(json, k) ?: d
        fun s(k: String, d: String) = strField(json, k) ?: d
        return PipState(
            fw = s("fw", "1.6.8"), mood = s("mood", "content"), react = s("react", ""),
            bat = i("bat", -1), chg = i("chg", 0) != 0, bright = i("bright", 80), power = i("power", 30),
            eco = i("eco", 0) != 0, chime = i("chime", 1) != 0, theme = i("theme", 1), menu = i("menu", 2),
            privacy = i("privacy", 1), vol = i("vol", 70), mute = i("mute", 0) != 0, click = i("click", 1) != 0, pttSound = i("pttsnd", 1) != 0,
            snake = i("snake", 0), mine = i("mine", 0), maze = i("maze", 1), tetris = i("tetris", 0), heap = i("heap", 0),
            steps = i("steps", 0), up = i("up", 0),
            crash = s("crash", ""), loc = s("loc", ""),
        )
    }

    fun opOf(line: String): String? {
        if (!isP1(line)) return null
        return strField(line, "op")
    }

    fun intField(json: String, key: String): Int? {
        val p = valueAt(json, key) ?: return null
        val m = Regex("""-?\d+""").find(p) ?: return null
        return m.value.toIntOrNull()
    }

    fun strField(json: String, key: String): String? {
        val p = valueAt(json, key) ?: return null
        if (!p.startsWith("\"")) return null
        val out = StringBuilder()
        var i = 1
        while (i < p.length && p[i] != '"') {
            if (p[i] == '\\' && i + 1 < p.length) { out.append(p[i + 1]); i += 2; continue }
            out.append(p[i]); i++
        }
        return out.toString()
    }

    private fun valueAt(json: String, key: String): String? {
        val i = json.indexOf("\"$key\"")
        if (i < 0) return null
        var p = i + key.length + 2
        while (p < json.length && json[p].isWhitespace()) p++
        if (p >= json.length || json[p] != ':') return null
        p++
        while (p < json.length && json[p].isWhitespace()) p++
        return json.substring(p)
    }

    private fun p1(fields: Map<String, String>): String {
        val body = fields.entries.joinToString(",") { (k, v) ->
            if (v.toIntOrNull() != null) "\"$k\":$v" else "\"$k\":\"${v.replace("\\", "").replace("\"", "")}\""
        }
        return "P1 {$body}"
    }
}

/** Host-side twin of pip_dev_apply, so screens can be driven without a radio. */
class FakePip(var state: PipState = PipState()) {
    fun feed(line: String): List<String> {
        if (Protocol.isGadgetbridge(line)) return emptyList()
        if (!Protocol.isP1(line)) return listOf("""{"v":1,"t":"ack","op":"?","ok":0}""")
        val op = Protocol.opOf(line) ?: return listOf("""{"v":1,"t":"ack","op":"?","ok":0}""")
        val ok = apply(op, line)
        val ack = """{"v":1,"t":"ack","op":"$op","ok":${if (ok) 1 else 0}}"""
        return if (ok) listOf(ack, stateJson()) else listOf(ack)
    }

    private fun apply(op: String, line: String): Boolean {
        fun has(k: String) = Protocol.intField(line, k) != null
        when (op) {
            "get_state" -> return true
            "set" -> {
                state = state.copy(
                    bright = Protocol.intField(line, "bright")?.coerceIn(10, 100) ?: state.bright,
                    power = if (has("power")) Protocol.intField(line, "power")!!.coerceAtLeast(0) else state.power,
                    theme = if (has("theme")) if (Protocol.intField(line, "theme") == 3) 3 else 1 else state.theme,
                    menu = Protocol.intField(line, "menu")?.coerceIn(0, 3) ?: state.menu,
                    eco = if (has("eco")) Protocol.intField(line, "eco") != 0 else state.eco,
                    chime = if (has("chime")) Protocol.intField(line, "chime") != 0 else state.chime,
                    privacy = Protocol.intField(line, "privacy")?.coerceIn(0, 2) ?: state.privacy,
                    vol = Protocol.intField(line, "vol")?.coerceIn(0, 100) ?: state.vol,
                    mute = if (has("mute")) Protocol.intField(line, "mute") != 0 else if (has("vol")) false else state.mute,
                    click = if (has("click")) Protocol.intField(line, "click") != 0 else state.click,
                    pttSound = if (has("pttsnd")) Protocol.intField(line, "pttsnd") != 0 else state.pttSound,
                )
                return true
            }
            "find" -> { state = state.copy(react = "find"); return true }
            "pet" -> { state = state.copy(react = "pet", mood = "happy"); return true }
            "open" -> { state = state.copy(react = Protocol.strField(line, "id") ?: ""); return true }
            "weather" -> { state = state.copy(loc = Protocol.strField(line, "loc") ?: state.loc, updated = 1); return true }
            "time", "notify", "link" -> return true
            "reset" -> {
                state = PipState(fw = state.fw, mood = state.mood, bat = state.bat, chg = state.chg,
                    snake = state.snake, mine = state.mine, maze = state.maze, heap = state.heap, crash = state.crash)
                return true
            }
        }
        return false
    }

    fun stateJson(): String {
        val s = state
        fun q(t: String) = "\"" + t.replace("\\", "").replace("\"", "") + "\""
        return "{\"v\":1,\"t\":\"state\",\"fw\":${q(s.fw)},\"mood\":${q(s.mood)},\"react\":${q(s.react)}," +
            "\"bat\":${s.bat},\"chg\":${if (s.chg) 1 else 0},\"bright\":${s.bright},\"power\":${s.power}," +
            "\"eco\":${if (s.eco) 1 else 0},\"chime\":${if (s.chime) 1 else 0},\"theme\":${s.theme},\"menu\":${s.menu}," +
            "\"privacy\":${s.privacy},\"vol\":${s.vol},\"mute\":${if (s.mute) 1 else 0},\"click\":${if (s.click) 1 else 0},\"snake\":${s.snake}," +
            "\"mine\":${s.mine},\"maze\":${s.maze},\"heap\":${s.heap},\"steps\":${s.steps},\"up\":${s.up},\"crash\":${q(s.crash)},\"loc\":${q(s.loc)}}"
    }
}
