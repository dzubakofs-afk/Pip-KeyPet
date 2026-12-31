package pet.keypip

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

object PipNotesStore {
    fun rememberApp(ctx: Context, app: String, locked: Boolean) {
        val prefs = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
        val seen = prefs.getStringSet("nn_seen_apps", emptySet()).orEmpty().toMutableSet()
        seen.add(app)
        val edit = prefs.edit().putStringSet("nn_seen_apps", seen)
        if (locked) {
            val lock = prefs.getStringSet("nn_locked_apps", emptySet()).orEmpty().toMutableSet()
            lock.add(app)
            edit.putStringSet("nn_locked_apps", lock)
        }
        edit.apply()
    }

    fun seen(ctx: Context): List<String> =
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getStringSet("nn_seen_apps", emptySet()).orEmpty().sorted()

    fun locked(ctx: Context, app: String): Boolean {
        val lock = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getStringSet("nn_locked_apps", emptySet()).orEmpty()
        return app in lock || PipMind.secretNote(app, "", "")
    }

    fun allowed(ctx: Context, app: String): Boolean {
        if (locked(ctx, app)) return false
        val chosen = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getStringSet("nn_note_apps", null) ?: return true
        return app in chosen
    }

    fun setAllowed(ctx: Context, app: String, on: Boolean) {
        if (locked(ctx, app)) return
        val prefs = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
        val chosen = (prefs.getStringSet("nn_note_apps", null) ?: seen(ctx).filter { !locked(ctx, it) }.toSet()).toMutableSet()
        if (on) chosen.add(app) else chosen.remove(app)
        prefs.edit().putStringSet("nn_note_apps", chosen).apply()
    }

    fun add(ctx: Context, app: String, title: String, body: String) {
        val secret = PipMind.secretNote(app, title, body)
        rememberApp(ctx, app, secret)
        if (!PipMind.cfg(ctx).summary) return
        if (secret || !allowed(ctx, app)) return
        val allow = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getStringSet("apps", emptySet()).orEmpty()
        if (allow.isNotEmpty() && app !in allow && ctx.packageManager.getLaunchIntentForPackage(app) == null) {
            /* keep human app labels too */
        }
        val list = load(ctx).toMutableList()
        list.add(Triple(app, title, body.take(160)))
        while (list.size > 40) list.removeAt(0)
        save(ctx, list)
    }

    fun take(ctx: Context): List<Triple<String, String, String>> {
        val list = load(ctx)
        File(ctx.filesDir, "pip-notes.json").delete()
        return list
    }

    fun peek(ctx: Context) = load(ctx)

    private fun load(ctx: Context): List<Triple<String, String, String>> {
        val file = File(ctx.filesDir, "pip-notes.json")
        if (!file.isFile) return emptyList()
        return try {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).mapNotNull { i ->
                val o = arr.optJSONObject(i) ?: return@mapNotNull null
                Triple(o.optString("app"), o.optString("title"), o.optString("body"))
            }
        } catch (_: Exception) {
            emptyList()
        }
    }

    private fun save(ctx: Context, list: List<Triple<String, String, String>>) {
        val arr = JSONArray()
        for ((app, title, body) in list) arr.put(JSONObject().put("app", app).put("title", title).put("body", body))
        File(ctx.filesDir, "pip-notes.json").writeText(arr.toString())
    }
}

object PipDiary {
    fun all(ctx: Context): List<Pair<String, String>> {
        val file = File(ctx.filesDir, "pip-diary.json")
        if (!file.isFile) return emptyList()
        return try {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).map { i ->
                val o = arr.getJSONObject(i)
                o.optString("day") to o.optString("text")
            }
        } catch (_: Exception) {
            emptyList()
        }
    }

    fun add(ctx: Context, text: String) {
        val list = all(ctx).toMutableList()
        list.add(PipMind.dayKey() to text.take(160))
        while (list.size > 60) list.removeAt(0)
        val arr = JSONArray()
        for ((day, line) in list) arr.put(JSONObject().put("day", day).put("text", line))
        File(ctx.filesDir, "pip-diary.json").writeText(arr.toString())
    }

    fun remove(ctx: Context, day: String, text: String) {
        val arr = JSONArray()
        for ((d, line) in all(ctx)) if (!(d == day && line == text)) arr.put(JSONObject().put("day", d).put("text", line))
        File(ctx.filesDir, "pip-diary.json").writeText(arr.toString())
    }

    fun yesterday(ctx: Context): String? = all(ctx).lastOrNull()?.second
}
