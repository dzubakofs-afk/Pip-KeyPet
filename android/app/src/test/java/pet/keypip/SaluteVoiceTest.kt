package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Test

class SaluteVoiceTest {
    @Test fun threeVoicesMapToSaluteCodes() {
        assertEquals("May_24000", SaluteVoice.id(null))
        assertEquals("May_24000", SaluteVoice.id(SaluteVoice.FEMALE))
        assertEquals("Ost_24000", SaluteVoice.id(SaluteVoice.NEUTRAL))
        assertEquals("Tur_24000", SaluteVoice.id(SaluteVoice.MALE))
    }

    @Test fun pcm24kResamplesTo16k() {
        val src = ShortArray(240) { it.toShort() }
        val out = SaluteSpeech.resample(src, 24000, 16000)
        assertEquals(160, out.size)
    }
}
