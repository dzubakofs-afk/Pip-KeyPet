package pet.keypip

import android.app.ActivityManager
import android.app.Application
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build
import java.io.File
import java.io.PrintWriter
import java.io.StringWriter
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

object CrashReport {
    private const val FILE = "pip-crash.txt"

    fun ttsProcess(): Boolean {
        val name = if (Build.VERSION.SDK_INT >= 28) Application.getProcessName()
        else java.io.File("/proc/self/cmdline").readText().trim { it <= ' ' || it == '\u0000' }
        return name.endsWith(":tts")
    }

    fun install(app: Application) {
        val prev = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            note(app, "java ${thread.name}", error)
            prev?.uncaughtException(thread, error)
        }
        if (!ttsProcess()) collectExits(app)
    }

    fun note(ctx: Context, where: String, error: Throwable) {
        val sw = StringWriter()
        error.printStackTrace(PrintWriter(sw))
        append(ctx, "$where\n$sw")
    }

    fun text(ctx: Context): String {
        val file = File(ctx.filesDir, FILE)
        return if (file.isFile) file.readText() else ""
    }

    fun clear(ctx: Context) {
        File(ctx.filesDir, FILE).delete()
    }

    private fun collectExits(app: Application) {
        if (Build.VERSION.SDK_INT < 30) return
        try {
            val am = app.getSystemService(ActivityManager::class.java) ?: return
            val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
            val seen = prefs.getLong("crash_seen", 0L)
            var newest = seen
            val reasons = am.getHistoricalProcessExitReasons(app.packageName, 0, 8)
            for (info in reasons) {
                if (info.timestamp <= seen) continue
                if (info.timestamp > newest) newest = info.timestamp
                val crash = info.reason == ApplicationExitInfo.REASON_CRASH ||
                    info.reason == ApplicationExitInfo.REASON_CRASH_NATIVE ||
                    info.reason == ApplicationExitInfo.REASON_ANR
                if (!crash) continue
                val trace = try {
                    info.traceInputStream?.bufferedReader()?.use { it.readText() }.orEmpty()
                } catch (_: Throwable) { "" }
                append(
                    app,
                    "exit reason=${info.reason} status=${info.status} process=${info.processName}\n${info.description.orEmpty()}\n$trace",
                )
            }
            if (newest > seen) prefs.edit().putLong("crash_seen", newest).apply()
        } catch (_: Throwable) {}
    }

    private fun append(ctx: Context, body: String) {
        try {
            val file = File(ctx.filesDir, FILE)
            val stamp = SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.US).format(Date())
            val prev = if (file.isFile) file.readText() else ""
            val next = "$stamp\n$body\n\n$prev"
            file.writeText(next.take(24000))
        } catch (_: Throwable) {}
    }
}
