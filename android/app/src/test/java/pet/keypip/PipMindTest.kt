package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.util.Calendar

class PipMindTest {
    @Test fun parsesReminderAndTimer() {
        val remind = PipMind.parseAction("""{"say":"Запомнил.","mood":"happy","action":{"type":"remind","text":"выключить плиту","minutes":20}}""")
        assertEquals("remind", remind.type)
        assertEquals("выключить плиту", remind.text)
        assertEquals(20, remind.minutes)
        val timer = PipMind.parseAction("""{"say":"Таймер.","action":{"type":"timer","when":"через 5 минут"}}""")
        assertEquals("timer", timer.type)
        val due = PipMind.dueAt(timer, 1_000_000L)
        assertEquals(1_000_000L + 5 * 60_000L, due)
    }

    @Test fun tomorrowMorningSchedule() {
        val cal = Calendar.getInstance().apply {
            set(2026, Calendar.DECEMBER, 31, 22, 0, 0)
            set(Calendar.MILLISECOND, 0)
        }
        val action = MindAction(type = "remind", whenText = "завтра в 9", tomorrow = true, hour = 9)
        val due = PipMind.dueAt(action, cal.timeInMillis)!!
        val out = Calendar.getInstance().apply { timeInMillis = due }
        assertEquals(1, out.get(Calendar.DAY_OF_MONTH))
        assertEquals(9, out.get(Calendar.HOUR_OF_DAY))
    }

    @Test fun quietHoursWrapMidnight() {
        assertTrue(PipMind.quiet(23, 23, 7))
        assertTrue(PipMind.quiet(3, 23, 7))
        assertFalse(PipMind.quiet(8, 23, 7))
        assertTrue(PipMind.inMorning(7, 6, 11))
        assertFalse(PipMind.inMorning(11, 6, 11))
    }

    @Test fun disabledFeatureStaysOutOfPrompt() {
        val off = PipMind.prompt(MindCfg(reminders = false, summary = false, games = false, story = false, diary = false, phone = false, helper = false))
        assertTrue(off.contains("выключены"))
        assertFalse(off.contains("remind"))
        val on = PipMind.prompt(MindCfg())
        assertTrue(on.contains("remind"))
        assertTrue(on.contains("300"))
    }

    @Test fun walkSettingAndDailyCountStayApart() {
        assertEquals(2, PipMind.walkMaxFrom(max = null, legacy = 0))
        assertEquals(3, PipMind.walkMaxFrom(max = null, legacy = 3))
        assertEquals(4, PipMind.walkMaxFrom(max = 4, legacy = 1))
        assertEquals("nn_walk_max", PipMind.WALK_MAX)
        assertEquals("nn_walk_count", PipMind.WALK_COUNT)
    }

    @Test fun jokesDoNotRepeatUntilTheSetIsDone() {
        val first = PipMind.nextJoke(emptySet(), 0)
        val second = PipMind.nextJoke(first.second, 0)
        assertTrue(first.first != second.first)
        assertEquals(2, second.second.size)
        val reset = PipMind.nextJoke(PipMind.jokes.indices.toSet(), 1)
        assertEquals(1, reset.second.size)
    }

    @Test fun bankAndSmsCodesAreExcluded() {
        assertTrue(PipMind.secretNote("СберБанк", "Код", "никому"))
        assertTrue(PipMind.secretNote("Сообщения", "Код", "Ваш код 482193"))
        assertFalse(PipMind.secretNote("Telegram", "Мама", "Позвони"))
    }
}
