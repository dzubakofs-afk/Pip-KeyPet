package pet.keypip

import android.app.AlarmManager
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.os.Build
import androidx.core.app.NotificationCompat
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

data class Reminder(val id: Int, val at: Long, val text: String)

object PipAlarms {
    fun all(ctx: Context): List<Reminder> {
        val file = File(ctx.filesDir, "pip-reminders.json")
        if (!file.isFile) return emptyList()
        return try {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).mapNotNull { i ->
                val o = arr.optJSONObject(i) ?: return@mapNotNull null
                Reminder(o.optInt("id"), o.optLong("at"), o.optString("text"))
            }.sortedBy { it.at }
        } catch (_: Exception) {
            emptyList()
        }
    }

    fun add(ctx: Context, at: Long, text: String): Reminder {
        val list = all(ctx).toMutableList()
        val id = (list.maxOfOrNull { it.id } ?: 0) + 1
        val item = Reminder(id, at, text.take(120).ifBlank { "напоминание" })
        list.add(item)
        save(ctx, list)
        schedule(ctx, item)
        return item
    }

    fun remove(ctx: Context, id: Int) {
        save(ctx, all(ctx).filter { it.id != id })
        val am = ctx.getSystemService(AlarmManager::class.java)
        am.cancel(pending(ctx, id))
    }

    fun cancelMatch(ctx: Context, text: String): Boolean {
        val hit = all(ctx).firstOrNull { text.isBlank() || it.text.contains(text, true) } ?: return false
        remove(ctx, hit.id)
        return true
    }

    fun reschedule(ctx: Context) {
        val now = System.currentTimeMillis()
        for (item in all(ctx)) if (item.at > now) schedule(ctx, item)
    }

    fun fire(ctx: Context, id: Int) {
        val item = all(ctx).firstOrNull { it.id == id } ?: return
        remove(ctx, id)
        val app = ctx.applicationContext as? PipApp
        val hub = app?.hub
        if (hub != null && hub.phase == Phase.Connected) {
            hub.send(Protocol.op("remind", mapOf("text" to item.text)))
            app.talk.sayNow(item.text, quiet = false)
        } else {
            note(ctx, item.text)
        }
    }

    private fun schedule(ctx: Context, item: Reminder) {
        val am = ctx.getSystemService(AlarmManager::class.java)
        val pi = pending(ctx, item.id)
        if (Build.VERSION.SDK_INT >= 31 && !am.canScheduleExactAlarms()) {
            am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, item.at, pi)
        } else {
            am.setExactAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, item.at, pi)
        }
    }

    private fun pending(ctx: Context, id: Int): PendingIntent {
        val intent = Intent(ctx, RemindFire::class.java).putExtra("id", id)
        return PendingIntent.getBroadcast(ctx, id, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
    }

    private fun save(ctx: Context, list: List<Reminder>) {
        val arr = JSONArray()
        for (item in list) arr.put(JSONObject().put("id", item.id).put("at", item.at).put("text", item.text))
        File(ctx.filesDir, "pip-reminders.json").writeText(arr.toString())
    }

    private fun note(ctx: Context, text: String) {
        val nm = ctx.getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= 26) nm.createNotificationChannel(NotificationChannel("pip-remind", "Напоминания Пипа", NotificationManager.IMPORTANCE_HIGH))
        nm.notify(text.hashCode(), NotificationCompat.Builder(ctx, "pip-remind").setSmallIcon(android.R.drawable.ic_lock_idle_alarm).setContentTitle("Пип напоминает").setContentText(text).setAutoCancel(true).build())
    }
}

class RemindFire : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) {
        PipAlarms.fire(c, i.getIntExtra("id", 0))
    }
}
