package pet.keypip

import android.app.AlarmManager
import android.content.Intent
import android.os.Build
import android.provider.Settings
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Checkbox
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

@Composable
fun NeuralScreen() {
    val ctx = LocalContext.current
    var cfg by remember { mutableStateOf(PipMind.cfg(ctx)) }
    fun refresh() { cfg = PipMind.cfg(ctx) }
    val exact = Build.VERSION.SDK_INT < 31 || ctx.getSystemService(AlarmManager::class.java).canScheduleExactAlarms()
    val notesOn = notificationAccess(ctx)
    Screen("Нейронка") {
        CardBox {
            Text("Напоминания и таймеры", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.reminders) { PipMind.set(ctx, "nn_reminders", it); refresh() }
            if (cfg.reminders && !exact) {
                Text("Точные будильники не разрешены. Без них напоминание может опоздать.", color = Dim, modifier = Modifier.padding(top = 8.dp))
                Spacer(Modifier.height(8.dp))
                AccButton("Открыть настройки будильников") {
                    ctx.startActivity(Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }
            }
        }
        CardBox {
            Text("Утро с Пипом", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.morning) { PipMind.set(ctx, "nn_morning", it); refresh() }
            if (cfg.morning) {
                hourSlider("С", cfg.morningFrom) { PipMind.setInt(ctx, "nn_morning_from", it); refresh() }
                hourSlider("До", cfg.morningTo) { PipMind.setInt(ctx, "nn_morning_to", it); refresh() }
                intSlider("Цель шагов", cfg.stepGoal, 1000f..15000f) { PipMind.setInt(ctx, "nn_goal", it); refresh() }
            }
        }
        CardBox {
            Text("Сводка уведомлений", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.summary) { PipMind.set(ctx, "nn_summary", it); refresh() }
            Text(if (notesOn) "Доступ к уведомлениям есть" else "Доступа к уведомлениям нет", color = if (notesOn) Ink else Acc, modifier = Modifier.padding(top = 8.dp))
            if (!notesOn) {
                Spacer(Modifier.height(8.dp))
                AccButton("Дать доступ к уведомлениям") {
                    ctx.startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }
            }
            if (cfg.summary) {
                val apps = PipNotesStore.seen(ctx)
                if (apps.isEmpty()) Text("Пока ни одно приложение не присылало уведомлений.", color = Dim, modifier = Modifier.padding(top = 8.dp))
                apps.forEach { app ->
                    val locked = PipNotesStore.locked(ctx, app)
                    Row(Modifier.fillMaxWidth().padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                        Checkbox(checked = !locked && PipNotesStore.allowed(ctx, app), onCheckedChange = {
                            if (!locked) { PipNotesStore.setAllowed(ctx, app, it); refresh() }
                        }, enabled = !locked)
                        Text(if (locked) "$app · всегда скрыто" else app, color = if (locked) Dim else Ink)
                    }
                }
            }
        }
        CardBox {
            Text("Голосовые игры", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.games) { PipMind.set(ctx, "nn_games", it); refresh() }
        }
        CardBox {
            Text("Сказка на ночь", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.story) { PipMind.set(ctx, "nn_story", it); refresh() }
        }
        CardBox {
            Text("Тренер прогулок", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.walk) { PipMind.set(ctx, "nn_walk", it); refresh() }
            if (cfg.walk) {
                hourSlider("Проверять в", cfg.walkHour) { PipMind.setInt(ctx, "nn_walk_hour", it); refresh() }
                intSlider("Порог шагов", cfg.walkSteps, 500f..12000f) { PipMind.setInt(ctx, "nn_walk_steps", it); refresh() }
                intSlider("Прогулок в день", cfg.walkPerDay, 1f..6f) { PipMind.setInt(ctx, PipMind.WALK_MAX, it); refresh() }
            }
        }
        CardBox {
            Text("Дневник настроения", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.diary) { PipMind.set(ctx, "nn_diary", it); refresh() }
            if (cfg.diary) hourSlider("Спросить в", cfg.diaryHour) { PipMind.setInt(ctx, "nn_diary_hour", it); refresh() }
        }
        CardBox {
            Text("Управление телефоном", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.phone) { PipMind.set(ctx, "nn_phone", it); refresh() }
        }
        CardBox {
            Text("Перевод и помощник", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Включено", cfg.helper) { PipMind.set(ctx, "nn_helper", it); refresh() }
        }
        CardBox {
            Text("Когда Пип говорит сам", style = MaterialTheme.typography.titleMedium)
            hourSlider("Не беспокоить с", cfg.quietFrom) { PipMind.setInt(ctx, "nn_quiet_from", it); refresh() }
            hourSlider("Не беспокоить до", cfg.quietTo) { PipMind.setInt(ctx, "nn_quiet_to", it); refresh() }
            intSlider("Своих реплик в день", cfg.proactivePerDay, 1f..8f) { PipMind.setInt(ctx, "nn_proactive", it); refresh() }
            intSlider("Длина ответа", cfg.replyMax, 80f..600f) { PipMind.setInt(ctx, "nn_reply", it); refresh() }
        }
        CardBox {
            Text("Напоминания", style = MaterialTheme.typography.titleMedium)
            val items = PipAlarms.all(ctx)
            if (items.isEmpty()) Text("Активных напоминаний нет.", color = Dim, modifier = Modifier.padding(top = 8.dp))
            items.forEach { item ->
                Text("${SimpleDateFormat("d MMM HH:mm", Locale("ru")).format(Date(item.at))} · ${item.text}", color = Ink)
                AccButton("Удалить") { PipAlarms.remove(ctx, item.id) }
            }
        }
        CardBox {
            Text("Дневник", style = MaterialTheme.typography.titleMedium)
            val rows = PipDiary.all(ctx)
            if (rows.isEmpty()) Text("Записей пока нет.", color = Dim)
            rows.asReversed().forEach { (day, text) ->
                Text("$day · $text", color = Ink)
                AccButton("Удалить запись") { PipDiary.remove(ctx, day, text) }
            }
        }
        CardBox {
            Text("Пип", style = MaterialTheme.typography.titleMedium)
            val hub = (ctx.applicationContext as? PipApp)?.hub
            AccButton("Найти Пипа") { hub?.send(Protocol.op("find")) }
        }
        TalkSettings()
    }
}

@Composable
private fun mindSwitch(label: String, on: Boolean, change: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth().padding(top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(label, color = Ink, modifier = Modifier.weight(1f))
        Switch(on, change)
    }
}

@Composable
private fun hourSlider(label: String, value: Int, save: (Int) -> Unit) {
    var v by remember(value) { mutableFloatStateOf(value.toFloat()) }
    Text("$label ${v.toInt()}:00", color = Dim, modifier = Modifier.padding(top = 8.dp))
    PipSlider(v, 0f..23f, { v = it; save(it.toInt()) }) { save(v.toInt()) }
}

@Composable
private fun intSlider(label: String, value: Int, range: ClosedFloatingPointRange<Float>, save: (Int) -> Unit) {
    var v by remember(value) { mutableFloatStateOf(value.toFloat()) }
    Text("$label ${v.toInt()}", color = Dim, modifier = Modifier.padding(top = 8.dp))
    PipSlider(v, range, { v = it; save(it.toInt()) }) { save(v.toInt()) }
}

private fun notificationAccess(ctx: android.content.Context): Boolean {
    val flat = Settings.Secure.getString(ctx.contentResolver, "enabled_notification_listeners").orEmpty()
    return flat.contains(ctx.packageName)
}
