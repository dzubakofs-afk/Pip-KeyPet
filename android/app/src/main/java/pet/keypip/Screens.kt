package pet.keypip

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
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextField
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

val Ink = Color(0xFFE8E6E1)
val Dim = Color(0xFFA3A09A)
val Bg = Color(0xFF09090A)
val Card = Color(0xFF141416)
val Acc = Color(0xFFFF5A1F)
val Good = Color(0xFF30D158)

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

@Composable
fun PipTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = androidx.compose.material3.darkColorScheme(
        background = Bg, surface = Card, primary = Acc, onPrimary = Color.Black, onBackground = Ink, onSurface = Ink,
    )) { Box(Modifier.fillMaxSize().background(Bg)) { content() } }
}

@Composable
fun PipFace(mood: String, modifier: Modifier = Modifier) {
    Canvas(modifier.clip(CircleShape).background(Color.Black)) {
        val w = size.width
        val asleep = mood == "asleep" || mood == "sleepy"
        val sad = mood == "sad" || mood == "gloomy" || mood == "lonely"
        val angry = mood == "angry" || mood == "rage"
        val wow = mood == "surprised" || mood == "shocked" || mood == "amazed"
        val h = when {
            asleep -> w * 0.05f
            sad -> w * 0.16f
            wow -> w * 0.28f
            else -> w * 0.22f
        }
        val y = if (sad) w * 0.42f else w * 0.36f
        val rw = if (wow) w * 0.18f else w * 0.14f
        listOf(w * 0.28f, w * 0.58f).forEach { x ->
            drawRoundRect(Color.White, Offset(x, y), Size(rw, h), CornerRadius(rw, rw))
        }
        if (angry) {
            drawLine(Acc, Offset(w * 0.26f, w * 0.30f), Offset(w * 0.44f, w * 0.36f), 6f)
            drawLine(Acc, Offset(w * 0.74f, w * 0.30f), Offset(w * 0.56f, w * 0.36f), 6f)
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun PipChrome(tab: String, showBack: Boolean, onBack: () -> Unit = {}, content: @Composable () -> Unit) {
    val tabs = listOf("home" to "Дом", "weather" to "Погода", "look" to "Вид", "games" to "Игры", "settings" to "Настройки")
    Scaffold(containerColor = Bg, topBar = {
        if (showBack) TopAppBar(title = { Text("Пип") }, navigationIcon = {
            IconButton(onClick = onBack) { Icon(Icons.AutoMirrored.Filled.ArrowBack, "назад") }
        })
    }, bottomBar = {
        NavigationBar {
            tabs.forEach { (id, label) ->
                NavigationBarItem(selected = id == tab, onClick = {}, icon = { Text(label.take(1)) }, label = { BarLabel(label) })
            }
        }
    }) { pad -> Box(Modifier.padding(pad)) { content() } }
}

@Composable
fun BarLabel(text: String) {
    Text(text, fontSize = 10.sp, maxLines = 1, softWrap = false, overflow = TextOverflow.Clip)
}

@Composable
fun Screen(title: String, content: @Composable () -> Unit) {
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(20.dp)) {
        Text(title, color = Acc, fontFamily = FontFamily.Monospace, fontSize = 13.sp)
        Spacer(Modifier.height(8.dp))
        content()
    }
}

@Composable
fun CardBox(content: @Composable () -> Unit) {
    Column(Modifier.fillMaxWidth().padding(vertical = 6.dp).background(Card, RoundedCornerShape(16.dp)).padding(16.dp)) { content() }
}

@Composable
fun AccButton(text: String, onClick: () -> Unit) {
    Button(onClick, colors = ButtonDefaults.buttonColors(containerColor = Acc, contentColor = Color.Black), modifier = Modifier.fillMaxWidth()) {
        Text(text)
    }
}

@Composable
fun PairScreen(phase: Phase, devices: List<Seen>, log: String, onScan: () -> Unit, onPick: (String) -> Unit, onDemo: () -> Unit) {
    Screen("связь") {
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
        CardBox { Text(text, color = Ink) }
        var pending by remember { mutableStateOf<String?>(null) }
        devices.sortedByDescending { it.rssi }.forEach { d ->
            Text(
                "${if (d.pip) "Пип · " else ""}${d.name}  ${d.rssi} дБм  ${d.address}",
                color = if (d.pip) Acc else Dim,
                modifier = Modifier.fillMaxWidth().clickable {
                    if (d.pip) onPick(d.address) else pending = d.address
                }.padding(vertical = 8.dp),
            )
        }
        pending?.let { addr ->
            Text("Это не Пип: $addr. Подключить всё равно?", color = Ink)
            OutlinedButton(onClick = { pending = null; onPick(addr) }, modifier = Modifier.fillMaxWidth()) { Text("Подключить чужое устройство") }
            OutlinedButton(onClick = { pending = null }, modifier = Modifier.fillMaxWidth()) { Text("Отмена") }
        }
        var mac by remember { mutableStateOf("") }
        TextField(mac, { mac = it }, label = { Text("адрес с экрана Пипа") }, modifier = Modifier.fillMaxWidth())
        Spacer(Modifier.height(8.dp))
        OutlinedButton(onClick = { if (mac.length >= 17) onPick(mac.trim().uppercase()) }, modifier = Modifier.fillMaxWidth()) { Text("Подключить по адресу") }
        Spacer(Modifier.height(8.dp))
        AccButton("Искать снова", onScan)
        Spacer(Modifier.height(8.dp))
        OutlinedButton(onClick = onDemo, modifier = Modifier.fillMaxWidth()) { Text("Открыть без брелока") }
        Spacer(Modifier.height(12.dp))
        SelectionContainer {
            Text(if (log.isBlank()) "журнал пуст" else log, color = Dim, fontFamily = FontFamily.Monospace, fontSize = 11.sp)
        }
    }
}

@Composable
fun HomeScreen(s: PipState, phase: Phase, onFind: () -> Unit, onPet: () -> Unit, onBright: (Int) -> Unit = {}, onVol: (Int) -> Unit = {}, onGo: (Dest) -> Unit) {
    Screen("дом") {
        val link = when (phase) { Phase.Connected -> "на связи"; Phase.Lost -> "ищем"; Phase.Off -> "bluetooth выключен"; else -> "подключение" }
        Text(link, color = if (phase == Phase.Connected) Color.Black else Ink, modifier = Modifier.background(if (phase == Phase.Connected) Good else Card, RoundedCornerShape(20.dp)).padding(horizontal = 12.dp, vertical = 6.dp))
        Box(Modifier.fillMaxWidth().padding(top = 12.dp), contentAlignment = Alignment.Center) {
            PipFace(if (s.react == "pet") "happy" else s.mood, Modifier.size(220.dp))
        }
        Text(moodRu(if (s.react.isNotBlank()) s.react else s.mood), color = Ink, fontSize = 26.sp, modifier = Modifier.padding(top = 8.dp))
        val bat = if (s.bat < 0) "заряд неизвестен" else "${s.bat}%${if (s.chg) " · зарядка" else ""}"
        Text(bat, color = Dim)
        Spacer(Modifier.height(12.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = onFind, modifier = Modifier.weight(1f).height(52.dp), colors = ButtonDefaults.buttonColors(containerColor = Acc, contentColor = Color.Black)) { Text("Найти") }
            Button(onClick = onPet, modifier = Modifier.weight(1f).height(52.dp), colors = ButtonDefaults.buttonColors(containerColor = Card, contentColor = Ink)) { Text("Погладить") }
        }
        CardBox {
            var bright by remember { mutableFloatStateOf(s.bright.toFloat()) }
            var vol by remember { mutableFloatStateOf(s.vol.toFloat()) }
            Text("Яркость ${bright.toInt()}%", color = Ink)
            Slider(bright, { bright = it }, onValueChangeFinished = { onBright(bright.toInt()) }, valueRange = 10f..100f)
            Text("Громкость ${vol.toInt()}%", color = Ink)
            Slider(vol, { vol = it }, onValueChangeFinished = { onVol(vol.toInt()) }, valueRange = 0f..100f)
        }
        if (s.loc.isNotBlank()) CardBox {
            Text(s.loc, color = Acc, fontSize = 13.sp)
            Text("погода на Пипе", color = Dim)
        }
        Spacer(Modifier.height(8.dp))
        listOf(Dest.Weather to "Погода", Dest.Look to "Вид", Dest.Games to "Игры", Dest.Settings to "Настройки", Dest.About to "О Пипе").forEach { (d, name) ->
            Text(name, color = Ink, modifier = Modifier.fillMaxWidth().clickable { onGo(d) }.padding(vertical = 14.dp))
        }
    }
}

@Composable
fun WeatherScreen(s: PipState, celsius: Boolean, onUnit: (Boolean) -> Unit, onPush: (String) -> Unit) {
    Screen("погода") {
        var city by remember { mutableStateOf(s.loc) }
        CardBox {
            Text(if (s.loc.isBlank()) "На Пипе ещё нет сводки" else s.loc, color = Acc, fontSize = 13.sp)
            Text(if (s.loc.isBlank()) "сводка появится после отправки" else "На Пипе: ${s.loc}", color = Ink, fontSize = 22.sp)
            Text(if (s.updated == 0L) "с телефона ещё не отправляли" else "последняя отправка есть", color = Dim)
        }
        TextField(city, { city = it }, label = { Text("Город") }, modifier = Modifier.fillMaxWidth())
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(if (celsius) "°C" else "°F", color = Ink, modifier = Modifier.weight(1f))
            Switch(celsius, { onUnit(it) })
        }
        AccButton("Взять прогноз и отправить") { onPush(city) }
        Text("Open-Meteo, без ключа. Повтор каждые 45 минут, пока приложение держит связь.", color = Dim, modifier = Modifier.padding(top = 8.dp))
    }
}

@Composable
fun LookScreen(s: PipState, onTheme: (Int) -> Unit, onMenu: (Int) -> Unit, onClick: (Boolean) -> Unit) {
    Screen("вид") {
        Text("Оформление", color = Dim)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Choice("Приборка", s.theme == 1) { onTheme(1) }
            Choice("Диагностика", s.theme == 3) { onTheme(3) }
        }
        Spacer(Modifier.height(12.dp))
        Text("Меню", color = Dim)
        listOf(0 to "Соты", 1 to "Карусель", 2 to "Список", 3 to "Кольцо по краю").forEach { (i, name) ->
            Choice(name, s.menu == i) { onMenu(i) }
            MenuPreview(i)
        }
        Spacer(Modifier.height(8.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("Щелчок прокрутки", color = Ink, modifier = Modifier.weight(1f))
            Switch(s.click, onClick)
        }
        Text("Порядок иконок задан прошивкой: часы, Пип, QR и дальше по списку. Спрятать пункт отдельно она пока не умеет.", color = Dim)
    }
}

@Composable
fun Choice(name: String, on: Boolean, click: () -> Unit) {
    Text(name, color = if (on) Color.Black else Ink,
        modifier = Modifier.padding(4.dp).background(if (on) Acc else Card, RoundedCornerShape(12.dp)).clickable(onClick = click).padding(10.dp))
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
    Screen("игры") {
        val rows = listOf(
            "ball" to "Шарик", "xo" to "Крестики-нолики", "eight" to "Шар-восьмёрка", "coin" to "Монетка",
            "dice" to "Кубик", "maze" to "Лабиринт · уровень ${s.maze}/5", "snake" to "Змейка · рекорд ${s.snake}",
            "mine" to "Сапёр · рекорд ${s.mine} с",
            "tetris" to "Тетрис · рекорд ${s.tetris}",
        )
        rows.forEach { (id, name) ->
            Text(name, color = Ink, modifier = Modifier.fillMaxWidth().clickable { onOpen(id) }.padding(vertical = 10.dp))
        }
        AccButton("Сбросить лабиринт и открыть заново") { onReset() }
    }
}

@Composable
fun SettingsScreen(s: PipState, onBright: (Int) -> Unit, onPower: (Int) -> Unit, onVol: (Int) -> Unit,
                   onEco: (Boolean) -> Unit, onChime: (Boolean) -> Unit, onPrivacy: (Int) -> Unit,
                   onLink: (String) -> Unit, onReset: () -> Unit, onAbout: () -> Unit = {}) {
    Screen("настройки") {
        var bright by remember { mutableFloatStateOf(s.bright.toFloat()) }
        var vol by remember { mutableFloatStateOf(s.vol.toFloat()) }
        Text("Яркость ${bright.toInt()}%", color = Ink)
        Slider(bright, { bright = it }, onValueChangeFinished = { onBright(bright.toInt()) }, valueRange = 10f..100f)
        Text("Громкость ${vol.toInt()}%", color = Ink)
        Slider(vol, { vol = it }, onValueChangeFinished = { onVol(vol.toInt()) }, valueRange = 0f..100f)
        Text("Сон", color = Dim)
        Row { listOf(15, 30, 60, 0).forEach { p -> Choice(if (p == 0) "никогда" else "${p}с", s.power == p) { onPower(p) } } }
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("Экономия", color = Ink, modifier = Modifier.weight(1f)); Switch(s.eco, onEco)
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("Звук зарядки", color = Ink, modifier = Modifier.weight(1f)); Switch(s.chime, onChime)
        }
        Text("Уведомления на Пипе", color = Dim)
        Row {
            Choice("скрыто", s.privacy == 1) { onPrivacy(1) }
            Choice("открыто", s.privacy == 0) { onPrivacy(0) }
            Choice("выкл", s.privacy == 2) { onPrivacy(2) }
        }
        var url by remember { mutableStateOf("") }
        TextField(url, { url = it }, label = { Text("Ссылка Quick QR") }, modifier = Modifier.fillMaxWidth())
        AccButton("Записать первую ссылку") { onLink(url) }
        Text("Уведомления выбранных приложений шлёт служба доступа. Время и пояс ставятся при подключении.", color = Dim)
        Spacer(Modifier.height(8.dp))
        OutlinedButton(onClick = onReset, modifier = Modifier.fillMaxWidth()) { Text("Сбросить настройки экрана") }
        Spacer(Modifier.height(8.dp))
        AccButton("О Пипе") { onAbout() }
    }
}

@Composable
fun AboutScreen(s: PipState) {
    Screen("о пипе") {
        CardBox {
            Text("Прошивка ${s.fw}", color = Ink)
            Text("Свободно во внутренней памяти ${s.heap} байт", color = Dim)
            Text("Последний сброс: ${s.crash.ifBlank { "нет данных" }}", color = Ink)
            Text("Заряд сейчас ${if (s.bat < 0) "—" else "${s.bat}%"}. Поминутный журнал батареи остаётся на панели по кабелю.", color = Dim)
        }
    }
}

@Composable
fun AppsNote(names: List<String>) {
    Text(if (names.isEmpty()) "Ни одно приложение не выбрано" else names.joinToString(), color = Dim)
}
