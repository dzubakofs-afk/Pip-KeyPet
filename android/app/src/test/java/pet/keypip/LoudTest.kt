package pet.keypip

import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.math.abs

class LoudTest {
    @Test fun quietToneRisesAndDoesNotClip() {
        val pcm = ShortArray(1600) { (800 * kotlin.math.sin(it / 8.0)).toInt().toShort() }
        val out = Loud.normalize(pcm, 140)
        val peak = Loud.peak(out)
        assertTrue(peak > Loud.peak(pcm))
        assertTrue(peak <= 32767)
        assertTrue(out.all { abs(it.toInt()) <= 32767 })
    }
}
