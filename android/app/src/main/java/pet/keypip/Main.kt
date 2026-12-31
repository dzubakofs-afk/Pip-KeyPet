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
import android.net.Uri
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.testTag
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import androidx.navigation.navDeepLink
import androidx.core.app.NotificationCompat
import androidx.core.content.ContextCompat
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import java.util.TimeZone

class PipApp : Application() {
    lateinit var hub: PipHub
    lateinit var talk: TalkSession
    @Volatile var uiVisible = false
    override fun onCreate() {
        super.onCreate()
        CrashReport.install(this)
        if (CrashReport.ttsProcess()) return
        hub = PipHub(this)
        talk = TalkSession(this, hub)
        val prefs = getSharedPreferences("pip", MODE_PRIVATE)
        val saved = prefs.getString("giga", null)
        val migrated = GigaUrl.migrate(saved)
        if (saved != migrated) prefs.edit().putString("giga", migrated).apply()
    }

    fun paired(): Boolean = !getSharedPreferences("pip", MODE_PRIVATE).getString("mac", null).isNullOrBlank()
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
            add(Manifest.permission.RECORD_AUDIO)
        }.filter { ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED }
        if (need.isNotEmpty()) ask.launch(need.toTypedArray()) else {
            hub.start()
            ContextCompat.startForegroundService(this, Intent(this, PipService::class.java))
        }
        setContent { PipTheme { Root(hub, this) } }
    }

    override fun onResume() {
        super.onResume()
        (application as PipApp).uiVisible = true
    }

    override fun onPause() {
        (application as PipApp).uiVisible = false
        super.onPause()
    }
}

private val tabs = pipTabs.map { it.id to it.label }

@OptIn(ExperimentalMaterial3Api::class)
@Composable
internal fun Root(hub: PipHub, activity: ComponentActivity) {
    var tick by remember { mutableIntStateOf(0) }
    val nav = rememberNavController()
    DisposableEffect(hub) {
        hub.heard = { tick++ }
        hub.phaseHeard = { tick++ }
        onDispose { hub.heard = {}; hub.phaseHeard = {} }
    }
    val prefs = activity.getSharedPreferences("pip", android.content.Context.MODE_PRIVATE)
    val celsius = prefs.getBoolean("c", true)
    KeepAliveHint(activity)
    val back by nav.currentBackStackEntryAsState()
    val route = back?.destination?.route ?: "home"
    val root = tabs.any { it.first == route }
    if (hub.phase != Phase.Connected && route == "home" && !prefs.getBoolean("demo", false) && hub.phase != Phase.Searching) {
        /* stay; the home screen still shows the link state and a way to the pairing log */
    }
    Scaffold(
        containerColor = Bg,
        topBar = {
            if (!root) TopAppBar(title = { Text("Пип") }, navigationIcon = {
                IconButton(onClick = { nav.popBackStack() }) { Icon(Icons.AutoMirrored.Filled.ArrowBack, "назад") }
            })
        },
        bottomBar = {
            PipBar(if (root) route else "") { id ->
                /* restoreState на «home» возвращал сохранённый стек и открывал погоду вместо дома */
                nav.navigate(id) {
                    popUpTo("home") { saveState = id != "home" }
                    launchSingleTop = true
                    restoreState = id != "home"
                }
            }
        },
    ) { pad ->
        NavHost(
            nav,
            startDestination = "home",
            modifier = Modifier.padding(pad),
            enterTransition = { fadeIn(tween(220)) + slideInHorizontally(tween(220)) { it / 10 } },
            exitTransition = { fadeOut(tween(160)) },
            popEnterTransition = { fadeIn(tween(220)) },
            popExitTransition = { fadeOut(tween(160)) + slideOutHorizontally(tween(160)) { it / 10 } },
        ) {
            composable("home", deepLinks = listOf(navDeepLink { uriPattern = "pip://home" })) {
                // tick читается на каждом экране: иначе страница не перерисовывается, когда связь меняет фазу.
                if (tick >= 0 && hub.phase != Phase.Connected && !prefs.getBoolean("demo", false))
                    PairScreen(hub.phase, hub.found, hub.log, { hub.start() }, { hub.connect(it) }, { hub.useDemo() })
                else HomeScreen(hub.state, hub.phase, {
                    if (hub.phase == Phase.Connected) hub.send(Protocol.op("find"))
                    else hub.note("Пип не на связи")
                }, { hub.send(Protocol.op("pet")) },
                    { hub.send(Protocol.set(mapOf("bright" to it))) }, { hub.send(Protocol.set(mapOf("vol" to it))) },
                    { nav.navigate("games") { popUpTo("home") { saveState = true }; launchSingleTop = true } },
                    { nav.navigate("settings") { popUpTo("home") { saveState = true }; launchSingleTop = true } },
                    { hub.send(Protocol.set(mapOf("mute" to if (hub.state.mute) 0 else 1))) }) {
                    nav.navigate(if (it == Dest.About) "about" else it.name.lowercase())
                }
            }
            composable("weather") {
                if (tick < 0) return@composable
                WeatherScreen(hub.state, celsius, hub.weather, hub.weatherNote, { prefs.edit().putBoolean("c", it).apply() }) { city ->
                    prefs.edit().putString("city", city.ifBlank { "Москва" }).apply()
                    hub.pushWeather(city)
                }
            }
            composable("look") {
                if (tick < 0) return@composable
                LookScreen(hub.state, { hub.send(Protocol.set(mapOf("theme" to it))) }, { hub.send(Protocol.set(mapOf("menu" to it))) },
                    { hub.send(Protocol.set(mapOf("click" to if (it) 1 else 0))) })
            }
            composable("games") {
                if (tick < 0) return@composable
                GamesScreen(hub.state, { hub.send(Protocol.op("open", mapOf("id" to it))) }) { hub.send(Protocol.op("open", mapOf("id" to "maze"))) }
            }
            composable("talk") {
                if (tick < 0) return@composable
                TalkScreen(hub)
            }
            composable("settings") {
                if (tick < 0) return@composable
                var findNote by remember { mutableStateOf("") }
                SettingsScreen(hub.state,
                    { hub.send(Protocol.set(mapOf("bright" to it))) },
                    { hub.send(Protocol.set(mapOf("power" to it))) },
                    { hub.send(Protocol.set(mapOf("vol" to it))) },
                    { hub.send(Protocol.set(mapOf("eco" to if (it) 1 else 0))) },
                    { hub.send(Protocol.set(mapOf("chime" to if (it) 1 else 0))) },
                    { hub.send(Protocol.set(mapOf("privacy" to it))) },
                    { hub.send(Protocol.op("link", mapOf("i" to "0", "url" to it))) },
                    { hub.send(Protocol.op("reset")) },
                    { nav.navigate("about") },
                    { hub.send(Protocol.set(mapOf("mute" to if (hub.state.mute) 0 else 1))) },
                    { nav.navigate("neural") },
                    {
                        if (hub.phase == Phase.Connected) {
                            hub.send(Protocol.op("find"))
                            findNote = "Пип зовёт…"
                        } else findNote = "Пип не на связи"
                    },
                    findNote,
                    { hub.send(Protocol.set(mapOf("pttsnd" to if (it) 1 else 0))) })
            }
            composable("neural") {
                if (tick < 0) return@composable
                NeuralScreen({ nav.navigate("memory") }, { nav.navigate("reminders") })
            }
            composable("memory") {
                if (tick < 0) return@composable
                MemoryScreen()
            }
            composable("reminders") {
                if (tick < 0) return@composable
                RemindersScreen()
            }
            composable("about") {
                if (tick < 0) return@composable
                AboutScreen(hub.state, hub.phase, hub.weather)
            }
            composable("pair") {
                if (tick < 0) return@composable
                PairScreen(hub.phase, hub.found, hub.log, { hub.start() }, { hub.connect(it) }, { hub.useDemo(); nav.popBackStack() })
            }
        }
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

class WeatherFail(val why: String) : Exception(why)

fun openMeteo(city: String, celsius: Boolean): Pair<String, WeatherNow> {
    val want = city.ifBlank { "Москва" }
    val q = URLEncoder.encode(want, "UTF-8")
    /* Без language=ru Open-Meteo не находит «Москва» и «Алматы»: ответ пустой, широты нет. */
    val geo = geoSearch(q, "ru") ?: geoSearch(q, "en")
        ?: throw WeatherFail("Не нашёл город «$want». Проверьте написание.")
    val lat = num(geo, "latitude") ?: throw WeatherFail("У города «$want» нет координат.")
    val lon = num(geo, "longitude") ?: throw WeatherFail("У города «$want» нет координат.")
    val name = Protocol.strField(geo, "name") ?: want
    val fc = http("https://api.open-meteo.com/v1/forecast?latitude=$lat&longitude=$lon&current=temperature_2m,relative_humidity_2m,weather_code&daily=temperature_2m_max,temperature_2m_min,weather_code&forecast_days=5&timezone=auto")
        ?: throw WeatherFail("Прогноз не скачался. Проверьте интернет.")
    val t = num(fc, "temperature_2m") ?: throw WeatherFail("В прогнозе нет температуры.")
    val hum = (num(fc, "relative_humidity_2m") ?: 0.0).toInt()
    val wmo = (num(fc, "weather_code") ?: 0.0).toInt()
    val code = wmoToOwm(wmo)
    val hi = num(fc, "temperature_2m_max") ?: t
    val lo = num(fc, "temperature_2m_min") ?: t
    fun k(c: Double) = (c + 273.15).toInt()
    val line = Protocol.weather(k(t), code, hum, k(hi), k(lo), name, if (celsius) "C" else "F")
    return line to WeatherNow(name, t.toInt(), code, hum, daily(fc))
}

private fun geoSearch(q: String, lang: String): String? {
    val geo = http("https://geocoding-api.open-meteo.com/v1/search?name=$q&count=1&language=$lang")
        ?: throw WeatherFail("Город не удалось найти: нет ответа от Open-Meteo.")
    return if (geo.contains("\"results\"")) geo else null
}

private fun daily(json: String): List<ForecastDay> {
    fun arr(key: String): List<String> {
        val from = json.indexOf("\"daily\"")
        val i = json.indexOf("\"$key\"", if (from < 0) 0 else from)
        if (i < 0) return emptyList()
        val a = json.indexOf('[', i)
        val b = json.indexOf(']', a)
        if (a < 0 || b < 0) return emptyList()
        return json.substring(a + 1, b).split(',').map { it.trim().trim('"') }
    }
    val time = arr("time")
    val hi = arr("temperature_2m_max")
    val lo = arr("temperature_2m_min")
    val code = arr("weather_code")
    val names = listOf("вс", "пн", "вт", "ср", "чт", "пт", "сб")
    return time.indices.take(5).map { i ->
        val label = try {
            val d = java.time.LocalDate.parse(time[i])
            names[d.dayOfWeek.value % 7]
        } catch (_: Exception) { "${i + 1}" }
        ForecastDay(label, hi.getOrNull(i)?.toDoubleOrNull()?.toInt() ?: 0, lo.getOrNull(i)?.toDoubleOrNull()?.toInt() ?: 0, wmoToOwm(code.getOrNull(i)?.toDoubleOrNull()?.toInt() ?: 0))
    }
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
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val ch = "pip"
        val nm = getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= 26) nm.createNotificationChannel(NotificationChannel(ch, "Пип", NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java).setData(Uri.parse("pip://home")), PendingIntent.FLAG_IMMUTABLE)
        val n: Notification = NotificationCompat.Builder(this, ch).setContentTitle("Пип").setContentText("Пип на связи").setSmallIcon(android.R.drawable.stat_sys_data_bluetooth).setContentIntent(open).setOngoing(true).build()
        try {
            if (Build.VERSION.SDK_INT >= 29) startForeground(7, n, android.content.pm.ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
            else startForeground(7, n)
        } catch (_: Exception) { }
        val app = application as PipApp
        val hub = app.hub
        try { hub.start() } catch (_: SecurityException) { }
        app.talk.attach()
        app.talk.watchIdle()
        PipAlarms.reschedule(this)
        hub.note("talk service: started")
        mindLoop(app)
        if (!loop) {
            loop = true
            Thread {
                val prefs = getSharedPreferences("pip", MODE_PRIVATE)
                while (!Thread.currentThread().isInterrupted) {
                    try { Thread.sleep(45 * 60 * 1000L) } catch (_: InterruptedException) { break }
                    try {
                        val city = prefs.getString("city", null) ?: "Москва"
                        hub.pushWeather(city)
                    } catch (_: Exception) { }
                }
            }.start()
        }
        val zone = TimeZone.getDefault().rawOffset / 60000
        (application as PipApp).hub.send(Protocol.op("time", mapOf("unix" to (System.currentTimeMillis() / 1000).toString(), "tz" to zone.toString())))
        return START_STICKY
    }

    private fun mindLoop(app: PipApp) {
        if (mind) return
        mind = true
        Thread {
            while (mind) {
                try { Thread.sleep(60_000) } catch (_: InterruptedException) { break }
                try { tickMind(app) } catch (_: Exception) { }
            }
        }.start()
    }

    private fun tickMind(app: PipApp) {
        val cfg = PipMind.cfg(app)
        val cal = java.util.Calendar.getInstance()
        val hour = cal.get(java.util.Calendar.HOUR_OF_DAY)
        if (!cfg.proactive) return
        if (PipMind.quiet(hour, cfg.quietFrom, cfg.quietTo)) return
        if (app.hub.phase != Phase.Connected) return
        val prefs = getSharedPreferences("pip", MODE_PRIVATE)
        val day = PipMind.dayKey()
        if (prefs.getString("nn_day", "") != day) prefs.edit().putString("nn_day", day).putInt("nn_pro_n", 0).putInt("nn_walk_count", 0).apply()
        val used = prefs.getInt("nn_pro_n", 0)
        if (used >= cfg.proactivePerDay) return
        if (cfg.walk && hour == cfg.walkHour && prefs.getInt("nn_walk_count", 0) < cfg.walkPerDay) {
            val steps = app.hub.state.steps
            val line = when {
                steps < cfg.walkSteps -> "Мало шагов, пойдём гулять?"
                steps > prefs.getInt("nn_best", 0) -> "Новый рекорд шагов, я горжусь."
                else -> null
            }
            if (steps > prefs.getInt("nn_best", 0)) prefs.edit().putInt("nn_best", steps).apply()
            if (line != null) {
                prefs.edit().putInt("nn_walk_count", prefs.getInt("nn_walk_count", 0) + 1).putInt("nn_pro_n", used + 1).apply()
                app.hub.send(Protocol.op("remind", mapOf("text" to line)))
                app.talk.proactive(line, if (steps < cfg.walkSteps) "sad" else "happy")
                app.hub.note("talk service: walk")
            }
        }
        if (cfg.diary && hour == cfg.diaryHour && prefs.getString("nn_diary_day", "") != day) {
            prefs.edit().putString("nn_diary_day", day).putInt("nn_pro_n", prefs.getInt("nn_pro_n", 0) + 1).apply()
            app.talk.proactive("Как прошёл день?", "curious")
            app.hub.note("talk service: diary")
        }
    }

    companion object {
        @Volatile var loop = false
        @Volatile var mind = false
    }
}

@Composable
private fun KeepAliveHint(activity: ComponentActivity) {
    val prefs = activity.getSharedPreferences("pip", android.content.Context.MODE_PRIVATE)
    val testing = Build.FINGERPRINT.contains("robolectric")
    var battery by remember { mutableStateOf(!testing && !prefs.getBoolean("asked_battery", false) && !ignoringBattery(activity)) }
    var honor by remember { mutableStateOf(!testing && !prefs.getBoolean("asked_honor", false) && honorPhone()) }
    if (battery) AlertDialog(
        onDismissRequest = {
            prefs.edit().putBoolean("asked_battery", true).apply()
            battery = false
        },
        title = { Text("Чтобы Пип слышал всегда") },
        text = { Text("Разговор идёт, даже когда экран выключен. Разрешите приложению работать без оптимизации батареи.") },
        confirmButton = {
            androidx.compose.material3.TextButton({
                prefs.edit().putBoolean("asked_battery", true).apply()
                battery = false
                askIgnoreBattery(activity)
            }) { Text("Разрешить") }
        },
        dismissButton = {
            androidx.compose.material3.TextButton({
                prefs.edit().putBoolean("asked_battery", true).apply()
                battery = false
            }) { Text("Позже") }
        },
    )
    else if (honor) AlertDialog(
        onDismissRequest = {
            prefs.edit().putBoolean("asked_honor", true).apply()
            honor = false
        },
        title = { Text("Автозапуск на HONOR") },
        text = { Text("На MagicOS откройте автозапуск приложения Пип, иначе после перезагрузки разговор может не подняться.") },
        confirmButton = {
            androidx.compose.material3.TextButton({
                prefs.edit().putBoolean("asked_honor", true).apply()
                honor = false
                openHonorLaunch(activity)
            }) { Text("Открыть настройки") }
        },
        dismissButton = {
            androidx.compose.material3.TextButton({
                prefs.edit().putBoolean("asked_honor", true).apply()
                honor = false
            }) { Text("Позже") }
        },
    )
}

private fun ignoringBattery(ctx: android.content.Context): Boolean {
    if (Build.VERSION.SDK_INT < 23) return true
    val pm = ctx.getSystemService(android.os.PowerManager::class.java) ?: return true
    return pm.isIgnoringBatteryOptimizations(ctx.packageName)
}

private fun askIgnoreBattery(activity: ComponentActivity) {
    if (Build.VERSION.SDK_INT < 23) return
    try {
        activity.startActivity(
            Intent(android.provider.Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS)
                .setData(Uri.parse("package:${activity.packageName}")),
        )
    } catch (_: Exception) {
        activity.startActivity(Intent(android.provider.Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS))
    }
}

private fun honorPhone(): Boolean {
    val m = (Build.MANUFACTURER + " " + Build.BRAND).lowercase()
    return "honor" in m || "huawei" in m || "hihonor" in m
}

private fun openHonorLaunch(activity: ComponentActivity) {
    val tries = listOf(
        Intent().setClassName("com.hihonor.systemmanager", "com.huawei.systemmanager.startupmgr.ui.StartupNormalAppListActivity"),
        Intent().setClassName("com.huawei.systemmanager", "com.huawei.systemmanager.startupmgr.ui.StartupNormalAppListActivity"),
        Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS).setData(Uri.parse("package:${activity.packageName}")),
    )
    for (intent in tries) {
        try {
            activity.startActivity(intent)
            return
        } catch (_: Exception) { }
    }
}

class Boot : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) {
        val action = i.action ?: return
        val btOn = action == android.bluetooth.BluetoothAdapter.ACTION_STATE_CHANGED &&
            i.getIntExtra(android.bluetooth.BluetoothAdapter.EXTRA_STATE, -1) == android.bluetooth.BluetoothAdapter.STATE_ON
        if (action != Intent.ACTION_BOOT_COMPLETED && !btOn) return
        val paired = !c.getSharedPreferences("pip", Context.MODE_PRIVATE).getString("mac", null).isNullOrBlank()
        if (!paired) return
        ContextCompat.startForegroundService(c, Intent(c, PipService::class.java))
    }
}

class PipNotes : NotificationListenerService() {
    override fun onNotificationPosted(sbn: StatusBarNotification) {
        try {
            val prefs = getSharedPreferences("pip", MODE_PRIVATE)
            val title = sbn.notification.extras.getCharSequence("android.title")?.toString() ?: ""
            val text = sbn.notification.extras.getCharSequence("android.text")?.toString() ?: ""
            val app = packageManager.getApplicationLabel(packageManager.getApplicationInfo(sbn.packageName, 0)).toString()
            PipNotesStore.add(this, app, title, text)
            val allow = prefs.getStringSet("apps", emptySet()) ?: return
            if (sbn.packageName !in allow) return
            (application as PipApp).hub.send(Protocol.op("notify", mapOf("app" to app, "title" to title, "body" to text)))
        } catch (_: Exception) { }
    }
}
