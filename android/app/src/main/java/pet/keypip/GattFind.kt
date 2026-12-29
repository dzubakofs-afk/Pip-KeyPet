package pet.keypip

/** What to do after a service discovery. Pure, so the fake transport can drive it. */
enum class UartStep { Ready, Refresh, Stop }

fun uartStep(hasNus: Boolean, alreadyRefreshed: Boolean): UartStep = when {
    hasNus -> UartStep.Ready
    !alreadyRefreshed -> UartStep.Refresh
    else -> UartStep.Stop
}

private val MAC = Regex("(?i)^([0-9A-F]{2}:){5}[0-9A-F]{2}$")

/** A saved address is used only when the scan saw that same address. */
fun savedAddressConfirmed(saved: String?, scanned: Collection<String>): Boolean {
    if (saved.isNullOrBlank() || !MAC.matches(saved)) return false
    return scanned.any { it.equals(saved, ignoreCase = true) }
}
