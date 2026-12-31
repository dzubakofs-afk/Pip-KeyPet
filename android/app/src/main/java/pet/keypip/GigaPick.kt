package pet.keypip

data class GigaModel(val id: String, val type: String)

/** Picks a chat model from the list the server returned. Embeddings and checkers are skipped. */
object GigaPick {
    fun chat(models: List<GigaModel>): List<GigaModel> =
        models.filter { it.type == "chat" || (it.type.isBlank() && !it.id.contains("Embed", ignoreCase = true) && !it.id.contains("aicheck", ignoreCase = true)) }

    fun pick(models: List<GigaModel>, preferred: String?): String {
        val chat = chat(models)
        if (!preferred.isNullOrBlank() && preferred != "auto" && chat.any { it.id == preferred }) return preferred
        val lite = chat.firstOrNull { it.id.contains("Lite", ignoreCase = true) }
            ?: chat.firstOrNull {
                it.id.startsWith("GigaChat-2") &&
                    !it.id.contains("Pro", ignoreCase = true) &&
                    !it.id.contains("Max", ignoreCase = true) &&
                    !it.id.contains("Ultra", ignoreCase = true)
            }
        return lite?.id ?: chat.firstOrNull()?.id ?: throw TalkFail("Сервер не вернул модель для разговора")
    }
}
