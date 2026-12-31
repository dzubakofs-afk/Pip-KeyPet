package pet.keypip

import android.app.AlarmManager
import android.content.Intent
import android.os.Build
import android.os.PowerManager
import android.provider.Settings
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Alarm
import androidx.compose.material.icons.filled.AutoStories
import androidx.compose.material.icons.filled.Bedtime
import androidx.compose.material.icons.filled.DirectionsWalk
import androidx.compose.material.icons.filled.EditNote
import androidx.compose.material.icons.filled.Notifications
import androidx.compose.material.icons.filled.PhoneAndroid
import androidx.compose.material.icons.filled.Psychology
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Translate
import androidx.compose.material.icons.filled.WbSunny
import androidx.compose.material3.Checkbox
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.concurrent.thread

@Composable
fun NeuralScreen(onMemory: () -> Unit, onReminders: () -> Unit) {
    val ctx = LocalContext.current
    var cfg by remember { mutableStateOf(PipMind.cfg(ctx)) }
    fun refresh() { cfg = PipMind.cfg(ctx) }
    var open by remember { mutableStateOf("") }
    val alarms = ctx.getSystemService(AlarmManager::class.java)
    val exact = Build.VERSION.SDK_INT < 31 || alarms == null || alarms.canScheduleExactAlarms()
    val notesOn = notificationAccess(ctx)
    val power = ctx.getSystemService(PowerManager::class.java)
    val batteryOk = try { power == null || power.isIgnoringBatteryOptimizations(ctx.packageName) } catch (_: Throwable) { true }
    Screen("Нейронка") {
        if (!notesOn || !exact || !batteryOk) {
            CardBox {
                if (!notesOn) Permit("Нет доступа к уведомлениям", "Открыть") {
                    ctx.startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }
                if (!exact) Permit("Точные будильники выключены", "Открыть") {
                    ctx.startActivity(Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }
                if (!batteryOk) Permit("Экономия батареи может усыпить связь", "Открыть") {
                    ctx.startActivity(Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS).setData(android.net.Uri.parse("package:${ctx.packageName}")).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }
            }
        }
        SectionLabel("Подключение")
        GigaCard()
        SectionLabel("Голос Пипа")
        VoiceCard()
        SectionLabel("Умения")
        CardBox {
            Skill(Icons.Filled.Alarm, "Напоминания", "Таймер и «напомни»", cfg.reminders, open == "remind", { open = if (open == "remind") "" else "remind" }) {
                PipMind.set(ctx, "nn_reminders", it); refresh()
            }
            Skill(Icons.Filled.WbSunny, "Утро", "Приветствие при первом нажатии", cfg.morning, open == "morning", { open = if (open == "morning") "" else "morning" }) {
                PipMind.set(ctx, "nn_morning", it); refresh()
            }
            if (open == "morning" && cfg.morning) {
                HourSlider("С", cfg.morningFrom) { PipMind.setInt(ctx, "nn_morning_from", it); refresh() }
                HourSlider("До", cfg.morningTo) { PipMind.setInt(ctx, "nn_morning_to", it); refresh() }
                IntSlider("Цель шагов", cfg.stepGoal, 1000f..15000f) { PipMind.setInt(ctx, "nn_goal", it); refresh() }
            }
            Skill(Icons.Filled.Notifications, "Сводка", "Что пропущено, без банков", cfg.summary, open == "summary", { open = if (open == "summary") "" else "summary" }) {
                PipMind.set(ctx, "nn_summary", it); refresh()
            }
            if (open == "summary" && cfg.summary) {
                val apps = PipNotesStore.seen(ctx)
                if (apps.isEmpty()) Text("Пока уведомлений не было", color = Dim, style = MaterialTheme.typography.bodySmall)
                apps.forEach { app ->
                    val locked = PipNotesStore.locked(ctx, app)
                    Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                        Checkbox(checked = !locked && PipNotesStore.allowed(ctx, app), onCheckedChange = {
                            if (!locked) { PipNotesStore.setAllowed(ctx, app, it); refresh() }
                        }, enabled = !locked)
                        Text(if (locked) "$app · скрыто" else app, color = if (locked) Dim else Ink, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    }
                }
            }
            Skill(Icons.Filled.SportsEsports, "Игры", "Загадки, викторина, города", cfg.games, false, {}) { PipMind.set(ctx, "nn_games", it); refresh() }
            Skill(Icons.Filled.AutoStories, "Сказка", "На ночь, можно подлиннее", cfg.story, false, {}) { PipMind.set(ctx, "nn_story", it); refresh() }
            Skill(Icons.Filled.DirectionsWalk, "Прогулка", "Напоминает, если мало шагов", cfg.walk, open == "walk", { open = if (open == "walk") "" else "walk" }) {
                PipMind.set(ctx, "nn_walk", it); refresh()
            }
            if (open == "walk" && cfg.walk) {
                HourSlider("Проверять в", cfg.walkHour) { PipMind.setInt(ctx, "nn_walk_hour", it); refresh() }
                IntSlider("Порог шагов", cfg.walkSteps, 500f..12000f) { PipMind.setInt(ctx, "nn_walk_steps", it); refresh() }
                IntSlider("Прогулок в день", cfg.walkPerDay, 1f..6f) { PipMind.setInt(ctx, PipMind.WALK_MAX, it); refresh() }
            }
            Skill(Icons.Filled.EditNote, "Дневник", "Вечером спрашивает, как день", cfg.diary, open == "diary", { open = if (open == "diary") "" else "diary" }) {
                PipMind.set(ctx, "nn_diary", it); refresh()
            }
            if (open == "diary" && cfg.diary) HourSlider("Спросить в", cfg.diaryHour) { PipMind.setInt(ctx, "nn_diary_hour", it); refresh() }
            Skill(Icons.Filled.PhoneAndroid, "Телефон", "Музыка, громкость, поиск", cfg.phone, false, {}) { PipMind.set(ctx, "nn_phone", it); refresh() }
            Skill(Icons.Filled.Translate, "Помощник", "Перевод, счёт, короткий совет", cfg.helper, false, {}) { PipMind.set(ctx, "nn_helper", it); refresh() }
        }
        SectionLabel("Режим дня")
        CardBox {
            Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Filled.Bedtime, null, tint = Acc, modifier = Modifier.size(20.dp))
                Spacer(Modifier.width(10.dp))
                Column(Modifier.weight(1f)) {
                    Text("Пип сам заговаривает", color = Ink, maxLines = 1)
                    Text("Прогулка, дневник и утро", color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
                }
                Switch(cfg.proactive, { PipMind.set(ctx, "nn_proactive_on", it); refresh() })
            }
            if (cfg.proactive) {
                HourSlider("Тихо с", cfg.quietFrom) { PipMind.setInt(ctx, "nn_quiet_from", it); refresh() }
                HourSlider("Тихо до", cfg.quietTo) { PipMind.setInt(ctx, "nn_quiet_to", it); refresh() }
                IntSlider("Реплик в день", cfg.proactivePerDay, 1f..8f) { PipMind.setInt(ctx, "nn_proactive", it); refresh() }
            }
            IntSlider("Длина ответа", cfg.replyMax, 80f..600f) { PipMind.setInt(ctx, "nn_reply", it); refresh() }
        }
        SectionLabel("Память и дневник")
        CardBox {
            LinkRow("Факты, история и дневник", onMemory)
        }
        SectionLabel("Напоминания")
        CardBox {
            LinkRow("Список напоминаний", onReminders)
        }
    }
}

@Composable
fun MemoryScreen() {
    val ctx = LocalContext.current
    var on by remember { mutableStateOf(PipStore.enabled(ctx)) }
    val facts = remember { mutableStateListOf<String>().also { it.addAll(PipStore.facts(ctx)) } }
    val diary = remember { PipDiary.all(ctx) }
    Screen("Память") {
        CardBox {
            Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                Text("Память", color = Ink, modifier = Modifier.weight(1f))
                Switch(on, { on = it; PipStore.setEnabled(ctx, it) })
            }
            if (facts.isEmpty()) Text("Пока пусто", color = Dim, style = MaterialTheme.typography.bodySmall)
            facts.toList().forEach { fact ->
                Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text(fact, color = Ink, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Text("Удалить", color = Acc, modifier = Modifier.clickable {
                        facts.remove(fact)
                        PipStore.saveFacts(ctx, facts)
                    }.padding(8.dp))
                }
            }
            AccButton("Очистить память") { facts.clear(); PipStore.clearFacts(ctx) }
            Spacer(Modifier.height(6.dp))
            AccButton("Очистить историю") { PipStore.clearHistory(ctx) }
        }
        SectionLabel("Дневник")
        CardBox {
            if (diary.isEmpty()) Text("Записей нет", color = Dim, style = MaterialTheme.typography.bodySmall)
            diary.asReversed().forEach { (day, text) ->
                Text("$day · $text", color = Ink, maxLines = 2, overflow = TextOverflow.Ellipsis, modifier = Modifier.padding(top = 4.dp))
            }
        }
    }
}

@Composable
fun RemindersScreen() {
    val ctx = LocalContext.current
    var items by remember { mutableStateOf(PipAlarms.all(ctx)) }
    Screen("Напоминания") {
        CardBox {
            if (items.isEmpty()) Text("Активных нет", color = Dim, style = MaterialTheme.typography.bodySmall)
            items.forEach { item ->
                Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text("${SimpleDateFormat("d MMM HH:mm", Locale("ru")).format(Date(item.at))} · ${item.text}", color = Ink, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Text("Удалить", color = Acc, modifier = Modifier.clickable { PipAlarms.remove(ctx, item.id); items = PipAlarms.all(ctx) }.padding(8.dp))
                }
            }
        }
    }
}

@Composable
private fun GigaCard() {
    val ctx = LocalContext.current
    val prefs = ctx.getSharedPreferences("pip", android.content.Context.MODE_PRIVATE)
    var open by remember { mutableStateOf(Secret.load(ctx).isBlank()) }
    var key by remember { mutableStateOf("") }
    var saved by remember { mutableStateOf(Secret.load(ctx)) }
    var check by remember { mutableStateOf("") }
    val model = prefs.getString("giga_model", "auto") ?: "auto"
    CardBox {
        Row(Modifier.fillMaxWidth().height(48.dp).clickable { open = !open }, verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(if (saved.isBlank()) "Ключа нет" else "Ключ подключён", color = Ink, maxLines = 1)
                Text(if (saved.isBlank()) "Ответы будут учебные" else "Модель $model", color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
            Text(if (open) "Скрыть" else "Ещё", color = Acc)
        }
        if (open) {
            OutlinedTextField(key, { key = it }, label = { Text("Ключ GigaChat") }, modifier = Modifier.fillMaxWidth(), singleLine = true)
            if (check.isNotBlank()) Text(check, color = Ink, style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 4.dp))
            Spacer(Modifier.height(6.dp))
            AccButton("Сохранить") {
                val why = GigaKey.problem(key)
                if (why == null) {
                    Secret.save(ctx, GigaKey.clean(key))
                    key = ""
                    saved = Secret.load(ctx)
                    check = ""
                } else check = why
            }
            Spacer(Modifier.height(6.dp))
            AccButton("Проверить") {
                val current = Secret.load(ctx)
                if (current.isBlank()) check = "Сначала сохраните ключ"
                else {
                    check = "Проверяю…"
                    thread {
                        val result = try { GigaChatBrain(current, GigaUrl.migrate(prefs.getString("giga", GigaUrl.DEFAULT)), prefs).check() } catch (e: Exception) { talkWhy(e) }
                        android.os.Handler(android.os.Looper.getMainLooper()).post { check = result }
                    }
                }
            }
            if (saved.isNotBlank()) {
                Spacer(Modifier.height(6.dp))
                AccButton("Удалить ключ") { Secret.clear(ctx); saved = ""; check = "" }
            }
        }
    }
}

@Composable
private fun VoiceCard() {
    val ctx = LocalContext.current
    val prefs = ctx.getSharedPreferences("pip", android.content.Context.MODE_PRIVATE)
    var chosen by remember { mutableStateOf(PiperVoices.chosen(ctx).id) }
    var pitch by remember { mutableFloatStateOf(prefs.getFloat("pip_pitch", 1.3f)) }
    var rate by remember { mutableFloatStateOf(prefs.getFloat("pip_rate", 1.07f)) }
    var gain by remember { mutableFloatStateOf(prefs.getInt("pip_voice_gain", 140).toFloat()) }
    var note by remember { mutableStateOf("") }
    var progress by remember { mutableFloatStateOf(-1f) }
    var allVoices by remember { mutableStateOf(false) }
    var playing by remember {
        val voice = PiperVoices.chosen(ctx)
        mutableStateOf(if (PiperVoices.ready(ctx, voice)) "Играет: ${voice.title}" else "Играет: запасной голос Android — модель не скачана")
    }
    var playError by remember { mutableStateOf(VoiceStatus.error) }
    CardBox {
        Text(playing, color = Ink, style = MaterialTheme.typography.bodySmall, maxLines = 2, overflow = TextOverflow.Ellipsis)
        if (playError.isNotBlank()) Text(playError, color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 2, overflow = TextOverflow.Ellipsis)
        val shown = if (allVoices) PiperVoices.all else PiperVoices.all.filter { it.id == chosen }
        shown.forEach { voice ->
            val ready = PiperVoices.ready(ctx, voice)
            Row(Modifier.fillMaxWidth().height(48.dp).clickable {
                chosen = voice.id
                prefs.edit().putString(PiperVoices.PREF, voice.id).apply()
            }, verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f)) {
                    Text(if (chosen == voice.id) "${voice.title} · сейчас" else voice.title, color = if (chosen == voice.id) Acc else Ink, maxLines = 1)
                    Text("${voice.note} · ${if (ready) "скачан" else "нужно скачать"}", color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
                }
                Text("Слушать", color = Acc, modifier = Modifier.clickable {
                    thread {
                        val session = (ctx.applicationContext as PipApp).talk
                        session.attach()
                        try { session.speakAndPlay(voice.id) } catch (t: Throwable) {
                            VoiceStatus.error = t.message ?: t.javaClass.simpleName
                            VoiceStatus.line = "Играет: запасной голос Android — ${VoiceStatus.error}"
                        }
                        android.os.Handler(android.os.Looper.getMainLooper()).post {
                            playing = VoiceStatus.line
                            playError = VoiceStatus.error
                        }
                    }
                }.padding(8.dp))
            }
            if (!ready && chosen == voice.id) {
                AccButton(if (progress >= 0f) "Скачиваю" else "Скачать ${voice.title}") {
                    progress = 0f
                    note = "Скачиваю ${voice.title}"
                    thread {
                        try {
                            PiperEngine.download(ctx, voice) { progress = it }
                            note = "${voice.title} готов"
                        } catch (e: Exception) {
                            note = e.message ?: "Не скачалось"
                        }
                        progress = -1f
                    }
                }
            }
        }
        Text(if (allVoices) "Свернуть голоса" else "Все голоса", color = Acc, modifier = Modifier.clickable { allVoices = !allVoices }.padding(vertical = 6.dp))
        if (progress >= 0f) LinearProgressIndicator(progress = { progress }, modifier = Modifier.fillMaxWidth().padding(top = 4.dp))
        if (note.isNotBlank()) Text(note, color = Dim, style = MaterialTheme.typography.bodySmall)
        InlineSlider("Высота", "%.2f".format(pitch)) {
            PipSlider(pitch, 0.8f..1.6f, { pitch = it; prefs.edit().putFloat("pip_pitch", it).apply() }) {}
        }
        InlineSlider("Скорость", "%.2f".format(rate)) {
            PipSlider(rate, 0.8f..1.3f, { rate = it; prefs.edit().putFloat("pip_rate", it).apply() }) {}
        }
        InlineSlider("Громкость голоса", "${gain.toInt()} %") {
            PipSlider(gain, 50f..200f, { gain = it; prefs.edit().putInt("pip_voice_gain", it.toInt()).apply() }) {}
        }
        Text("Если голос не скачан, говорит запасной голос телефона.", color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

@Composable
private fun Skill(icon: ImageVector, name: String, note: String, on: Boolean, expanded: Boolean, tap: () -> Unit, change: (Boolean) -> Unit) {
    HorizontalDivider(color = Card)
    Row(Modifier.fillMaxWidth().height(52.dp).clickable(onClick = tap), verticalAlignment = Alignment.CenterVertically) {
        Icon(icon, null, tint = Acc, modifier = Modifier.size(20.dp))
        Spacer(Modifier.width(10.dp))
        Column(Modifier.weight(1f)) {
            Text(name, color = Ink, maxLines = 1)
            Text(if (expanded) "Нажмите, чтобы свернуть" else note, color = Dim, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
        Switch(on, change)
    }
}

@Composable
private fun Permit(text: String, action: String, click: () -> Unit) {
    Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(text, color = Ink, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis, style = MaterialTheme.typography.bodySmall)
        Text(action, color = Acc, modifier = Modifier.clickable(onClick = click).padding(8.dp))
    }
}

@Composable
private fun LinkRow(text: String, click: () -> Unit) {
    Row(Modifier.fillMaxWidth().height(48.dp).clickable(onClick = click), verticalAlignment = Alignment.CenterVertically) {
        Icon(Icons.Filled.Psychology, null, tint = Acc, modifier = Modifier.size(20.dp))
        Spacer(Modifier.width(10.dp))
        Text(text, color = Ink, modifier = Modifier.weight(1f), maxLines = 1)
    }
}

@Composable
private fun HourSlider(label: String, value: Int, save: (Int) -> Unit) {
    var v by remember(value) { mutableFloatStateOf(value.toFloat()) }
    InlineSlider(label, "${v.toInt()}:00") { PipSlider(v, 0f..23f, { v = it; save(it.toInt()) }) { save(v.toInt()) } }
}

@Composable
private fun IntSlider(label: String, value: Int, range: ClosedFloatingPointRange<Float>, save: (Int) -> Unit) {
    var v by remember(value) { mutableFloatStateOf(value.toFloat()) }
    InlineSlider(label, "${v.toInt()}") { PipSlider(v, range, { v = it; save(it.toInt()) }) { save(v.toInt()) } }
}

private fun notificationAccess(ctx: android.content.Context): Boolean {
    val flat = Settings.Secure.getString(ctx.contentResolver, "enabled_notification_listeners").orEmpty()
    return flat.contains(ctx.packageName)
}
