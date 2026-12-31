package pet.keypip

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/** GigaChat key stays in the Android keystore. The raw key is never written to the log. */
object Secret {
    private const val ALIAS = "pip-gigachat"

    fun save(ctx: Context, plain: String) {
        val prefs = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE)
        if (plain.isBlank()) {
            prefs.edit().remove("gk").remove("gk_at").apply()
            return
        }
        val c = Cipher.getInstance("AES/GCM/NoPadding")
        c.init(Cipher.ENCRYPT_MODE, key())
        val packed = c.iv + c.doFinal(plain.toByteArray(Charsets.UTF_8))
        prefs.edit()
            .putString("gk", Base64.encodeToString(packed, Base64.NO_WRAP))
            .putLong("gk_at", System.currentTimeMillis())
            .apply()
    }

    fun clear(ctx: Context) {
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).edit().remove("gk").remove("gk_at").apply()
    }

    fun savedAt(ctx: Context): Long =
        ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getLong("gk_at", 0L)

    fun load(ctx: Context): String {
        val raw = ctx.getSharedPreferences("pip", Context.MODE_PRIVATE).getString("gk", null) ?: return ""
        return try {
            val packed = Base64.decode(raw, Base64.NO_WRAP)
            val c = Cipher.getInstance("AES/GCM/NoPadding")
            c.init(Cipher.DECRYPT_MODE, key(), GCMParameterSpec(128, packed.copyOfRange(0, 12)))
            String(c.doFinal(packed.copyOfRange(12, packed.size)), Charsets.UTF_8)
        } catch (_: Exception) {
            ""
        }
    }

    fun present(ctx: Context) = load(ctx).isNotBlank()

    private fun key(alias: String = ALIAS): SecretKey {
        val ks = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (ks.getKey(alias, null) as? SecretKey)?.let { return it }
        val gen = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore")
        gen.init(
            KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .build(),
        )
        return gen.generateKey()
    }
}
