package pet.keypip

import android.app.Service
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.ServiceConnection
import android.os.Bundle
import android.os.Handler
import android.os.HandlerThread
import android.os.IBinder
import android.os.Message
import android.os.Messenger
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** Синтез живёт в процессе :tts. Падение native-кода не убивает связь с Пипом. */
class TtsService : Service() {
    private val worker = HandlerThread("pip-tts").also { it.start() }
    private val engine by lazy { PiperEngine(applicationContext) }
    private val incoming = Messenger(Handler(worker.looper) { msg ->
        val reply = msg.replyTo
        val data = msg.data
        val out = Message.obtain()
        val bundle = Bundle()
        try {
            val id = data.getString("voice") ?: "natasha"
            val voice = PiperVoices.all.firstOrNull { it.id == id } ?: PiperVoices.all.first()
            val text = data.getString("text").orEmpty()
            val speed = data.getFloat("speed", 1f)
            val pcm = engine.synth(text, voice, speed)
            val file = File(filesDir, "piper/out.pcm")
            file.parentFile?.mkdirs()
            val buf = ByteBuffer.allocate(pcm.size * 2).order(ByteOrder.LITTLE_ENDIAN)
            pcm.forEach { buf.putShort(it) }
            file.writeBytes(buf.array())
            bundle.putString("path", file.absolutePath)
            bundle.putInt("n", pcm.size)
            bundle.putInt("rate", 16000)
        } catch (t: Throwable) {
            bundle.putString("err", t.message ?: t.javaClass.simpleName)
            CrashReport.note(applicationContext, "tts", t)
        }
        out.data = bundle
        try { reply?.send(out) } catch (_: Throwable) {}
        true
    })

    override fun onBind(intent: Intent?): IBinder = incoming.binder

    override fun onDestroy() {
        worker.quitSafely()
        try { engine.release() } catch (_: Throwable) {}
        super.onDestroy()
    }
}

class TtsClient(private val app: Context) {
    private val replies = HandlerThread("pip-tts-reply").also { it.start() }
    private val lock = Object()
    @Volatile private var remote: Messenger? = null
    @Volatile var lastError: String = ""
        private set

    private val conn = object : ServiceConnection {
        override fun onServiceConnected(name: ComponentName?, binder: IBinder?) {
            remote = Messenger(binder)
            synchronized(lock) { lock.notifyAll() }
        }
        override fun onServiceDisconnected(name: ComponentName?) {
            remote = null
            lastError = "процесс голоса остановился"
            synchronized(lock) { lock.notifyAll() }
        }
        override fun onBindingDied(name: ComponentName?) {
            remote = null
            lastError = "процесс голоса упал"
            try { app.unbindService(this) } catch (_: Throwable) {}
            synchronized(lock) { lock.notifyAll() }
        }
    }

    fun synth(text: String, voice: PipVoice, speed: Float): ShortArray {
        val service = bind()
        val done = CountDownLatch(1)
        var pcm: ShortArray? = null
        var err: String? = null
        val reply = Messenger(Handler(replies.looper) { msg ->
            val data = msg.data
            err = data.getString("err")
            val path = data.getString("path")
            val n = data.getInt("n")
            if (err == null && path != null && n > 0) pcm = readPcm(File(path), n)
            done.countDown()
            true
        })
        val msg = Message.obtain()
        msg.replyTo = reply
        msg.data = Bundle().apply {
            putString("text", text)
            putString("voice", voice.id)
            putFloat("speed", speed)
        }
        try {
            service.send(msg)
        } catch (t: Throwable) {
            remote = null
            throw TalkFail(t.message ?: "процесс голоса недоступен")
        }
        if (!done.await(90, TimeUnit.SECONDS)) throw TalkFail("голос не ответил вовремя")
        if (err != null) {
            lastError = err!!
            throw TalkFail(err!!)
        }
        val out = pcm ?: throw TalkFail("голос вернул пустой звук")
        lastError = ""
        return out
    }

    private fun bind(): Messenger {
        remote?.let { return it }
        val intent = Intent(app, TtsService::class.java)
        if (!app.bindService(intent, conn, Context.BIND_AUTO_CREATE)) throw TalkFail("не удалось запустить голос")
        val until = System.currentTimeMillis() + 8000
        synchronized(lock) {
            while (remote == null && System.currentTimeMillis() < until) lock.wait(200)
        }
        return remote ?: throw TalkFail(lastError.ifBlank { "голос не запустился" })
    }

    private fun readPcm(file: File, n: Int): ShortArray {
        val bytes = file.readBytes()
        val buf = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        val count = minOf(n, bytes.size / 2)
        return ShortArray(count) { buf.short }
    }
}

object VoiceStatus {
    @Volatile var line: String = "Играет: ещё не говорил"
    @Volatile var error: String = ""
}
