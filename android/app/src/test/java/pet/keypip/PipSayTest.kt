package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Test

class PipSayTest {
    @Test fun trailingMoodOnTheSameLineIsRemoved() {
        val r = PipSay.parse("Привет-привет! Я тут, мой маленький друг. happy")
        assertEquals("Привет-привет! Я тут, мой маленький друг.", r.text)
        assertEquals("happy", r.mood)
        assertFalse(r.text.contains("happy"))
    }

    @Test fun emojiAndLatinAreRemovedBeforeSpeech() {
        val r = PipSay.parse("...для игр! 😊 weather неизвестна happy")
        assertEquals("...для игр! неизвестна", r.text)
        assertEquals("happy", r.mood)
        assertFalse(r.text.contains("weather"))
        assertFalse(r.text.contains("😊"))
    }

    @Test fun jsonAndBracketTags() {
        val json = PipSay.parse("""{"say":"Пойдём гулять?","mood":"curious","remember":["любит гулять"]}""")
        assertEquals("Пойдём гулять?", json.text)
        assertEquals("curious", json.mood)
        assertEquals(listOf("любит гулять"), json.memory.remember)
        val tagged = PipSay.parse("[sleepy] Я уже клюю носом.")
        assertEquals("Я уже клюю носом.", tagged.text)
        assertEquals("sleepy", tagged.mood)
    }

    @Test fun brandNamesStay() {
        assertEquals("Bluetooth и USB на месте", PipSay.clean("Bluetooth и USB на месте"))
    }

    @Test fun stressMarksStayForSpeechAndLeaveTheScreen() {
        val r = PipSay.parse("""{"say":"Это з+амок и замо'к.","mood":"curious"}""")
        assertEquals("Это замок и замок.", r.text)
        assertEquals("Это за'мок и замо'к.", r.speak)
        assertEquals("Это з+амок и зам+ок.", PipSay.piper(r.speak))
        assertEquals("Пи'п, приве'т", PipSay.stress("Пип, привет"))
        assertEquals(300, PipSay.spoken("я".repeat(340)).length)
    }
}
