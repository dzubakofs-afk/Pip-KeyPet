package pet.keypip

/** What to do after a service discovery. Pure, so the fake transport can drive it. */
enum class UartStep { Ready, Refresh, Stop }

fun uartStep(hasNus: Boolean, alreadyRefreshed: Boolean): UartStep = when {
    hasNus -> UartStep.Ready
    !alreadyRefreshed -> UartStep.Refresh
    else -> UartStep.Stop
}

private val MAC = Regex("(?i)^([0-9A-F]{2}:){5}[0-9A-F]{2}$")

const val PIP_MFG_COMPANY = 0xFFFF

/** Pip only if the name, the Nordic UART UUID, or the manufacturer marker "Pi" is in the advertisement. */
fun provenPip(name: String?, hasNus: Boolean, marker: ByteArray?): Boolean {
    if (isPipName(name) || hasNus) return true
    return marker != null && marker.size >= 2 && marker[0] == 'P'.code.toByte() && marker[1] == 'i'.code.toByte()
}

/** Among a scan, the only address the app may open by itself. Foreign devices are never chosen. */
fun pickProvenPip(rows: List<Seen>, saved: String?): String? {
    val proven = rows.filter { it.pip }
    if (saved != null) proven.firstOrNull { it.address.equals(saved, true) }?.let { return it.address }
    return if (proven.size == 1) proven[0].address else null
}

/** A saved address is used only when the scan saw that same address. */
fun savedAddressConfirmed(saved: String?, scanned: Collection<String>): Boolean {
    if (saved.isNullOrBlank() || !MAC.matches(saved)) return false
    return scanned.any { it.equals(saved, ignoreCase = true) }
}
