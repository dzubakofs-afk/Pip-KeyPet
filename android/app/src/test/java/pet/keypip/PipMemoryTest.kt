package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class PipMemoryTest {
    @Test fun parseRememberAndForget() {
        val delta = PipMemory.parse(
            """{"say":"Запомнил.","mood":"happy","remember":["хозяина зовут Саша","любит чай"],"forget":["старый адрес"]}""",
        )
        assertEquals(listOf("хозяина зовут Саша", "любит чай"), delta.remember)
        assertEquals(listOf("старый адрес"), delta.forget)
        val spoken = PipSay.parse(
            """{"say":"Запомнил.","mood":"happy","remember":["хозяина зовут Саша"]}""",
        )
        assertEquals("Запомнил.", spoken.text)
        assertEquals(listOf("хозяина зовут Саша"), spoken.memory.remember)
    }

    @Test fun parseReplaceAndSingleForget() {
        val delta = PipMemory.parse(
            """текст {"say":"Хорошо.","mood":"content","remember":{"replace":"любит чай","with":"любит кофе"},"forget":"старый адрес"} хвост""",
        )
        assertEquals("любит чай", delta.replaceOld)
        assertEquals("любит кофе", delta.replaceNew)
        assertEquals(listOf("старый адрес"), delta.forget)
        assertTrue(delta.remember.isEmpty())
    }

    @Test fun rememberKeepsAtMostTwoFacts() {
        val delta = PipMemory.parse(
            """{"say":"Ок.","mood":"content","remember":["один","два","три"]}""",
        )
        assertEquals(listOf("один", "два"), delta.remember)
    }

    @Test fun duplicatesAreDropped() {
        val next = PipMemory.apply(
            listOf("Хозяина зовут Саша", "любит чай"),
            MemoryDelta(remember = listOf("хозяина зовут саша", "есть кот")),
        )
        assertEquals(listOf("Хозяина зовут Саша", "любит чай", "есть кот"), next)
    }

    @Test fun fullMemoryDropsTheOldest() {
        val start = (1..40).map { "факт $it" }
        val next = PipMemory.apply(start, MemoryDelta(remember = listOf("новый факт")))
        assertEquals(40, next.size)
        assertFalse(next.contains("факт 1"))
        assertEquals("факт 2", next.first())
        assertEquals("новый факт", next.last())
    }

    @Test fun forgetRemovesMatchingFact() {
        val next = PipMemory.apply(
            listOf("хозяина зовут Саша", "любит чай", "есть кот Барсик"),
            MemoryDelta(forget = listOf("любит чай")),
        )
        assertEquals(listOf("хозяина зовут Саша", "есть кот Барсик"), next)
    }

    @Test fun replaceSwapsOneFact() {
        val next = PipMemory.apply(
            listOf("любит чай", "есть кот"),
            MemoryDelta(replaceOld = "любит чай", replaceNew = "любит кофе"),
        )
        assertEquals(listOf("любит кофе", "есть кот"), next)
    }

    @Test fun factIsCutToOneHundredChars() {
        val long = "а".repeat(140)
        val next = PipMemory.apply(emptyList(), MemoryDelta(remember = listOf(long)))
        assertEquals(100, next.single().length)
    }

    @Test fun historyKeepsTwentyAndSendsEight() {
        val lines = (1..24).map { "user" to "реплика $it" }
        val kept = PipMemory.trimHistory(lines)
        assertEquals(20, kept.size)
        assertEquals("реплика 5", kept.first().second)
        assertEquals(8, PipMemory.SEND)
        assertEquals("реплика 17", kept.takeLast(PipMemory.SEND).first().second)
    }

    @Test fun promptUsesFactsWithoutAskingToListThem() {
        val text = PipMemory.prompt(listOf("хозяина зовут Саша"), on = true)
        assertTrue(text.contains("Что ты знаешь о хозяине"))
        assertTrue(text.contains("хозяина зовут Саша"))
        assertTrue(text.contains("Не перечисляй"))
        assertTrue(PipMemory.prompt(emptyList(), on = false).contains("Память выключена"))
    }
}
