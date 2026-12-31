package pet.keypip

import android.app.AlarmManager
import android.content.Context
import android.content.Intent
import android.os.Build
import android.provider.Settings
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.ui.Alignment
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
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
    Screen("Нейронка") {
        CardBox {
            Text("Умения", style = MaterialTheme.typography.titleMedium)
            mindSwitch("Напоминания и таймеры", cfg.reminders) { PipMind.set(ctx, "nn_reminders", it); refresh() }
            mindSwitch("Утро с Пипом", cfg.morning) { PipMind.set(ctx, "nn_morning", it); refresh() }
            mindSwitch("Сводка уведомлений", cfg.summary) { PipMind.set(ctx, "nn_summary", it); refresh() }
            mindSwitch("Голосовые игры", cfg.games) { PipMind.set(ctx, "nn_games", it); refresh() }
            mindSwitch("Сказка на ночь", cfg.story) { PipMind.set(ctx, "nn_story", it); refresh() }
            mindSwitch("Тренер прогулок", cfg.walk) { PipMind.set(ctx, "nn_walk", it); refresh() }
            mindSwitch("Дневник настроения", cfg.diary) { PipMind.set(ctx, "nn_diary", it); refresh() }
            mindSwitch("Управление телефоном", cfg.phone) { PipMind.set(ctx, "nn_phone", it); refresh() }
            mindSwitch("Перевод и помощник", cfg.helper) { PipMind.set(ctx, "nn_helper", it); refresh() }
        }
        CardBox {
            Text("Когда можно говорить самому", style = MaterialTheme.typography.titleMedium)
            Text("Утро с ${cfg.morningFrom}:00 до ${cfg.morningTo}:00", color = Dim)
            Text("Не беспокоить с ${cfg.quietFrom}:00 до ${cfg.quietTo}:00", color = Dim)
            Text("Прогулка после ${cfg.walkHour}:00, если шагов меньше ${cfg.walkSteps}", color = Dim)
            Text("Сам начинает не чаще ${cfg.proactivePerDay} раз в день, прогулок до ${cfg.walkPerDay}", color = Dim)
            Text("Дневник в ${cfg.diaryHour}:00, цель ${cfg.stepGoal} шагов, ответ до ${cfg.replyMax} знаков", color = Dim)
            Spacer(Modifier.height(8.dp))
            AccButton("Тихие часы: 23–7") { PipMind.setInt(ctx, "nn_quiet_from", 23); PipMind.setInt(ctx, "nn_quiet_to", 7); refresh() }
            AccButton("Утро: 6–11") { PipMind.setInt(ctx, "nn_morning_from", 6); PipMind.setInt(ctx, "nn_morning_to", 11); refresh() }
            AccButton("Ответ до 300 знаков") { PipMind.setInt(ctx, "nn_reply", 300); refresh() }
            AccButton("Сам до 4 раз в день") { PipMind.setInt(ctx, "nn_proactive", 4); refresh() }
        }
        CardBox {
            Text("Напоминания", style = MaterialTheme.typography.titleMedium)
            val items = PipAlarms.all(ctx)
            if (items.isEmpty()) Text("Активных напоминаний нет.", color = Dim, modifier = Modifier.padding(top = 8.dp))
            items.forEach { item ->
                Text("${SimpleDateFormat("d MMM HH:mm", Locale("ru")).format(Date(item.at))} · ${item.text}", color = Ink)
                AccButton("Удалить") { PipAlarms.remove(ctx, item.id) }
            }
            Spacer(Modifier.height(8.dp))
            AccButton("Разрешить точные будильники") {
                if (Build.VERSION.SDK_INT >= 31) {
                    val am = ctx.getSystemService(AlarmManager::class.java)
                    if (!am.canScheduleExactAlarms()) ctx.startActivity(Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }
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
