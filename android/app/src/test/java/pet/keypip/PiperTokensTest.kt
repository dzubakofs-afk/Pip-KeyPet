package pet.keypip

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File

class PiperTokensTest {
    @Test fun diphthongsAreDroppedAndSinglePhonemesStay() {
        assertFalse(PiperTokens.keep("aɪ"))
        assertFalse(PiperTokens.keep("oʊ"))
        assertFalse(PiperTokens.keep("\n"))
        assertTrue(PiperTokens.keep("a"))
        assertTrue(PiperTokens.keep("ɪ"))
        assertTrue(PiperTokens.keep(" "))
    }

    @Test fun repairRemovesTheLinesThatMakeSherpaExit() {
        val file = File.createTempFile("tokens", ".txt")
        file.writeText("_ 0\na 10\naɪ 161\n  3\n")
        PiperTokens.repair(file)
        val text = file.readText()
        assertTrue(text.contains("a 10"))
        assertTrue(text.contains("  3"))
        assertFalse(text.contains("aɪ"))
        file.delete()
    }
}
