package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Test

class GigaPickTest {
    private val sample = listOf(
        GigaModel("Embeddings", "embedder"),
        GigaModel("GigaChat-2-Pro", "chat"),
        GigaModel("GigaChat-2", "chat"),
        GigaModel("GigaChat-2-Max", "chat"),
        GigaModel("GigaChat-3-Ultra", "chat"),
    )

    @Test fun autoPrefersLite() {
        assertEquals("GigaChat-2", GigaPick.pick(sample, "auto"))
        assertEquals("GigaChat-2", GigaPick.pick(sample, null))
    }

    @Test fun savedChoiceWinsWhenStillListed() {
        assertEquals("GigaChat-2-Max", GigaPick.pick(sample, "GigaChat-2-Max"))
        assertEquals("GigaChat-2", GigaPick.pick(sample, "GigaChat"))
    }

    @Test fun skipsEmbeddingsWhenNoLite() {
        val only = listOf(GigaModel("EmbeddingsGigaR", "embedder"), GigaModel("GigaChat-2-Pro", "chat"))
        assertEquals("GigaChat-2-Pro", GigaPick.pick(only, "auto"))
    }
}
