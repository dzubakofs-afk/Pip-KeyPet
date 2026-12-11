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
import android.content.Context
import android.os.Build
import java.util.UUID

enum class Phase { Off, NeedPermission, Searching, Connecting, Connected, Lost }

interface PipLink {
    val phase: Phase
    val state: PipState
    fun start()
    fun send(line: String)
    fun useDemo()
    fun forget()
}

private val NUS = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e")
private val RX = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e")
private val TX = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e")
private val CCC = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

class PipHub(private val app: Context) : PipLink {
    override var phase: Phase = Phase.Searching
        private set
    override var state: PipState = PipState()
        private set
    var heard: (PipState) -> Unit = {}
    var phaseHeard: (Phase) -> Unit = {}
    private val prefs = app.getSharedPreferences("pip", Context.MODE_PRIVATE)
    private var demo: FakePip? = null
    private var gatt: BluetoothGatt? = null
    private var rx: BluetoothGattCharacteristic? = null
    private val buf = StringBuilder()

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
        val mgr = app.getSystemService(BluetoothManager::class.java)
        val adapter = mgr?.adapter
        if (adapter == null || !adapter.isEnabled) { setPhase(Phase.Off); return }
        if (!canScan()) { setPhase(Phase.NeedPermission); return }
        val mac = prefs.getString("mac", null)
        if (mac != null) connect(adapter.getRemoteDevice(mac)) else scan(adapter)
    }

    override fun send(line: String) {
        val fake = demo
        if (fake != null) {
            fake.feed(ensureNl(line).trim()).forEach { ingest(it) }
            return
        }
        val ch = rx ?: return
        val g = gatt ?: run { setPhase(Phase.Lost); return }
        val bytes = ensureNl(line).toByteArray()
        val mtu = 20
        var at = 0
        try {
            while (at < bytes.size) {
                val n = minOf(mtu, bytes.size - at)
                ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
                ch.value = bytes.copyOfRange(at, at + n)
                val ok = g.writeCharacteristic(ch)
                if (!ok) { setPhase(Phase.Lost); return }
                at += n
            }
        } catch (_: SecurityException) { setPhase(Phase.NeedPermission) }
    }

    @SuppressLint("MissingPermission")
    private fun scan(adapter: BluetoothAdapter) {
        setPhase(Phase.Searching)
        val scanner = adapter.bluetoothLeScanner ?: run { setPhase(Phase.Off); return }
        scanner.startScan(object : ScanCallback() {
            override fun onScanResult(type: Int, result: ScanResult) {
                val name = result.device.name ?: return
                if (name != "Pip" && name != "Bangle.js") return
                scanner.stopScan(this)
                prefs.edit().putString("mac", result.device.address).apply()
                connect(result.device)
            }
            override fun onScanFailed(errorCode: Int) { setPhase(Phase.Lost) }
        })
    }

    @SuppressLint("MissingPermission")
    private fun connect(device: BluetoothDevice) {
        setPhase(Phase.Connecting)
        gatt = device.connectGatt(app, true, object : BluetoothGattCallback() {
            override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
                if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) g.discoverServices()
                else { setPhase(Phase.Lost); g.close() }
            }
            override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
                val svc = g.getService(NUS) ?: run { setPhase(Phase.Lost); return }
                rx = svc.getCharacteristic(RX)
                val tx = svc.getCharacteristic(TX) ?: run { setPhase(Phase.Lost); return }
                g.setCharacteristicNotification(tx, true)
                val d = tx.getDescriptor(CCC)
                d?.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                if (d != null) g.writeDescriptor(d)
                setPhase(Phase.Connected)
                send("P1 {\"op\":\"get_state\"}")
            }
            override fun onCharacteristicChanged(g: BluetoothGatt, ch: BluetoothGattCharacteristic) {
                val text = ch.value?.toString(Charsets.UTF_8) ?: return
                buf.append(text)
                while (true) {
                    val nl = buf.indexOf("\n")
                    if (nl < 0) break
                    val line = buf.substring(0, nl).trim()
                    buf.delete(0, nl + 1)
                    if (line.isNotEmpty()) ingest(line)
                }
            }
        }, BluetoothDevice.TRANSPORT_LE)
    }

    private fun ingest(line: String) {
        if (!line.contains("\"t\":\"state\"") && !line.contains("\"t\": \"state\"")) {
            if (line.contains("\"kind\":\"mood\"")) {
                val m = Protocol.strField(line, "mood")
                if (m != null) state = state.copy(mood = m)
            } else if (line.contains("\"kind\":\"bat\"")) {
                state = state.copy(bat = Protocol.intField(line, "bat") ?: state.bat, chg = Protocol.intField(line, "chg") == 1)
            }
            heard(state)
            return
        }
        state = Protocol.parseState(line)
        heard(state)
    }

    private fun setPhase(p: Phase) { phase = p; phaseHeard(p) }

    @SuppressLint("MissingPermission")
    private fun closeGatt() { gatt?.close(); gatt = null; rx = null }

    private fun canScan(): Boolean {
        if (Build.VERSION.SDK_INT < 31) return true
        val scan = app.checkSelfPermission(android.Manifest.permission.BLUETOOTH_SCAN)
        val conn = app.checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT)
        return scan == android.content.pm.PackageManager.PERMISSION_GRANTED &&
            conn == android.content.pm.PackageManager.PERMISSION_GRANTED
    }

    private fun ensureNl(s: String) = if (s.endsWith("\n")) s else "$s\n"
}
