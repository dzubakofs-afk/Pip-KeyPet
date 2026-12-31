package pet.keypip

import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.location.LocationManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import java.util.ArrayDeque
import java.util.UUID

enum class Phase { Off, NeedPermission, NeedLocation, Searching, Connecting, Bonding, Connected, Lost }

data class Seen(val name: String, val address: String, val rssi: Int, val pip: Boolean = false)

interface PipLink {
    val phase: Phase
    val state: PipState
    val found: List<Seen>
    val log: String
    fun start()
    fun connect(address: String)
    fun send(line: String)
    fun useDemo()
    fun forget()
}

private val NUS = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e")
private val RX = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e")
private val TX = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e")
private val CCC = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
private val AUD = UUID.fromString("50495054-414c-4b31-0000-000000000001")
private val AUD_TX = UUID.fromString("50495054-414c-4b31-0000-000000000002")
private val AUD_RX = UUID.fromString("50495054-414c-4b31-0000-000000000003")

fun isPipName(name: String?): Boolean {
    if (name.isNullOrBlank()) return false
    val n = name.trim()
    return n == "Pip" || n.startsWith("Pip") || n.startsWith("Bangle.js")
}

class PipHub(private val app: Context) : PipLink {
    override var phase: Phase = Phase.Searching
        private set
    override var state: PipState = PipState()
        private set
    var weather: WeatherNow = WeatherNow()
        private set
    var weatherNote: String = "Погоду ещё не запрашивали"
        private set
    fun rememberWeather(now: WeatherNow) { weather = now; heard(state) }
    var onAudio: ((ByteArray) -> Unit)? = null
    var onTalkLine: ((String) -> Unit)? = null
    private var audRx: BluetoothGattCharacteristic? = null

    @SuppressLint("MissingPermission")
    fun sendAudio(pkt: ByteArray) {
        val g = gatt ?: return
        val ch = audRx ?: return
        gattQ.add("audio") {
            ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
            ch.value = pkt
            try { g.writeCharacteristic(ch) } catch (e: SecurityException) { note("audio ${e.message}"); false }
        }
    }

    @SuppressLint("MissingPermission")
    private fun beginSetup(g: BluetoothGatt) {
        if (setup) return
        if (g.device.bondState != BluetoothDevice.BOND_BONDED) {
            note("жду сопряжение, CCCD пока не пишу")
            return
        }
        setup = true
        note("очередь: MTU, затем CCCD по одному")
        gattQ.add("mtu", 2000) {
            try { g.requestMtu(517) } catch (e: SecurityException) { note("mtu ${e.message}"); false }
        }
        val audio = g.getService(AUD)?.getCharacteristic(AUD_TX)
        if (audio != null) queueCccd(g, audio, "cccd audio")
        val tx = g.getService(NUS)?.getCharacteristic(TX)
        if (tx == null) { fail("нет TX"); return }
        queueCccd(g, tx, "cccd nus")
        gattQ.add("phy", 1500) {
            if (Build.VERSION.SDK_INT < 26) return@add true
            try {
                g.setPreferredPhy(BluetoothDevice.PHY_LE_2M_MASK, BluetoothDevice.PHY_LE_2M_MASK, BluetoothDevice.PHY_OPTION_NO_PREFERRED)
                true
            } catch (e: Exception) { note("phy ${e.message}"); false }
        }
    }

    @SuppressLint("MissingPermission")
    private fun queueCccd(g: BluetoothGatt, ch: BluetoothGattCharacteristic, name: String) {
        gattQ.add(name) {
            if ((ch.properties and BluetoothGattCharacteristic.PROPERTY_NOTIFY) == 0) {
                note("$name: у характеристики нет NOTIFY")
                return@add false
            }
            g.setCharacteristicNotification(ch, true)
            val d = ch.getDescriptor(CCC)
            if (d == null) { note("$name: нет CCCD"); return@add false }
            d.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
            val ok = try { g.writeDescriptor(d) } catch (e: SecurityException) { note("$name ${e.message}"); false }
            if (!ok) note("$name: writeDescriptor вернул false")
            ok
        }
    }

    fun pushWeather(city: String) {
        Thread {
            try {
                val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
                val got = openMeteo(city.ifBlank { prefs.getString("city", null) ?: "Москва" }, prefs.getBoolean("c", true))
                rememberWeather(got.second)
                val fetched = java.text.SimpleDateFormat("HH:mm", java.util.Locale.getDefault()).format(java.util.Date())
                if (phase != Phase.Connected && demo == null) {
                    weatherNote = "Сводка на $fetched есть, но Пип не на связи"
                    heard(state)
                    return@Thread
                }
                send(got.first)
                weatherNote = "Сводка на $fetched, отправлена Пипу в $fetched"
                heard(state)
            } catch (e: WeatherFail) {
                weatherNote = e.why
                heard(state)
            } catch (e: Exception) {
                weatherNote = "Погоду не отправил: ${e.message ?: "ошибка сети"}"
                heard(state)
            }
        }.start()
    }
    override var found: List<Seen> = emptyList()
        private set
    override var log: String = ""
        private set
    var heard: (PipState) -> Unit = {}
    var phaseHeard: (Phase) -> Unit = {}
    private val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
    private val lines = ArrayDeque<String>()
    private var demo: FakePip? = null
    private var gatt: BluetoothGatt? = null
    private var rx: BluetoothGattCharacteristic? = null
    private var mtu = 23
    private var retries = 0
    private var gen = 0 /* callbacks from a closed GATT must not start another connect */
    private var ready = false
    private var writing = false
    private val out = ArrayDeque<ByteArray>()
    private val buf = StringBuilder()
    private val seen = LinkedHashMap<String, Seen>()
    private var scanCb: ScanCallback? = null
    private var bondReg = false
    private var refreshed = false
    private var proven = false
    private var setup = false
    private val main = Handler(Looper.getMainLooper())
    private val gattQ = GattQueue({ ms, job -> main.postDelayed(job, ms) }, { note(it) }, { fail("GATT $it не выполнен") })

    private val bondRx = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            if (i.action != BluetoothDevice.ACTION_BOND_STATE_CHANGED) return
            val d = if (Build.VERSION.SDK_INT >= 33) i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice::class.java)
            else @Suppress("DEPRECATION") i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE)
            val st = i.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, BluetoothDevice.BOND_NONE)
            note("bond ${d?.address} -> $st")
            if (st == BluetoothDevice.BOND_BONDING) setPhase(Phase.Bonding)
            if (st == BluetoothDevice.BOND_BONDED) {
                val g = gatt
                if (g != null && g.getService(NUS) != null) beginSetup(g)
                else try { gatt?.discoverServices() } catch (e: SecurityException) { note("discover ${e.message}") }
            }
        }
    }

    override fun useDemo() {
        closeGatt()
        demo = FakePip(state)
        prefs.edit().putBoolean("demo", true).apply()
        setPhase(Phase.Connected)
        ingest(demo!!.stateJson())
    }

    override fun forget() {
        prefs.edit().remove("mac").remove("demo").apply()
        demo = null
        closeGatt()
        setPhase(Phase.Searching)
    }

    override fun start() {
        if (prefs.getBoolean("demo", false)) { useDemo(); return }
        if (phase == Phase.Connecting || phase == Phase.Bonding || phase == Phase.Connected) {
            note("уже соединяюсь, второй поиск не начинаю")
            return
        }
        ensureBond()
        val mgr = app.getSystemService(BluetoothManager::class.java)
        val adapter = mgr?.adapter
        if (adapter == null || !adapter.isEnabled) { setPhase(Phase.Off); note("bluetooth выключен"); return }
        if (!canUse()) { setPhase(Phase.NeedPermission); note("нет разрешения bluetooth"); return }
        if (Build.VERSION.SDK_INT < 31 && !locationOn()) {
            setPhase(Phase.NeedLocation); note("на этой версии Android поиск требует включённую геолокацию"); return
        }
        scan(adapter) /* the saved address is used only after the scan sees it */
    }

    override fun connect(address: String) {
        val adapter = app.getSystemService(BluetoothManager::class.java)?.adapter ?: return
        stopScan(adapter) /* one device, and the scan stays off until this attempt ends */
        prefs.edit().putString("mac", address).putBoolean("demo", false).apply()
        demo = null
        retries = 0
        refreshed = false
        proven = found.any { it.address.equals(address, true) && it.pip }
        openGatt(adapter.getRemoteDevice(address), false)
    }

    override fun send(line: String) {
        optimistic(line)
        val fake = demo
        if (fake != null) {
            fake.feed(ensureNl(line).trim()).forEach { ingest(it) }
            return
        }
        if (!ready) { lines.add(ensureNl(line)); return }
        enqueue(ensureNl(line))
    }

    @SuppressLint("MissingPermission")
    private fun scan(adapter: BluetoothAdapter) {
        setPhase(Phase.Searching)
        stopScan(adapter)
        val settings = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        val cb = object : ScanCallback() {
            override fun onScanResult(type: Int, result: ScanResult) {
                val rec = result.scanRecord?.deviceName
                val dev = result.device.name
                val name = rec ?: dev
                note("scan ${result.device.address} rssi=${result.rssi} name=${name ?: "—"} rec=${rec ?: "—"}")
                if (phase == Phase.Connecting || phase == Phase.Bonding || phase == Phase.Connected) return
                val uuids = result.scanRecord?.serviceUuids?.map { it.uuid } ?: emptyList()
                val marker = result.scanRecord?.getManufacturerSpecificData(PIP_MFG_COMPANY)
                val pip = provenPip(name, uuids.contains(NUS), marker)
                val row = Seen(name ?: result.device.address, result.device.address, result.rssi, pip)
                seen[row.address] = row
                found = seen.values.toList()
                phaseHeard(phase)
                val saved = prefs.getString("mac", null)
                if (saved != null && !provenPip(name, uuids.contains(NUS), marker) && saved.equals(row.address, true)) {
                    note("сохранённый адрес $saved не Пип, забываю его")
                    prefs.edit().remove("mac").apply()
                }
                val pick = pickProvenPip(seen.values.toList(), prefs.getString("mac", null))
                if (pick != null && phase == Phase.Searching) {
                    note("это Пип $pick, соединяюсь")
                    connect(pick)
                }
            }
            override fun onScanFailed(errorCode: Int) { note("scan failed $errorCode"); setPhase(Phase.Lost) }
        }
        scanCb = cb
        try { adapter.bluetoothLeScanner?.startScan(null, settings, cb) ?: run { setPhase(Phase.Off); return } }
        catch (e: SecurityException) { note("scan ${e.message}"); setPhase(Phase.NeedPermission) }
    }

    @SuppressLint("MissingPermission")
    private fun openGatt(device: BluetoothDevice, auto: Boolean) {
        closeGatt()
        val mine = ++gen
        setPhase(Phase.Connecting)
        note("connectGatt ${device.address} auto=$auto bond=${device.bondState}")
        if (device.bondState == BluetoothDevice.BOND_BONDING) setPhase(Phase.Bonding)
        try {
            gatt = device.connectGatt(app, auto, cb, BluetoothDevice.TRANSPORT_LE)
            if (gatt == null) fail("телефон не открыл соединение")
        } catch (e: SecurityException) { note("connect ${e.message}"); setPhase(Phase.NeedPermission) }
        if (mine != gen) return
    }

    private fun fail(why: String) {
        note(why)
        closeGatt()
        setPhase(Phase.Lost)
    }

    private val cb = object : BluetoothGattCallback() {
        @SuppressLint("MissingPermission")
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (g !== gatt) { note("чужой gatt, закрываю"); try { g.close() } catch (_: Exception) {}; return }
            note("gatt state=$newState status=$status")
            if (status == 133 && retries < 3 && proven) {
                retries++
                val wait = 400L * retries
                val mine = gen
                note("133, повтор $retries через ${wait} мс")
                try { g.close() } catch (_: Exception) {}
                gatt = null
                Handler(Looper.getMainLooper()).postDelayed({
                    if (mine == gen && phase != Phase.Connected) openGatt(g.device, false)
                }, wait)
                return
            }
            if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                ready = false
                setup = false
                gattQ.clear()
                try { g.discoverServices() } catch (e: SecurityException) { note("discover ${e.message}") }
            } else {
                fail(if (status == 133) "соединение не вышло (133)" else "связь оборвалась, код $status")
            }
        }
        @SuppressLint("MissingPermission")
        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            if (g !== gatt) return
            note("mtu $mtu status=$status")
            this@PipHub.mtu = if (status == BluetoothGatt.GATT_SUCCESS && mtu > 23) mtu else 23
            gattQ.done()
        }
        override fun onPhyUpdate(g: BluetoothGatt, txPhy: Int, rxPhy: Int, status: Int) {
            if (g !== gatt) return
            note("phy tx=$txPhy rx=$rxPhy status=$status")
            gattQ.done()
        }
        @SuppressLint("MissingPermission")
        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (g !== gatt) return
            note("services status=$status")
            val ids = g.services.joinToString(" ") { it.uuid.toString() }
            note("службы: $ids")
            val svc = g.getService(NUS)
            when (uartStep(svc != null, refreshed)) {
                UartStep.Refresh -> {
                    refreshed = true
                    note("UART нет, сбрасываю кэш служб и читаю снова")
                    refreshGatt(g)
                    Handler(Looper.getMainLooper()).postDelayed({
                        if (g === gatt) try { g.discoverServices() } catch (e: SecurityException) { note("discover ${e.message}") }
                    }, 700)
                    return
                }
                UartStep.Stop -> {
                    prefs.edit().remove("mac").apply()
                note("адрес забыт: это не Пип")
                fail("нет службы UART. Найдены: ${ids.ifBlank { "ничего" }}")
                    return
                }
                UartStep.Ready -> {}
            }
            if (g.device.bondState == BluetoothDevice.BOND_NONE) {
                note("прошу сопряжение")
                try { g.device.createBond() } catch (e: SecurityException) { note("bond ${e.message}") }
            }
            rx = svc.getCharacteristic(RX)
            val tx = svc.getCharacteristic(TX)
            audRx = g.getService(AUD)?.getCharacteristic(AUD_RX)
            if (rx == null || tx == null) { fail("нет RX/TX"); return }
            beginSetup(g)
        }
        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            if (g !== gatt) return
            val who = d.characteristic?.uuid?.toString() ?: "?"
            note("cccd $who status=$status")
            if (status == 5 || status == 15) {
                note("cccd $who: нет прав status=$status, жду сопряжение")
                gattQ.done()
                return
            }
            if (status != BluetoothGatt.GATT_SUCCESS) {
                note("cccd $who отклонён status=$status")
                gattQ.done()
                return
            }
            gattQ.done()
            if (!ready && d.characteristic?.uuid == TX) {
                ready = true
                setPhase(Phase.Connected)
                enqueue("P1 {\"op\":\"get_state\"}\n")
                pushWeather(prefs.getString("city", null) ?: "Москва")
                while (lines.isNotEmpty()) enqueue(lines.removeFirst())
            }
        }
        override fun onCharacteristicWrite(g: BluetoothGatt, ch: BluetoothGattCharacteristic, status: Int) {
            writing = false
            if (status != BluetoothGatt.GATT_SUCCESS) note("write ${ch.uuid} status=$status")
            gattQ.done()
            pump()
        }
        override fun onCharacteristicChanged(g: BluetoothGatt, ch: BluetoothGattCharacteristic, value: ByteArray) {
            if (ch.uuid == AUD_TX) onAudio?.invoke(value) else take(value)
        }
        @Deprecated("API 33")
        override fun onCharacteristicChanged(g: BluetoothGatt, ch: BluetoothGattCharacteristic) {
            @Suppress("DEPRECATION") val v = ch.value ?: return
            if (ch.uuid == AUD_TX) onAudio?.invoke(v) else take(v)
        }
    }

    private fun take(value: ByteArray) {
        buf.append(value.toString(Charsets.UTF_8))
        while (true) {
            val nl = buf.indexOf("\n")
            if (nl < 0) break
            val line = buf.substring(0, nl).trim()
            buf.delete(0, nl + 1)
            if (line.isNotEmpty()) { onTalkLine?.invoke(line); ingest(line) }
        }
    }

    @SuppressLint("MissingPermission")
    private fun enqueue(text: String) {
        val g = gatt ?: return
        val ch = rx ?: return
        val payload = text.toByteArray()
        val chunk = (mtu - 3).coerceAtLeast(20)
        var at = 0
        while (at < payload.size) {
            val n = minOf(chunk, payload.size - at)
            out.add(payload.copyOfRange(at, at + n))
            at += n
        }
        ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        pump()
    }

    @SuppressLint("MissingPermission")
    private fun pump() {
        if (writing || gattQ.busy) return
        val g = gatt ?: return
        val ch = rx ?: return
        val next = out.pollFirst() ?: return
        writing = true
        gattQ.add("uart") {
            ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
            ch.value = next
            try { g.writeCharacteristic(ch) } catch (e: SecurityException) { note("write ${e.message}"); false }
        }
    }

    private fun optimistic(line: String) {
        if (!line.contains("\"op\":\"set\"")) return
        fun n(k: String) = Protocol.intField(line, k)
        state = state.copy(
            bright = n("bright") ?: state.bright,
            power = n("power") ?: state.power,
            vol = n("vol") ?: state.vol,
            mute = n("mute")?.let { it != 0 } ?: if (n("vol") != null) false else state.mute,
            theme = n("theme") ?: state.theme,
            menu = n("menu") ?: state.menu,
            privacy = n("privacy") ?: state.privacy,
            eco = n("eco")?.let { it != 0 } ?: state.eco,
            chime = n("chime")?.let { it != 0 } ?: state.chime,
            click = n("click")?.let { it != 0 } ?: state.click,
            pttSound = n("pttsnd")?.let { it != 0 } ?: state.pttSound,
        )
        heard(state)
    }

    private fun ingest(line: String) {
        if (!line.contains("\"t\":\"state\"")) {
            if (line.contains("\"kind\":\"mood\"")) {
                val m = Protocol.strField(line, "mood")
                if (m != null) state = state.copy(mood = m)
            } else if (line.contains("\"kind\":\"bat\"")) {
                state = state.copy(bat = Protocol.intField(line, "bat") ?: state.bat, chg = Protocol.intField(line, "chg") == 1)
            } else if (line.contains("\"kind\":\"levels\"")) {
                /* событие с Пипа главнее локального ползунка: иначе старое значение затирает новое */
                state = state.copy(
                    vol = Protocol.intField(line, "vol") ?: state.vol,
                    /* bri в событии — яркость панели после автозатемнения, не сохранённая настройка */
                    mute = Protocol.intField(line, "mute")?.let { it != 0 } ?: state.mute,
                )
            }
            heard(state)
            return
        }
        state = Protocol.parseState(line)
        heard(state)
    }

    private fun setPhase(p: Phase) { phase = p; phaseHeard(p) }

    fun note(s: String) {
        log = (log + "\n" + s).lines().takeLast(24).joinToString("\n")
        phaseHeard(phase)
    }

    @SuppressLint("MissingPermission")
    private fun stopScan(adapter: BluetoothAdapter) {
        val cb = scanCb ?: return
        try { adapter.bluetoothLeScanner?.stopScan(cb) } catch (_: Exception) {}
        scanCb = null
    }

    @SuppressLint("MissingPermission")
    private fun closeGatt() {
        gattQ.clear()
        setup = false
        try { gatt?.close() } catch (_: Exception) {}
        gatt = null
        rx = null
        ready = false
        writing = false
        out.clear()
    }

    private fun canUse(): Boolean {
        if (Build.VERSION.SDK_INT < 31) {
            val fine = app.checkSelfPermission(android.Manifest.permission.ACCESS_FINE_LOCATION)
            return fine == android.content.pm.PackageManager.PERMISSION_GRANTED
        }
        val scan = app.checkSelfPermission(android.Manifest.permission.BLUETOOTH_SCAN)
        val conn = app.checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT)
        return scan == android.content.pm.PackageManager.PERMISSION_GRANTED &&
            conn == android.content.pm.PackageManager.PERMISSION_GRANTED
    }

    private fun locationOn(): Boolean {
        val lm = app.getSystemService(LocationManager::class.java) ?: return true
        return try {
            if (Build.VERSION.SDK_INT >= 28) lm.isLocationEnabled
            else lm.isProviderEnabled(LocationManager.GPS_PROVIDER) || lm.isProviderEnabled(LocationManager.NETWORK_PROVIDER)
        } catch (_: Exception) { true }
    }

    private fun ensureBond() {
        if (bondReg) return
        bondReg = true
        val f = IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED)
        if (Build.VERSION.SDK_INT >= 33) app.registerReceiver(bondRx, f, Context.RECEIVER_NOT_EXPORTED)
        else app.registerReceiver(bondRx, f)
    }

    private fun ensureNl(s: String) = if (s.endsWith("\n")) s else "$s\n"

    private fun refreshGatt(g: BluetoothGatt) {
        try {
            val m = g.javaClass.getMethod("refresh")
            note("refresh ${m.invoke(g)}")
        } catch (e: Exception) { note("refresh ${e.message}") }
    }
}
