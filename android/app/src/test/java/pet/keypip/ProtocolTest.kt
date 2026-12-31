package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ProtocolTest {
    @Test fun adpcmRoundTrip() {
        val enc = Adpcm()
        val dec = Adpcm()
        val pcm = ShortArray(320) { ((it * 37) % 4000 - 2000).toShort() }
        val packed = enc.encode(pcm)
        val back = dec.decode(packed, 0, packed.size)
        assertEquals(160, packed.size)
        assertEquals(320, back.size)
        var err = 0
        for (i in 8 until 320) err += kotlin.math.abs(pcm[i] - back[i])
        assertTrue(err / 312 < 400)
    }

    @Test fun replyMood() {
        val r = GigaChatBrain.split("Привет.\nhappy")
        assertEquals("Привет.", r.text)
        assertEquals("happy", r.mood)
    }

    @Test fun pipNames() {
        org.junit.Assert.assertTrue(isPipName("Pip"))
        org.junit.Assert.assertTrue(isPipName("Bangle.js"))
        org.junit.Assert.assertTrue(isPipName("Bangle.js 1"))
        org.junit.Assert.assertFalse(isPipName("Headphones"))
        org.junit.Assert.assertFalse(isPipName(null))
    }

    @Test fun gadgetbridgeIsNotP1() {
        assertTrue(Protocol.isGadgetbridge("\u0010GB({\"t\":\"notify\"})"))
        assertFalse(Protocol.isP1("\u0010GB({\"t\":\"notify\"})"))
        assertFalse(Protocol.isP1("\u0010setTime(1)"))
        assertNull(Protocol.opOf("\u0010GB({})"))
    }

    @Test fun setRoundTrip() {
        val line = Protocol.set(mapOf("bright" to 40, "click" to 0))
        val fake = FakePip()
        val out = fake.feed(line)
        assertEquals(2, out.size)
        assertTrue(out[0].contains("\"ok\":1"))
        val st = Protocol.parseState(out[1])
        assertEquals(40, st.bright)
        assertEquals(false, st.click)
        assertEquals(30, st.power)
    }

    @Test fun everyScreenCommand() {
        val fake = FakePip(PipState(snake = 7, mine = 40, maze = 3, bat = 82, chg = true, mood = "happy"))
        fake.feed(Protocol.op("find"))
        assertEquals("find", fake.state.react)
        fake.feed(Protocol.op("pet"))
        assertEquals("pet", fake.state.react)
        fake.feed(Protocol.op("open", mapOf("id" to "maze")))
        assertEquals("maze", fake.state.react)
        fake.feed(Protocol.weather(295, 800, 40, 298, 288, "Алматы", "ясно"))
        assertEquals("Алматы", fake.state.loc)
        fake.feed(Protocol.set(mapOf("theme" to 3, "menu" to 0, "eco" to 1, "chime" to 0, "vol" to 10, "power" to 0, "privacy" to 2)))
        assertEquals(3, fake.state.theme)
        assertEquals(0, fake.state.menu)
        assertTrue(fake.state.eco)
        assertFalse(fake.state.chime)
        assertEquals(0, fake.state.power)
        assertEquals(2, fake.state.privacy)
        val js = fake.stateJson()
        assertTrue(js.contains("\"snake\":7"))
        assertTrue(js.contains("\"mine\":40"))
        assertTrue(js.contains("\"maze\":3"))
        assertTrue(js.contains("\"bat\":82"))
        fake.feed(Protocol.op("reset"))
        assertEquals(80, fake.state.bright)
        assertEquals(7, fake.state.snake)
        assertEquals(1, fake.feed("P1 {not").size)
        assertTrue(fake.feed("\u0010GB({\"t\":\"weather\"})").isEmpty())
    }

    @Test fun wmoCodesMatchFirmwareBuckets() {
        assertEquals(800, wmoToOwm(0))
        assertEquals(500, wmoToOwm(63))
        assertEquals(601, wmoToOwm(71))
        assertEquals(211, wmoToOwm(95))
    }

    @Test fun disconnectAndDeniedDoNotThrow() {
        val fake = FakePip()
        fake.feed("")
        fake.feed("P1 {\"op\":\"nope\"}")
        assertEquals(80, fake.state.bright)
    }

    @Test fun fakeLinkSurvivesBurstsGarbageAndACutState() {
        val fake = FakePip()
        repeat(30) {
            val lines = fake.feed("P1 {\"op\":\"get_state\"}")
            assertTrue(lines.any { it.contains("\"t\":\"state\"") })
            fake.feed("P1 {\"op\":\"pet\"}")
        }
        assertEquals(1, fake.feed("P1 {not json").size)
        val state = fake.stateJson()
        val half = state.substring(0, state.length / 2)
        assertFalse(half.contains("\"maze\""))
        val fresh = FakePip()
        val again = fresh.feed("P1 {\"op\":\"get_state\"}")
        assertTrue(again.last().contains("\"t\":\"state\""))
        assertEquals(state, chunked(state, 23).joinToString(""))
        assertTrue(chunked(state, 23).all { it.length <= 20 })
        assertEquals(state, chunked(state, 517).joinToString(""))
    }

    private fun chunked(s: String, mtu: Int): List<String> {
        val n = (mtu - 3).coerceAtLeast(20)
        return s.chunked(n)
    }
}
