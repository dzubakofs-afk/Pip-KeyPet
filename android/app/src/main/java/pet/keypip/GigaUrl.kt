package pet.keypip

/** New GigaChat host. Paths have no /api prefix. */
object GigaUrl {
    const val DEFAULT = "https://api.giga.chat"
    private const val OLD = "gigachat.devices.sberbank.ru"

    fun migrate(saved: String?): String {
        val s = saved?.trim().orEmpty().trimEnd('/')
        if (s.isEmpty() || s.contains(OLD)) return DEFAULT
        return s
    }

    fun chat(base: String) = migrate(base) + "/v1/chat/completions"
    fun models(base: String) = migrate(base) + "/v1/models"
}
