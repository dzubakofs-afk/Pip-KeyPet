package pet.keypip

/**
 * Одна операция GATT за раз. Следующая стартует только после колбэка или таймаута.
 * Тест подставляет свой исполнитель и проверяет, что операции не пересекаются.
 */
class GattQueue(
    private val later: (Long, () -> Unit) -> Unit,
    private val log: (String) -> Unit,
    private val gaveUp: (String) -> Unit = {},
) {
    private val ops = ArrayDeque<Op>()
    var busy: Boolean = false
        private set
    var started: Int = 0
        private set
    var maxBusy: Int = 0
        private set
    private var live = 0
    private var retrying = false

    fun add(name: String, timeoutMs: Long = 2500, run: () -> Boolean) {
        ops.add(Op(name, timeoutMs, run, 0))
        kick()
    }

    fun done(why: String = "") {
        if (!busy) return
        if (why.isNotEmpty()) log(why)
        busy = false
        live--
        kick()
    }

    fun clear() {
        ops.clear()
        busy = false
        retrying = false
        live = 0
    }

    private fun kick() {
        if (busy || retrying) return
        val op = ops.removeFirstOrNull() ?: return
        busy = true
        live++
        started++
        if (live > maxBusy) maxBusy = live
        val ok = try { op.run() } catch (e: Exception) { log("${op.name}: ${e.message}"); false }
        if (!ok) {
            if (op.tries < 3) {
                log("${op.name}: не стартовала, повтор ${op.tries + 1}")
                busy = false
                live--
                retrying = true
                later(250) {
                    retrying = false
                    ops.addFirst(op.copy(tries = op.tries + 1))
                    kick()
                }
            } else {
                log("${op.name}: не стартовала после 3 повторов")
                busy = false
                live--
                gaveUp(op.name)
                kick()
            }
            return
        }
        val token = started
        later(op.timeoutMs) {
            if (busy && started == token) {
                log("${op.name}: нет ответа за ${op.timeoutMs} мс")
                done()
            }
        }
    }

    private data class Op(val name: String, val timeoutMs: Long, val run: () -> Boolean, val tries: Int)
}
