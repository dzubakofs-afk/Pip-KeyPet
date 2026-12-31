package pet.keypip

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.AcUnit
import androidx.compose.material.icons.filled.BatteryChargingFull
import androidx.compose.material.icons.filled.BatteryFull
import androidx.compose.material.icons.filled.Bedtime
import androidx.compose.material.icons.filled.Casino
import androidx.compose.material.icons.filled.Cloud
import androidx.compose.material.icons.filled.Favorite
import androidx.compose.material.icons.filled.Gesture
import androidx.compose.material.icons.filled.Paid
import androidx.compose.material.icons.filled.RecordVoiceOver
import androidx.compose.material.icons.outlined.RecordVoiceOver
import androidx.compose.material.icons.filled.Route
import androidx.compose.material.icons.filled.ViewModule
import androidx.compose.material.icons.filled.Warning
import androidx.compose.material.icons.filled.Grain
import androidx.compose.material.icons.filled.GridView
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.Palette
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Thunderstorm
import androidx.compose.material.icons.filled.VolumeOff
import androidx.compose.material.icons.filled.VolumeUp
import androidx.compose.material.icons.filled.WaterDrop
import androidx.compose.material.icons.filled.WbSunny
import androidx.compose.material.icons.outlined.Brightness6
import androidx.compose.material.icons.outlined.Cloud
import androidx.compose.material.icons.outlined.Home
import androidx.compose.material.icons.outlined.Palette
import androidx.compose.material.icons.outlined.Settings
import androidx.compose.material.icons.outlined.SportsEsports
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextField
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import android.content.ClipData
import android.content.ClipboardManager
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

val Ink = Color(0xFFF3F0EA)
val Dim = Color(0xFFB0ACA4)
val Bg = Color(0xFF0B0B0D)
val Card = Color(0xFF17171B)
val Acc = Color(0xFFFF5A1F)
val Good = Color(0xFF30D158)

data class ForecastDay(val label: String, val hi: Int, val lo: Int, val code: Int)

data class WeatherNow(
    val city: String = "",
    val temp: Int? = null,
    val code: Int = 800,
    val hum: Int = 0,
    val days: List<ForecastDay> = emptyList(),
)

enum class Dest { Pair, Home, Weather, Look, Games, Settings, About }

fun moodRu(m: String) = when (m) {
    "happy" -> "рад"
    "content", "comfy" -> "спокоен"
    "sad", "gloomy", "lonely" -> "грустит"
    "angry", "rage" -> "злится"
    "asleep", "sleepy" -> "спит"
    "surprised", "shocked", "amazed" -> "удивлён"
    "love" -> "нежность"
    "find" -> "зовёт"
    "pet" -> "играет"
    else -> if (m.isBlank()) "рядом" else m
}

fun moodGlow(m: String) = when (m) {
    "happy", "love", "pet" -> Color(0xFFFFB15A)
    "sad", "gloomy", "lonely" -> Color(0xFF6EA8FF)
    "angry", "rage" -> Color(0xFFFF5A5A)
    "asleep", "sleepy" -> Color(0xFF8B86C9)
    "surprised", "shocked", "amazed", "find" -> Color(0xFFFFE08A)
    else -> Color(0xFFFF8A4C)
}

fun skyName(code: Int) = when (code) {
    in 200..299 -> "гроза"
    in 300..399 -> "морось"
    in 500..599 -> "дождь"
    in 600..699 -> "снег"
    in 700..799 -> "дымка"
    800 -> "ясно"
    else -> "облачно"
}

fun skyIcon(code: Int): ImageVector = when (code) {
    in 200..299 -> Icons.Filled.Thunderstorm
    in 300..599 -> Icons.Filled.Grain
    in 600..699 -> Icons.Filled.AcUnit
    in 700..799 -> Icons.Filled.WaterDrop
    800 -> Icons.Filled.WbSunny
    else -> Icons.Filled.Cloud
}

private val PipType = Typography(
    headlineLarge = TextStyle(fontSize = 32.sp, fontWeight = FontWeight.SemiBold, color = Ink),
    titleLarge = TextStyle(fontSize = 22.sp, fontWeight = FontWeight.SemiBold, color = Ink),
    titleMedium = TextStyle(fontSize = 16.sp, fontWeight = FontWeight.Medium, color = Ink),
    bodyLarge = TextStyle(fontSize = 16.sp, color = Ink),
    bodyMedium = TextStyle(fontSize = 14.sp, color = Dim),
    labelLarge = TextStyle(fontSize = 14.sp, fontWeight = FontWeight.Medium, color = Ink),
)

@Composable
fun PipTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = darkColorScheme(
            background = Bg, surface = Card, primary = Acc, onPrimary = Color.Black,
            onBackground = Ink, onSurface = Ink, secondary = Dim,
        ),
        typography = PipType,
    ) { Box(Modifier.fillMaxSize().background(Bg)) { content() } }
}

@Composable
fun PipFace(mood: String, modifier: Modifier = Modifier) {
    val blink = rememberInfiniteTransition(label = "blink")
    val lid by blink.animateFloat(
        initialValue = 1f,
        targetValue = 0.08f,
        animationSpec = infiniteRepeatable(tween(140, easing = LinearEasing, delayMillis = 2600), RepeatMode.Reverse),
        label = "lid",
    )
    val glow = moodGlow(mood)
    Canvas(modifier) {
        val w = size.width
        drawCircle(Brush.radialGradient(listOf(glow.copy(alpha = 0.55f), Color.Transparent), radius = w * 0.62f), radius = w * 0.62f)
        drawCircle(Color(0xFF050506), radius = w * 0.46f)
        drawCircle(glow.copy(alpha = 0.35f), radius = w * 0.46f, style = androidx.compose.ui.graphics.drawscope.Stroke(width = w * 0.018f))
        val asleep = mood == "asleep" || mood == "sleepy"
        val sad = mood == "sad" || mood == "gloomy" || mood == "lonely"
        val angry = mood == "angry" || mood == "rage"
        val wow = mood == "surprised" || mood == "shocked" || mood == "amazed"
        val open = if (asleep) 0.12f else lid
        val h = when {
            asleep -> w * 0.035f
            sad -> w * 0.15f
            wow -> w * 0.26f
            else -> w * 0.20f
        } * open
        val y = w * 0.40f
        val rw = if (wow) w * 0.16f else w * 0.13f
        listOf(w * 0.30f, w * 0.57f).forEach { x ->
            drawRoundRect(Color.White, Offset(x, y), Size(rw, h.coerceAtLeast(w * 0.02f)), CornerRadius(rw, rw))
        }
        if (angry) {
            drawLine(Acc, Offset(w * 0.28f, w * 0.34f), Offset(w * 0.44f, w * 0.40f), w * 0.025f, StrokeCap.Round)
            drawLine(Acc, Offset(w * 0.72f, w * 0.34f), Offset(w * 0.56f, w * 0.40f), w * 0.025f, StrokeCap.Round)
        }
    }
}

data class TabSpec(val id: String, val label: String, val on: ImageVector, val off: ImageVector)

val pipTabs = listOf(
    TabSpec("home", "Дом", Icons.Filled.Home, Icons.Outlined.Home),
    TabSpec("talk", "Речь", Icons.Filled.RecordVoiceOver, Icons.Outlined.RecordVoiceOver),
    TabSpec("weather", "Погода", Icons.Filled.Cloud, Icons.Outlined.Cloud),
    TabSpec("look", "Вид", Icons.Filled.Palette, Icons.Outlined.Palette),
    TabSpec("games", "Игры", Icons.Filled.SportsEsports, Icons.Outlined.SportsEsports),
    TabSpec("settings", "Настройки", Icons.Filled.Settings, Icons.Outlined.Settings),
)

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun PipChrome(tab: String, showBack: Boolean, onBack: () -> Unit = {}, content: @Composable () -> Unit) {
    Scaffold(containerColor = Bg, topBar = {
        if (showBack) TopAppBar(title = { Text("Пип") }, navigationIcon = {
            IconButton(onClick = onBack) { Icon(Icons.AutoMirrored.Filled.ArrowBack, "назад") }
        })
    }, bottomBar = {
        PipBar(tab) {}
    }) { pad -> Box(Modifier.padding(pad)) { content() } }
}

@Composable
fun PipBar(tab: String, onTab: (String) -> Unit) {
    NavigationBar(containerColor = Color(0xFF121216), tonalElevation = 0.dp) {
        pipTabs.forEach { spec ->
            val selected = spec.id == tab
            NavigationBarItem(
                modifier = Modifier.testTag("tab-${spec.id}"),
                selected = selected,
                onClick = { onTab(spec.id) },
                icon = { Icon(if (selected) spec.on else spec.off, spec.label) },
                label = { Text(spec.label, maxLines = 1, overflow = TextOverflow.Clip, fontSize = 11.sp) },
                colors = NavigationBarItemDefaults.colors(
                    selectedIconColor = Acc, selectedTextColor = Ink, indicatorColor = Acc.copy(alpha = 0.18f),
                    unselectedIconColor = Dim, unselectedTextColor = Dim,
                ),
            )
        }
    }
}

@Composable
fun Screen(title: String, content: @Composable () -> Unit) {
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 12.dp, vertical = 8.dp)) {
        Text(title, style = MaterialTheme.typography.titleMedium, modifier = Modifier.testTag("title-$title"))
        Spacer(Modifier.height(6.dp))
        content()
        Spacer(Modifier.height(8.dp))
    }
}

@Composable
fun CardBox(content: @Composable androidx.compose.foundation.layout.ColumnScope.() -> Unit) {
    Column(
        Modifier.fillMaxWidth().padding(vertical = 4.dp).clip(RoundedCornerShape(16.dp)).background(Card).padding(horizontal = 12.dp, vertical = 10.dp),
    ) { content() }
}

@Composable
fun AccButton(text: String, onClick: () -> Unit) {
    Button(
        onClick,
        colors = ButtonDefaults.buttonColors(containerColor = Acc, contentColor = Color.Black),
        modifier = Modifier.fillMaxWidth().height(48.dp),
        shape = RoundedCornerShape(14.dp),
    ) { Text(text) }
}

@Composable
fun SectionLabel(text: String) {
    Text(text, style = MaterialTheme.typography.labelSmall, color = Dim, modifier = Modifier.padding(top = 8.dp, bottom = 2.dp, start = 4.dp))
}

@Composable
fun InlineSlider(label: String, value: String, slider: @Composable () -> Unit) {
    Row(Modifier.fillMaxWidth().padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(label, color = Dim, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
        Text(value, color = Ink, style = MaterialTheme.typography.bodySmall)
    }
    slider()
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun PipSlider(value: Float, range: ClosedFloatingPointRange<Float>, onChange: (Float) -> Unit, onDone: () -> Unit) {
    Slider(
        value = value,
        onValueChange = onChange,
        onValueChangeFinished = onDone,
        valueRange = range,
        colors = SliderDefaults.colors(thumbColor = Acc, activeTrackColor = Acc, inactiveTrackColor = Color(0xFF2A2A30)),
        thumb = {
            Box(Modifier.size(22.dp).clip(CircleShape).background(Acc))
        },
        track = { state ->
            SliderDefaults.Track(sliderState = state, colors = SliderDefaults.colors(activeTrackColor = Acc, inactiveTrackColor = Color(0xFF2A2A30)), drawStopIndicator = null)
        },
    )
}

@Composable
fun PairScreen(phase: Phase, devices: List<Seen>, log: String, onScan: () -> Unit, onPick: (String) -> Unit, onDemo: () -> Unit) {
    Screen("Связь") {
        val text = when (phase) {
            Phase.Off -> "Bluetooth выключен. Включите его и вернитесь."
            Phase.NeedPermission -> "Нужно разрешение на устройства рядом. Без него поиск не начнётся."
            Phase.NeedLocation -> "На Android 11 и старше включите геолокацию: без неё поиск пустой."
            Phase.Searching -> "На Пипе откройте Bluetooth и нажмите верхнюю кнопку: две минуты он виден новым. Ниже все устройства рядом. Пип подсвечен."
            Phase.Connecting -> "Соединяемся."
            Phase.Bonding -> "Подтвердите код верхней кнопкой на Пипе."
            Phase.Connected -> "Пип на связи."
            Phase.Lost -> "Связь пропала. Журнал ниже можно скопировать."
        }
        val title = when (phase) {
            Phase.Off -> "Bluetooth выключен"
            Phase.Searching -> "Ищем Пипа"
            Phase.Connecting, Phase.Bonding -> "Подключаемся"
            Phase.Connected -> "На связи"
            Phase.Lost -> "Связь пропала"
            else -> "Нужен доступ"
        }
        CardBox {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.size(56.dp).clip(CircleShape).background(if (phase == Phase.Connected) Good else Acc.copy(alpha = 0.2f)), contentAlignment = Alignment.Center) {
                    Icon(Icons.Filled.Search, null, tint = if (phase == Phase.Connected) Color.Black else Acc)
                }
                Spacer(Modifier.width(16.dp))
                Column {
                    Text(title, style = MaterialTheme.typography.titleLarge)
                    Text(text, color = Dim, modifier = Modifier.padding(top = 4.dp))
                }
            }
        }
        var pending by remember { mutableStateOf<String?>(null) }
        devices.sortedByDescending { it.rssi }.forEach { d ->
            CardBox {
                Row(Modifier.fillMaxWidth().clickable {
                    if (d.pip) onPick(d.address) else pending = d.address
                }, verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(if (d.pip) "Пип" else d.name, style = MaterialTheme.typography.titleMedium, color = if (d.pip) Acc else Ink)
                        Text(d.address, color = Dim)
                    }
                    Text("${d.rssi} дБм", color = Ink, style = MaterialTheme.typography.titleMedium)
                }
            }
        }
        pending?.let { addr ->
            Text("Это не Пип: $addr. Подключить всё равно?", color = Ink)
            OutlinedButton(onClick = { pending = null; onPick(addr) }, modifier = Modifier.fillMaxWidth()) { Text("Подключить чужое устройство") }
            OutlinedButton(onClick = { pending = null }, modifier = Modifier.fillMaxWidth()) { Text("Отмена") }
        }
        var mac by remember { mutableStateOf("") }
        TextField(mac, { mac = it }, label = { Text("адрес с экрана Пипа") }, modifier = Modifier.fillMaxWidth())
        Spacer(Modifier.height(12.dp))
        OutlinedButton(onClick = { if (mac.length >= 17) onPick(mac.trim().uppercase()) }, modifier = Modifier.fillMaxWidth()) { Text("Подключить по адресу") }
        Spacer(Modifier.height(12.dp))
        AccButton("Искать снова", onScan)
        Spacer(Modifier.height(8.dp))
        OutlinedButton(onClick = onDemo, modifier = Modifier.fillMaxWidth().height(52.dp)) { Text("Открыть без брелока") }
        Spacer(Modifier.height(16.dp))
        SelectionContainer {
            Text(if (log.isBlank()) "журнал пуст" else log, color = Dim, fontFamily = FontFamily.Monospace, fontSize = 12.sp)
        }
    }
}

@Composable
fun HomeScreen(
    s: PipState,
    phase: Phase,
    onFind: () -> Unit,
    onPet: () -> Unit,
    onBright: (Int) -> Unit = {},
    onVol: (Int) -> Unit = {},
    onGames: () -> Unit = {},
    onSleep: () -> Unit = {},
    onMute: () -> Unit = {},
    onGo: (Dest) -> Unit,
) {
    val mood = if (s.react == "pet") "happy" else if (s.react.isNotBlank()) s.react else s.mood
    Screen("Дом") {
        CardBox {
            Row(verticalAlignment = Alignment.CenterVertically) {
                val link = when (phase) {
                    Phase.Connected -> "на связи"
                    Phase.Lost -> "ищем"
                    Phase.Off -> "bluetooth выключен"
                    else -> "подключение"
                }
                Text(
                    link,
                    color = if (phase == Phase.Connected) Color.Black else Ink,
                    modifier = Modifier.clip(RoundedCornerShape(20.dp))
                        .background(if (phase == Phase.Connected) Good else Color(0xFF2A2A30))
                        .padding(horizontal = 12.dp, vertical = 6.dp),
                )
                Spacer(Modifier.weight(1f))
                Icon(if (s.chg) Icons.Filled.BatteryChargingFull else Icons.Filled.BatteryFull, null, tint = if (s.chg) Good else Ink, modifier = Modifier.size(20.dp))
                Spacer(Modifier.width(6.dp))
                Text(if (s.bat < 0) "заряд неизвестен" else "${s.bat}%${if (s.chg) " · зарядка" else ""}", color = Ink)
            }
            Box(Modifier.fillMaxWidth().padding(top = 8.dp), contentAlignment = Alignment.Center) {
                PipFace(mood, Modifier.size(228.dp))
            }
            Text(moodRu(mood), style = MaterialTheme.typography.titleLarge, modifier = Modifier.align(Alignment.CenterHorizontally))
        }
        Row(Modifier.fillMaxWidth().padding(vertical = 8.dp), horizontalArrangement = Arrangement.SpaceBetween) {
            QuickAction(Icons.Filled.Search, "Найти", onFind)
            QuickAction(Icons.Filled.Favorite, "Погладить", onPet)
            QuickAction(Icons.Filled.SportsEsports, "Игры", onGames)
            QuickAction(if (s.mute) Icons.Filled.VolumeOff else Icons.Filled.VolumeUp, if (s.mute) "Тихо" else "Звук", onMute)
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            QuickAction(Icons.Filled.Bedtime, "Сон", onSleep)
        }
        CardBox {
            var bright by remember { mutableFloatStateOf(s.bright.toFloat()) }
            var vol by remember { mutableFloatStateOf(s.vol.toFloat()) }
            var dragBright by remember { mutableStateOf(false) }
            var dragVol by remember { mutableStateOf(false) }
            LaunchedEffect(s.bright) { if (!dragBright) bright = s.bright.toFloat() }
            LaunchedEffect(s.vol, s.mute) { if (!dragVol) vol = s.vol.toFloat() }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Outlined.Brightness6, null, tint = Dim)
                Spacer(Modifier.width(8.dp))
                Text("Яркость ${bright.toInt()} %", color = Ink)
            }
            PipSlider(bright, 10f..100f, { dragBright = true; bright = it }) { dragBright = false; onBright(bright.toInt()) }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(if (s.mute) Icons.Filled.VolumeOff else Icons.Filled.VolumeUp, null, tint = if (s.mute) Acc else Dim)
                Spacer(Modifier.width(8.dp))
                Text(if (s.mute) "Без звука · громкость ${vol.toInt()} %" else "Громкость ${vol.toInt()} %", color = Ink)
            }
            PipSlider(vol, 0f..100f, { dragVol = true; vol = it }) { dragVol = false; onVol(vol.toInt()) }
        }
        if (s.loc.isNotBlank()) CardBox {
            Text(s.loc, style = MaterialTheme.typography.titleMedium)
            Text("погода на Пипе", color = Dim)
        }
    }
}

@Composable
private fun QuickAction(icon: ImageVector, label: String, onClick: () -> Unit) {
    Column(horizontalAlignment = Alignment.CenterHorizontally, modifier = Modifier.width(76.dp)) {
        FilledTonalIconButton(onClick = onClick, modifier = Modifier.size(56.dp)) {
            Icon(icon, label, tint = Ink)
        }
        Text(label, color = Dim, fontSize = 12.sp, modifier = Modifier.padding(top = 6.dp))
    }
}

@Composable
fun WeatherScreen(s: PipState, celsius: Boolean, weather: WeatherNow, note: String = "", onUnit: (Boolean) -> Unit, onPush: (String) -> Unit) {
    Screen("Погода") {
        var city by remember { mutableStateOf(weather.city.ifBlank { s.loc }) }
        CardBox {
            if (s.loc.isBlank() && weather.temp == null) {
                Text("На Пипе ещё нет сводки", style = MaterialTheme.typography.titleLarge)
                Text("сводка появится после отправки", color = Dim, modifier = Modifier.padding(top = 6.dp))
            } else {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Icon(skyIcon(weather.code), skyName(weather.code), tint = Acc, modifier = Modifier.size(48.dp))
                    Spacer(Modifier.width(16.dp))
                    Column {
                        val shown = weather.temp?.let { if (celsius) it else it * 9 / 5 + 32 }
                        Text(if (shown == null) "—" else "$shown°", style = MaterialTheme.typography.headlineLarge)
                        Text(skyName(weather.code), color = Dim)
                    }
                }
                Text(weather.city.ifBlank { s.loc }, style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 12.dp))
                if (weather.hum > 0) Text("влажность ${weather.hum}%", color = Dim)
            }
        }
        if (weather.days.isNotEmpty()) CardBox {
            Text("Ближайшие дни", style = MaterialTheme.typography.titleMedium)
            Spacer(Modifier.height(12.dp))
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                weather.days.take(5).forEach { day ->
                    Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        Text(day.label, color = Dim, fontSize = 12.sp)
                        Icon(skyIcon(day.code), null, tint = Ink, modifier = Modifier.padding(vertical = 6.dp).size(22.dp))
                        Text("${if (celsius) day.hi else day.hi * 9 / 5 + 32}°", color = Ink)
                        Text("${if (celsius) day.lo else day.lo * 9 / 5 + 32}°", color = Dim, fontSize = 12.sp)
                    }
                }
            }
        }
        CardBox {
            TextField(city, { city = it }, label = { Text("Город") }, modifier = Modifier.fillMaxWidth())
            Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(top = 8.dp)) {
                Text(if (celsius) "°C" else "°F", color = Ink, modifier = Modifier.weight(1f))
                Switch(celsius, { onUnit(it) })
            }
            Spacer(Modifier.height(8.dp))
            AccButton("Взять прогноз и отправить") { onPush(city) }
            Text(note.ifBlank { "Погоду ещё не запрашивали" }, color = if (note.contains("не ") || note.contains("нет") || note.contains("Не ")) Acc else Dim, modifier = Modifier.padding(top = 12.dp))
            Text("Open-Meteo, без ключа. Повтор каждые 45 минут, пока приложение держит связь.", color = Dim, modifier = Modifier.padding(top = 8.dp))
        }
    }
}

@Composable
fun LookScreen(s: PipState, onTheme: (Int) -> Unit, onMenu: (Int) -> Unit, onClick: (Boolean) -> Unit) {
    Screen("Вид") {
        Text("Оформление", style = MaterialTheme.typography.titleMedium)
        Spacer(Modifier.height(8.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            ThemeCard("Приборка", "светлые глаза", s.theme == 1, Modifier.weight(1f)) { onTheme(1) }
            ThemeCard("Диагностика", "клетки и курсор", s.theme == 3, Modifier.weight(1f)) { onTheme(3) }
        }
        Spacer(Modifier.height(16.dp))
        Text("Меню", style = MaterialTheme.typography.titleMedium)
        listOf(0 to "Соты", 1 to "Карусель", 2 to "Список", 3 to "Кольцо по краю").chunked(2).forEach { row ->
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                row.forEach { (i, name) ->
                    Column(
                        Modifier.weight(1f).padding(vertical = 6.dp).clip(RoundedCornerShape(22.dp))
                            .background(if (s.menu == i) Acc.copy(alpha = 0.16f) else Card)
                            .clickable { onMenu(i) }.padding(12.dp),
                    ) {
                        Text(name, color = if (s.menu == i) Acc else Ink, style = MaterialTheme.typography.titleMedium)
                        MenuPreview(i)
                    }
                }
            }
        }
        CardBox {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("Щелчок прокрутки", color = Ink, modifier = Modifier.weight(1f))
                Switch(s.click, onClick)
            }
            Text("Порядок иконок задан прошивкой: часы, Пип, QR и дальше по списку.", color = Dim, modifier = Modifier.padding(top = 8.dp))
        }
    }
}

@Composable
private fun ThemeCard(name: String, note: String, on: Boolean, modifier: Modifier, click: () -> Unit) {
    Column(modifier.clip(RoundedCornerShape(22.dp)).background(if (on) Acc else Card).clickable(onClick = click).padding(16.dp)) {
        Box(Modifier.fillMaxWidth().height(72.dp).clip(RoundedCornerShape(16.dp)).background(if (on) Color(0xFF2A160E) else Color.Black), contentAlignment = Alignment.Center) {
            PipFace("happy", Modifier.size(64.dp))
        }
        Text(name, color = if (on) Color.Black else Ink, style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 10.dp))
        Text(note, color = if (on) Color.Black else Dim)
    }
}

@Composable
fun Choice(name: String, on: Boolean, click: () -> Unit) {
    Text(
        name,
        color = if (on) Color.Black else Ink,
        modifier = Modifier.padding(4.dp).clip(RoundedCornerShape(14.dp)).background(if (on) Acc else Color(0xFF24242A)).clickable(onClick = click).padding(horizontal = 12.dp, vertical = 10.dp),
    )
}

@Composable
fun MenuPreview(style: Int) {
    Canvas(Modifier.fillMaxWidth().height(52.dp).padding(bottom = 8.dp)) {
        val y = size.height / 2
        when (style) {
            0 -> listOf(0.35f, 0.5f, 0.65f, 0.42f, 0.58f).forEachIndexed { i, x ->
                drawCircle(if (i == 2) Acc else Ink, 10f, Offset(size.width * x, y))
            }
            1 -> listOf(0.3f, 0.5f, 0.7f).forEachIndexed { i, x ->
                drawCircle(if (i == 1) Acc else Ink, if (i == 1) 14f else 8f, Offset(size.width * x, y))
            }
            2 -> repeat(3) { i -> drawRoundRect(if (i == 1) Acc else Ink, Offset(40f, 8f + i * 14f), Size(size.width * 0.5f, 8f), CornerRadius(4f, 4f)) }
            else -> repeat(8) { i ->
                val a = (i / 8f) * 6.28f
                drawCircle(if (i == 0) Acc else Ink, 6f, Offset(size.width / 2 + kotlin.math.cos(a) * 22f, y + kotlin.math.sin(a) * 16f))
            }
        }
    }
}

@Composable
fun GamesScreen(s: PipState, onOpen: (String) -> Unit, onReset: () -> Unit) {
    val games = listOf(
        GameCard("ball", "Шарик", "открыть на Пипе", Icons.Filled.SportsEsports),
        GameCard("xo", "Крестики-нолики", "партия на двоих", Icons.Filled.GridView),
        GameCard("eight", "Шар-восьмёрка", "спросить Пипа", Icons.Filled.Casino),
        GameCard("coin", "Монетка", "орёл или решка", Icons.Filled.Paid),
        GameCard("dice", "Кубик", "бросить на Пипе", Icons.Filled.ViewModule),
        GameCard("maze", "Лабиринт", "уровень ${s.maze}/5", Icons.Filled.Route),
        GameCard("snake", "Змейка", "рекорд ${s.snake}", Icons.Filled.Gesture),
        GameCard("mine", "Сапёр", "рекорд ${s.mine} с", Icons.Filled.Warning),
        GameCard("tetris", "Тетрис", "рекорд ${s.tetris}", Icons.Filled.GridView),
    )
    Screen("Игры") {
        games.chunked(2).forEach { row ->
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                row.forEach { game ->
                    Column(
                        Modifier.weight(1f).padding(vertical = 6.dp).clip(RoundedCornerShape(22.dp)).background(Card).clickable { onOpen(game.id) }.padding(16.dp),
                    ) {
                        Icon(game.icon, game.name, tint = Acc, modifier = Modifier.size(28.dp))
                        Text(game.name, style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 12.dp))
                        Text(game.note, color = Dim, modifier = Modifier.padding(top = 4.dp))
                    }
                }
                if (row.size == 1) Spacer(Modifier.weight(1f))
            }
        }
        Spacer(Modifier.height(8.dp))
        AccButton("Сбросить лабиринт и открыть заново") { onReset() }
    }
}

private data class GameCard(val id: String, val name: String, val note: String, val icon: ImageVector)

@Composable
fun SettingsScreen(
    s: PipState,
    onBright: (Int) -> Unit,
    onPower: (Int) -> Unit,
    onVol: (Int) -> Unit,
    onEco: (Boolean) -> Unit,
    onChime: (Boolean) -> Unit,
    onPrivacy: (Int) -> Unit,
    onLink: (String) -> Unit,
    onReset: () -> Unit,
    onAbout: () -> Unit = {},
    onMute: () -> Unit = {},
    onNeural: () -> Unit = {},
    onFind: () -> Unit = {},
    findNote: String = "",
    onPttSound: (Boolean) -> Unit = {},
) {
    Screen("Настройки") {
        SectionLabel("Пип")
        CardBox {
            Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Filled.Search, null, tint = Acc, modifier = Modifier.size(22.dp))
                Spacer(Modifier.width(10.dp))
                Column(Modifier.weight(1f)) {
                    Text("Найти Пипа", color = Ink)
                    if (findNote.isNotBlank()) Text(findNote, color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
                }
                Text("Найти", color = Acc, modifier = Modifier.clickable(onClick = onFind).padding(8.dp))
            }
            var bright by remember { mutableFloatStateOf(s.bright.toFloat()) }
            var dragBright by remember { mutableStateOf(false) }
            LaunchedEffect(s.bright) { if (!dragBright) bright = s.bright.toFloat() }
            InlineSlider("Яркость", "${bright.toInt()} %") {
                PipSlider(bright, 10f..100f, { dragBright = true; bright = it }) { dragBright = false; onBright(bright.toInt()) }
            }
            var vol by remember { mutableFloatStateOf(s.vol.toFloat()) }
            var dragVol by remember { mutableStateOf(false) }
            LaunchedEffect(s.vol) { if (!dragVol) vol = s.vol.toFloat() }
            InlineSlider(if (s.mute) "Без звука" else "Громкость", "${vol.toInt()} %") {
                PipSlider(vol, 0f..100f, { dragVol = true; vol = it }) { dragVol = false; onVol(vol.toInt()) }
            }
            SettingSwitch(Icons.Filled.VolumeUp, "Звук Пипа", !s.mute) { onMute() }
            SettingSwitch(Icons.Filled.VolumeUp, "Звук зарядки", s.chime, onChime)
            SettingSwitch(Icons.Filled.RecordVoiceOver, "Звук при нажатии", s.pttSound, onPttSound)
            Row(Modifier.fillMaxWidth().padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                Text("Сон", color = Dim, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                listOf(15, 30, 60, 0).forEach { p -> Choice(if (p == 0) "нет" else "${p}с", s.power == p) { onPower(p) } }
            }
            SettingSwitch(Icons.Filled.Bedtime, "Экономия", s.eco, onEco)
        }
        SectionLabel("Ещё")
        CardBox {
            Row(Modifier.fillMaxWidth().height(48.dp).clickable(onClick = onNeural), verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Filled.RecordVoiceOver, null, tint = Acc, modifier = Modifier.size(22.dp))
                Spacer(Modifier.width(10.dp))
                Column(Modifier.weight(1f)) {
                    Text("Нейронка", color = Ink)
                    Text("Ключ, голос и умения", color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1)
                }
            }
            Row(Modifier.padding(top = 4.dp)) {
                Choice("скрыто", s.privacy == 1) { onPrivacy(1) }
                Choice("открыто", s.privacy == 0) { onPrivacy(0) }
                Choice("выкл", s.privacy == 2) { onPrivacy(2) }
            }
            var url by remember { mutableStateOf("") }
            TextField(url, { url = it }, label = { Text("Ссылка Quick QR") }, modifier = Modifier.fillMaxWidth().padding(top = 4.dp), singleLine = true)
            Spacer(Modifier.height(6.dp))
            AccButton("Записать ссылку") { onLink(url) }
            Spacer(Modifier.height(6.dp))
            AccButton("Сбросить экран", onReset)
            Row(Modifier.fillMaxWidth().height(48.dp).clickable(onClick = onAbout), verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Filled.Info, null, tint = Acc, modifier = Modifier.size(22.dp))
                Spacer(Modifier.width(10.dp))
                Text("О Пипе", color = Ink)
            }
        }
    }
}

@Composable
private fun SettingSwitch(icon: ImageVector, label: String, on: Boolean, change: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
        Icon(icon, null, tint = Dim, modifier = Modifier.size(20.dp))
        Spacer(Modifier.width(10.dp))
        Text(label, color = Ink, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
        Switch(on, change)
    }
}

@Composable
fun AboutScreen(s: PipState, phase: Phase = Phase.Connected, weather: WeatherNow = WeatherNow()) {
    val link = when (phase) {
        Phase.Connected -> "на связи"
        Phase.Lost -> "связь пропала"
        Phase.Off -> "Bluetooth выключен"
        else -> "подключение"
    }
    val up = when {
        s.up <= 0 -> "нет данных"
        s.up < 3600 -> "${s.up / 60} мин"
        else -> "${s.up / 3600} ч ${s.up % 3600 / 60} мин"
    }
    val heap = if (s.heap <= 0) "нет данных" else if (s.heap >= 1024) "${s.heap / 1024} КБ" else "${s.heap} байт"
    val ctx = LocalContext.current
    val crash = remember { CrashReport.text(ctx) }
    Screen("О Пипе") {
        if (crash.isNotBlank()) {
            Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(16.dp)).background(Card).padding(12.dp)) {
                Text("Приложение упало", color = Ink)
                Text(crash.lineSequence().take(6).joinToString("\n"), color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 6, overflow = TextOverflow.Ellipsis)
                Text("Копировать", color = Acc, modifier = Modifier.clickable {
                    val clip = ctx.getSystemService(ClipboardManager::class.java)
                    clip.setPrimaryClip(ClipData.newPlainText("pip-crash", crash))
                }.padding(top = 8.dp, bottom = 4.dp))
            }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Tile("Заряд", if (s.bat < 0) "—" else "${s.bat} %", if (s.chg) "идёт зарядка" else "от батареи", Modifier.weight(1f))
            Tile("Настроение", moodRu(s.mood), "сейчас на Пипе", Modifier.weight(1f))
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Tile("Шаги", "${s.steps}", "с прошлого сброса", Modifier.weight(1f))
            Tile("Связь", link, "Bluetooth", Modifier.weight(1f))
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Tile("Прошивка", s.fw, "на брелоке", Modifier.weight(1f))
            Tile("В работе", up, "с включения", Modifier.weight(1f))
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Tile("Память", heap, "свободно внутри", Modifier.weight(1f))
            Tile("Сброс", s.crash.ifBlank { "нет данных" }, "последняя причина", Modifier.weight(1f))
        }
        Tile("Погода", weather.city.ifBlank { s.loc.ifBlank { "нет сводки" } }, if (weather.temp == null) "ещё не присылали" else "${weather.temp}°, ${skyName(weather.code)}", Modifier.fillMaxWidth())
    }
}

@Composable
private fun Tile(caption: String, value: String, note: String, modifier: Modifier) {
    Column(modifier.padding(vertical = 6.dp).clip(RoundedCornerShape(22.dp)).background(Card).padding(16.dp)) {
        Text(caption, color = Dim, fontSize = 13.sp)
        Text(value, style = MaterialTheme.typography.titleLarge, modifier = Modifier.padding(top = 6.dp))
        Text(note, color = Dim, modifier = Modifier.padding(top = 4.dp))
    }
}

@Composable
fun AppsNote(names: List<String>) {
    Text(if (names.isEmpty()) "Ни одно приложение не выбрано" else names.joinToString(), color = Dim)
}
