package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Test

class GigaUrlTest {
    @Test fun buildsPathsWithoutApiPrefix() {
        assertEquals("https://api.giga.chat/v1/chat/completions", GigaUrl.chat("https://api.giga.chat/"))
        assertEquals("https://api.giga.chat/v1/models", GigaUrl.models(""))
    }

    @Test fun oldHostMigratesToTheNewBase() {
        assertEquals(GigaUrl.DEFAULT, GigaUrl.migrate("https://gigachat.devices.sberbank.ru"))
        assertEquals(GigaUrl.DEFAULT, GigaUrl.migrate("https://gigachat.devices.sberbank.ru/api"))
        assertEquals("https://pip.example", GigaUrl.migrate("https://pip.example/"))
    }
}
