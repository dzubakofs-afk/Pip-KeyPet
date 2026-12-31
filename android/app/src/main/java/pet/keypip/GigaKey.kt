package pet.keypip

import java.util.Base64

/** Cleanup and masking for the GigaChat Authorization key. The raw key is never logged. */
object GigaKey {
    private val uuid = Regex("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$")

    fun clean(raw: String): String {
        var s = raw.trim()
        if (s.startsWith("Basic ", ignoreCase = true)) s = s.substring(6)
        return s.replace(Regex("\\s+"), "")
    }

    fun clientId(key: String): String? {
        val decoded = decode(key) ?: return null
        val id = decoded.substringBefore(':', "")
        val secret = decoded.substringAfter(':', "")
        if (!uuid.matches(id) || secret.isBlank()) return null
        return id
    }

    fun problem(raw: String): String? {
        val key = clean(raw)
        if (key.isEmpty()) return "Вставьте ключ авторизации."
        if (uuid.matches(key) || clientId(key) == null) {
            return "Нужен «Ключ авторизации» из проекта GigaChat API в Studio, а не Client ID."
        }
        return null
    }

    fun mask(key: String): String {
        if (key.length <= 8) return "••••"
        return key.take(4) + "…" + key.takeLast(4)
    }

    private fun decode(key: String): String? = try {
        String(Base64.getDecoder().decode(key), Charsets.UTF_8)
    } catch (_: Exception) {
        null
    }
}
