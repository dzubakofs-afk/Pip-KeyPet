package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.util.Base64

class GigaKeyTest {
    private val id = "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"
    private val key = Base64.getEncoder().encodeToString("$id:secret-value".toByteArray())

    @Test fun stripsBasicPrefixSpacesAndNewlines() {
        val dirty = "  Basic \n$key\n "
        assertEquals(key, GigaKey.clean(dirty))
        assertEquals(id, GigaKey.clientId(GigaKey.clean(dirty)))
        assertNull(GigaKey.problem(dirty))
    }

    @Test fun clientIdAloneIsRejected() {
        assertTrue(GigaKey.problem(id)!!.contains("Ключ авторизации"))
        assertTrue(GigaKey.problem("not-a-key")!!.contains("Ключ авторизации"))
    }

    @Test fun maskKeepsOnlyEnds() {
        assertEquals(key.take(4) + "…" + key.takeLast(4), GigaKey.mask(key))
        assertEquals("••••", GigaKey.mask("short"))
    }
}
