package pet.keypip

import android.Manifest
import android.app.Application
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.IBinder
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.core.app.NotificationCompat
import androidx.core.content.ContextCompat
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import java.util.TimeZone

class PipApp : Application() {
    lateinit var hub: PipHub
    override fun onCreate() {
        super.onCreate()
        hub = PipHub(this)
    }
}

class MainActivity : ComponentActivity() {
    private val ask = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        (application as PipApp).hub.start()
        ContextCompat.startForegroundService(this, Intent(this, PipService::class.java))
    }

    override fun onCreate(savedInstanceState: android.os.Bundle?) {
        super.onCreate(savedInstanceState)
        val hub = (application as PipApp).hub
        val need = buildList {
            if (Build.VERSION.SDK_INT >= 31) { add(Manifest.permission.BLUETOOTH_SCAN); add(Manifest.permission.BLUETOOTH_CONNECT) }
            else { add(Manifest.permission.ACCESS_COARSE_LOCATION); add(Manifest.permission.ACCESS_FINE_LOCATION) }
            if (Build.VERSION.SDK_INT >= 33) add(Manifest.permission.POST_NOTIFICATIONS)
        }.filter { ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED }
        if (need.isNotEmpty()) ask.launch(need.toTypedArray()) else {
            hub.start()
            ContextCompat.startForegroundService(this, Intent(this, PipService::class.java))
        }
        setContent { PipTheme { Root(hub, this) } }
    }
}

@Composable
private fun Root(hub: PipHub, activity: MainActivity) {
    var rev by remember { mutableIntStateOf(0) }
    var dest by remember { androidx.compose.runtime.mutableStateOf(Dest.Home) }
    DisposableEffect(hub) {
        hub.heard = { rev++ }
        hub.phaseHeard = { rev++ }
        onDispose { }
    }
    rev.let { }
    val prefs = activity.getSharedPreferences("pip", android.content.Context.MODE_PRIVATE)
    val celsius = prefs.getBoolean("c", true)
    if (hub.phase != Phase.Connected && dest == Dest.Home && !prefs.getBoolean("demo", false)) dest = Dest.Pair
    when (dest) {
        Dest.Pair -> PairScreen(hub.phase, { hub.start() }, { hub.useDemo(); dest = Dest.Home })
        Dest.Home -> HomeScreen(hub.state, hub.phase, { hub.send(Protocol.op("find")) }, { hub.send(Protocol.op("pet")) }) { dest = it }
        Dest.Weather -> WeatherScreen(hub.state, celsius, { prefs.edit().putBoolean("c", it).apply() }) { city ->
            prefs.edit().putString("city", city).apply()
            Thread {
                try {
                    val line = openMeteo(city, prefs.getBoolean("c", true)) ?: return@Thread
                    hub.send(line)
                } catch (_: Exception) { }
            }.start()
        }
        Dest.Look -> LookScreen(hub.state,
            { hub.send(Protocol.set(mapOf("theme" to it))) },
            { hub.send(Protocol.set(mapOf("menu" to it))) },
            { hub.send(Protocol.set(mapOf("click" to if (it) 1 else 0))) })
        Dest.Games -> GamesScreen(hub.state, { hub.send(Protocol.op("open", mapOf("id" to it))) }) {
            hub.send(Protocol.op("open", mapOf("id" to "maze")))
        }
        Dest.Settings -> SettingsScreen(hub.state,
            { hub.send(Protocol.set(mapOf("bright" to it))) },
            { hub.send(Protocol.set(mapOf("power" to it))) },
            { hub.send(Protocol.set(mapOf("vol" to it))) },
            { hub.send(Protocol.set(mapOf("eco" to if (it) 1 else 0))) },
            { hub.send(Protocol.set(mapOf("chime" to if (it) 1 else 0))) },
            { hub.send(Protocol.set(mapOf("privacy" to it))) },
            { hub.send(Protocol.op("link", mapOf("i" to "0", "url" to it))) },
            { hub.send(Protocol.op("reset")) })
        Dest.About -> AboutScreen(hub.state)
    }
}

fun wmoToOwm(code: Int) = when (code) {
    0 -> 800
    1, 2 -> 801
    3 -> 803
    45, 48 -> 741
    in 51..57 -> 301
    in 61..67, in 80..82 -> 500
    in 71..77, in 85..86 -> 601
    in 95..99 -> 211
    else -> 800
}

fun openMeteo(city: String, celsius: Boolean): String? {
    return try {
        val q = URLEncoder.encode(city.ifBlank { "Almaty" }, "UTF-8")
        val geo = http("https://geocoding-api.open-meteo.com/v1/search?name=$q&count=1") ?: return null
        val lat = num(geo, "latitude") ?: return null
        val lon = num(geo, "longitude") ?: return null
        val name = Protocol.strField(geo, "name") ?: city
        val fc = http("https://api.open-meteo.com/v1/forecast?latitude=$lat&longitude=$lon&current=temperature_2m,relative_humidity_2m,weather_code&daily=temperature_2m_max,temperature_2m_min&timezone=auto") ?: return null
        val t = num(fc, "temperature_2m") ?: return null
        val hum = (num(fc, "relative_humidity_2m") ?: 0.0).toInt()
        val code = wmoToOwm((num(fc, "weather_code") ?: 0.0).toInt())
        val hi = num(fc, "temperature_2m_max") ?: t
        val lo = num(fc, "temperature_2m_min") ?: t
        fun k(c: Double) = (c + 273.15).toInt()
        Protocol.weather(k(t), code, hum, k(hi), k(lo), name, if (celsius) "C" else "F")
    } catch (_: Exception) { null }
}

private fun http(url: String): String? {
    val c = (URL(url).openConnection() as HttpURLConnection).apply { connectTimeout = 8000; readTimeout = 8000 }
    return try { if (c.responseCode != 200) null else c.inputStream.bufferedReader().readText() } finally { c.disconnect() }
}

private fun num(json: String, key: String): Double? {
    val i = json.indexOf("\"$key\"")
    if (i < 0) return null
    val tail = json.substring(i + key.length + 2)
    val m = Regex("""-?\d+(\.\d+)?""").find(tail) ?: return null
    return m.value.toDoubleOrNull()
}

class PipService : Service() {
    override fun onBind(intent: Intent?): IBinder? = null
    companion object { @Volatile var loop = false }
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val ch = "pip"
        val nm = getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= 26) nm.createNotificationChannel(NotificationChannel(ch, "Пип", NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val n: Notification = NotificationCompat.Builder(this, ch).setContentTitle("Пип").setContentText("Держим связь").setSmallIcon(android.R.drawable.stat_sys_data_bluetooth).setContentIntent(open).build()
        try {
            if (Build.VERSION.SDK_INT >= 29) startForeground(7, n, android.content.pm.ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
            else startForeground(7, n)
        } catch (_: Exception) { }
        val hub = (application as PipApp).hub
        try { hub.start() } catch (_: SecurityException) { }
        if (!loop) {
            loop = true
            Thread {
                val prefs = getSharedPreferences("pip", MODE_PRIVATE)
                while (!Thread.currentThread().isInterrupted) {
                    try { Thread.sleep(45 * 60 * 1000L) } catch (_: InterruptedException) { break }
                    try {
                        val city = prefs.getString("city", null) ?: continue
                        val line = openMeteo(city, prefs.getBoolean("c", true)) ?: continue
                        hub.send(line)
                    } catch (_: Exception) { }
                }
            }.start()
        }
        val zone = TimeZone.getDefault().rawOffset / 60000
        (application as PipApp).hub.send(Protocol.op("time", mapOf("unix" to (System.currentTimeMillis() / 1000).toString(), "tz" to zone.toString())))
        return START_STICKY
    }
}

class Boot : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) {
        if (i.action == Intent.ACTION_BOOT_COMPLETED) ContextCompat.startForegroundService(c, Intent(c, PipService::class.java))
    }
}

class PipNotes : NotificationListenerService() {
    override fun onNotificationPosted(sbn: StatusBarNotification) {
        try {
            val prefs = getSharedPreferences("pip", MODE_PRIVATE)
            val allow = prefs.getStringSet("apps", emptySet()) ?: return
            if (sbn.packageName !in allow) return
            val title = sbn.notification.extras.getCharSequence("android.title")?.toString() ?: ""
            val text = sbn.notification.extras.getCharSequence("android.text")?.toString() ?: ""
            val app = packageManager.getApplicationLabel(packageManager.getApplicationInfo(sbn.packageName, 0)).toString()
            (application as PipApp).hub.send(Protocol.op("notify", mapOf("app" to app, "title" to title, "body" to text)))
        } catch (_: Exception) { }
    }
}
