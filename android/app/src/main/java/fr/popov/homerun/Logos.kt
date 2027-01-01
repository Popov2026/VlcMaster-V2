package fr.popov.homerun

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.os.Handler
import android.os.Looper
import android.util.LruCache
import java.io.File
import java.security.MessageDigest
import java.util.concurrent.Executors

/**
 * Logos des chaînes du guide (ImageURL du service SiliconDust, <icon> d'un guide XMLTV) : téléchargés à la
 * demande pour les lignes affichées, gardés 30 jours dans le cache de l'appli.            (↔ src/logos.h)
 * Les miniatures des émissions (mini) suivent le même chemin, gardées 3 jours.
 */
object Logos {
    private const val MAX = 1024 * 1024
    private const val KEEP = 30L * 86400_000
    private const val KEEP_MINI = 3L * 86400_000
    private val purged = java.util.concurrent.atomic.AtomicBoolean()
    private val mem = object : LruCache<String, Bitmap>(8 * 1024 * 1024) { override fun sizeOf(k: String, v: Bitmap) = v.byteCount }
    private val busy = HashSet<String>()                  // en cours, ou en échec jusqu'à la fermeture de l'appli
    private val pool = Executors.newFixedThreadPool(3) { Thread(it, "logos").apply { isDaemon = true; priority = Thread.MIN_PRIORITY } }
    private val ui = Handler(Looper.getMainLooper())

    /** Logo déjà prêt, sinon null : il est demandé, et [ready] est appelé sur le thread principal quand il arrive. */
    fun get(ctx: Context, url: String, mini: Boolean = false, ready: () -> Unit): Bitmap? {
        if (!url.startsWith("https://", true) && !url.startsWith("http://", true)) return null
        mem.get(url)?.let { return it }
        synchronized(busy) { if (!busy.add(url)) return null }
        val dir = File(ctx.applicationContext.cacheDir, if (mini) "miniatures" else "logos")
        val keep = if (mini) KEEP_MINI else KEEP
        pool.execute {
            // miniatures périmées : effacées, une fois par lancement (il en passe des centaines par jour)
            if (mini && purged.compareAndSet(false, true))
                dir.listFiles()?.forEach { if (System.currentTimeMillis() - it.lastModified() >= keep) it.delete() }
            val b = runCatching { load(dir, url, keep) }.getOrNull() ?: return@execute
            mem.put(url, b)
            synchronized(busy) { busy.remove(url) }
            ui.post(ready)
        }
        return null
    }

    private fun load(dir: File, url: String, keep: Long): Bitmap? {
        val f = File(dir, MessageDigest.getInstance("SHA-1").digest(url.toByteArray()).joinToString("") { "%02x".format(it) })
        val old = f.takeIf { it.isFile }
        if (old != null && System.currentTimeMillis() - old.lastModified() < keep) decode(old.readBytes())?.let { return it }
        val data = runCatching {
            val c = Net.open(url)
            try {
                if (c.responseCode !in 200..299) null
                else c.inputStream.use { i ->
                    val o = java.io.ByteArrayOutputStream(); val b = ByteArray(16384)
                    while (true) { val n = i.read(b); if (n < 0) break; o.write(b, 0, n); if (o.size() > MAX) return@use null }
                    o.toByteArray()
                }
            } finally { c.disconnect() }
        }.getOrNull()
        val bmp = data?.let { decode(it) } ?: return old?.let { decode(it.readBytes()) }      // hors ligne : l'ancien
        runCatching { dir.mkdirs(); val t = File(dir, f.name + ".tmp"); t.writeBytes(data); if (!t.renameTo(f)) t.delete() }
        return bmp
    }

    /** Image réduite à la lecture : 200 px suffisent dans la grille. */
    private fun decode(d: ByteArray): Bitmap? {
        val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(d, 0, d.size, o)
        if (o.outWidth <= 0 || o.outHeight <= 0) return null
        var s = 1
        while (maxOf(o.outWidth, o.outHeight) / (s * 2) >= 200) s *= 2
        return BitmapFactory.decodeByteArray(d, 0, d.size, BitmapFactory.Options().apply { inSampleSize = s })?.let { crop(it) }
    }

    /** Sans les marges transparentes, souvent très larges ; null si l'image est entièrement transparente. */
    private fun crop(b: Bitmap): Bitmap? {
        if (!b.hasAlpha()) return b
        val w = b.width; val hh = b.height
        val px = IntArray(w * hh); b.getPixels(px, 0, w, 0, 0, w, hh)
        var x0 = w; var x1 = -1; var y0 = hh; var y1 = -1
        for (y in 0 until hh) for (x in 0 until w) if (px[y * w + x] ushr 24 > 16) {
            if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y
        }
        return if (x1 < 0) null else Bitmap.createBitmap(b, x0, y0, x1 - x0 + 1, y1 - y0 + 1)
    }
}
