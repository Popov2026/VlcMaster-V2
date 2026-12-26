package fr.popov.homerun

import android.net.Uri
import androidx.media3.common.C
import androidx.media3.common.util.UnstableApi
import androidx.media3.datasource.BaseDataSource
import androidx.media3.datasource.DataSource
import androidx.media3.datasource.DataSpec
import java.io.File
import java.io.FileInputStream
import java.io.IOException
import java.io.InputStream
import java.io.InterruptedIOException
import java.net.HttpURLConnection
import kotlin.concurrent.thread

/**
 * Flux « dashstream » des tuners HDHomeRun ATSC 3.0 (firmware 20261223 et suivants).
 *
 * Le tuner envoie sans s'arrêter une archive TAR (« ustar », blocs de 512 octets) : fichier d'initialisation,
 * segment, manifest.mpd (les 12 dernières secondes), et ainsi de suite.  On range chaque fichier dès qu'il est
 * complet ; le lecteur DASH (DashPlayer.kt) les relit par [Source].  Les segments des chaînes chiffrées restent
 * chiffrés : rien n'est déchiffré ici.
 */
class DashStream(private val url: String, private val dir: File, private val log: (String) -> Unit = {}) {

    private class Entry(val mem: ByteArray?, val file: File?, val at: Long)

    private val lock = Object()
    private val files = HashMap<String, Entry>()
    private var seq = 0
    @Volatile private var stop = false
    @Volatile private var conn: HttpURLConnection? = null

    /** Nom du dernier manifeste reçu ("" = aucun) ; fin du flux ; sa cause (null = fin sans erreur). */
    @Volatile var manifest = ""; private set
    @Volatile var ended = false; private set
    @Volatile var error: String? = null; private set
    /** Code HTTP du tuner (503 = tous les tuners occupés). */
    @Volatile var code = 0; private set

    fun start() {
        thread(name = "dash-rx", isDaemon = true) {
            try {
                dir.mkdirs()
                val c = Net.open(url, timeout = 15000)
                conn = c
                c.setRequestProperty("Connection", "close")
                code = c.responseCode
                if (code !in 200..299) throw IOException("HTTP $code " + (c.getHeaderField("X-HDHomeRun-Error") ?: ""))
                log("dashstream : ${c.contentType}")
                c.inputStream.use { read(it.buffered(256 * 1024)) }
            } catch (e: Exception) {
                if (!stop) { error = e.message ?: e.javaClass.simpleName; log("dashstream : $e") }
            } finally {
                conn?.disconnect()
                synchronized(lock) { ended = true; lock.notifyAll() }
                if (stop) clean()
            }
        }
    }

    fun close() {
        stop = true
        val c = conn
        if (c != null) thread(isDaemon = true) { runCatching { c.disconnect() } }     // jamais de réseau sur le thread principal
        synchronized(lock) { lock.notifyAll() }
        if (ended) clean()
    }

    private fun clean() = synchronized(lock) { files.values.forEach { it.file?.delete() }; files.clear(); dir.delete(); Unit }

    /** Lit l'archive jusqu'à la fin du flux. */
    internal fun read(i: InputStream) {
        val h = ByteArray(BLOCK)
        var lost = false
        while (!stop) {
            if (!full(i, h, BLOCK)) return
            val f = header(h)
            if (f == null) {                                       // bloc vide, ou décalage : on cherche l'en-tête suivant
                if (!lost && h.any { it != 0.toByte() }) { lost = true; log("dashstream : en-tête TAR attendu, resynchronisation") }
                continue
            }
            lost = false
            val pad = ((BLOCK - f.size % BLOCK) % BLOCK).toInt()
            if (!f.regular) { if (!skip(i, f.size + pad)) return; continue }
            val e = store(i, f.size) ?: return
            if (pad > 0 && !full(i, h, pad)) return
            add(f.name, e)
        }
    }

    private fun store(i: InputStream, size: Long): Entry? {
        if (size > MAX_FILE) throw IOException("fichier de $size octets")
        if (size <= SMALL) {
            val b = ByteArray(size.toInt())
            return if (full(i, b, b.size)) Entry(b, null, now()) else null
        }
        val f = File(dir, "s${seq++}")
        val buf = ByteArray(64 * 1024)
        var left = size
        f.outputStream().use { o ->
            while (left > 0) {
                val n = i.read(buf, 0, minOf(buf.size.toLong(), left).toInt())
                if (n < 0 || stop) break
                o.write(buf, 0, n)
                left -= n
            }
        }
        if (left > 0) { f.delete(); return null }
        return Entry(null, f, now())
    }

    /**
     * Le fichier d'initialisation est renvoyé avant chaque segment : il reste donc toujours récent.  Un segment
     * n'est plus dans le manifeste après 12 s ; on le garde [KEEP_MS] pour un lecteur resté sur l'ancien manifeste.
     */
    private fun add(name: String, e: Entry) {
        synchronized(lock) {
            files.put(name, e)?.file?.delete()
            if (name.endsWith(".mpd", true)) manifest = name
            val old = now() - KEEP_MS
            val it = files.values.iterator()
            while (it.hasNext()) { val x = it.next(); if (x.at < old) { x.file?.delete(); it.remove() } }
            lock.notifyAll()
        }
    }

    /** Attend le premier manifeste ; "" si le flux s'arrête avant ou après [ms]. */
    fun waitManifest(ms: Long): String {
        val end = now() + ms
        synchronized(lock) {
            while (manifest.isEmpty() && !ended && !stop) {
                val d = end - now()
                if (d <= 0) break
                lock.wait(d)
            }
        }
        return manifest
    }

    fun text(name: String): String = synchronized(lock) { files[name]?.let { e -> (e.mem ?: e.file!!.readBytes()).toString(Charsets.UTF_8) } ?: "" }

    /** Ouvre un fichier reçu ; l'attend un peu s'il n'est pas encore arrivé (horloges différentes). */
    internal fun open(path: String): Pair<InputStream, Long> {
        val end = now() + 4000
        synchronized(lock) {
            while (true) {
                val e = files[path] ?: path.substringAfterLast('/').let { b -> files.entries.firstOrNull { it.key.substringAfterLast('/') == b }?.value }
                if (e != null) {
                    if (path.endsWith(".mpd", true)) {
                        val b = patch((e.mem ?: e.file!!.readBytes()).toString(Charsets.UTF_8)).toByteArray()
                        return b.inputStream() to b.size.toLong()
                    }
                    return if (e.mem != null) e.mem.inputStream() to e.mem.size.toLong() else FileInputStream(e.file!!) to e.file.length()
                }
                val d = end - now()
                if (ended || stop || d <= 0) throw IOException("absent du flux : $path")
                try { lock.wait(d) } catch (_: InterruptedException) { throw InterruptedIOException() }
            }
        }
    }

    class F(val name: String, val size: Long, val regular: Boolean)

    companion object {
        const val BLOCK = 512
        private const val SMALL = 128 * 1024L
        private const val MAX_FILE = 256L * 1024 * 1024
        private const val KEEP_MS = 30_000L
        private fun now() = System.nanoTime() / 1_000_000

        private fun full(i: InputStream, b: ByteArray, n: Int): Boolean {
            var o = 0
            while (o < n) { val r = i.read(b, o, n - o); if (r < 0) return false; o += r }
            return true
        }

        private fun skip(i: InputStream, n: Long): Boolean {
            val b = ByteArray(8192)
            var left = n
            while (left > 0) { val r = i.read(b, 0, minOf(b.size.toLong(), left).toInt()); if (r < 0) return false; left -= r }
            return true
        }

        private fun str(b: ByteArray, o: Int, n: Int): String {
            var e = o
            while (e < o + n && b[e] != 0.toByte()) e++
            return String(b, o, e - o, Charsets.UTF_8)
        }

        /** En-tête TAR ; null s'il n'en est pas un (magie « ustar » et somme de contrôle vérifiées). */
        fun header(b: ByteArray): F? {
            if (str(b, 257, 5) != "ustar") return null
            val sum = str(b, 148, 8).trim().toIntOrNull(8) ?: return null
            var s = 0
            for (k in 0 until BLOCK) s += if (k in 148..155) 32 else b[k].toInt() and 0xFF
            if (s != sum) return null
            val size = str(b, 124, 12).trim().ifEmpty { "0" }.toLongOrNull(8) ?: return null
            val pre = str(b, 345, 155)
            val name = (if (pre.isEmpty()) "" else "$pre/") + str(b, 0, 100)
            val t = b[156].toInt()
            return F(clean(name), size, (t == 0 || t == '0'.code) && name.isNotEmpty())
        }

        private fun clean(n: String) = n.removePrefix("./").trimStart('/')

        private val mpdTag = Regex("<(?:\\w+:)?MPD\\b[^>]*>")

        /** Manifeste « dynamic » sans période de mise à jour : le lecteur ne le relirait jamais. */
        fun patch(mpd: String): String {
            val m = mpdTag.find(mpd) ?: return mpd
            val t = m.value
            if ("\"dynamic\"" !in t || "minimumUpdatePeriod" in t) return mpd
            return mpd.replaceRange(m.range, t.dropLast(1) + " minimumUpdatePeriod=\"PT1S\">")
        }

        fun encrypted(mpd: String) = "ContentProtection" in mpd

        private val grp = Regex("group(\\d+)_profile(\\d+)", RegexOption.IGNORE_CASE)

        /** « file://atsc_group2_profile2.lic » → « group2_profile2 » : une même licence a plusieurs noms selon les appareils. */
        fun group(s: String): String? = grp.findAll(s).lastOrNull()?.value?.lowercase()
    }

    /** Donne au lecteur les fichiers reçus : hdhrdash://live/<nom>. */
    @androidx.annotation.OptIn(UnstableApi::class)
    class Source(private val st: DashStream) : BaseDataSource(true) {
        private var i: InputStream? = null
        private var left = 0L
        private var uri: Uri? = null
        private var on = false

        override fun open(d: DataSpec): Long {
            uri = d.uri
            transferInitializing(d)
            val (s, size) = st.open(d.uri.path.orEmpty().trimStart('/'))
            i = s
            var k = d.position
            while (k > 0) { val r = s.skip(k); if (r <= 0) throw IOException("position ${d.position} hors du fichier"); k -= r }
            left = if (d.length != C.LENGTH_UNSET.toLong()) d.length else size - d.position
            on = true
            transferStarted(d)
            return left
        }

        override fun read(b: ByteArray, o: Int, n: Int): Int {
            if (n == 0) return 0
            if (left <= 0) return C.RESULT_END_OF_INPUT
            val r = i!!.read(b, o, minOf(n.toLong(), left).toInt())
            if (r < 0) return C.RESULT_END_OF_INPUT
            left -= r
            bytesTransferred(r)
            return r
        }

        override fun getUri() = uri
        override fun close() {
            uri = null
            try { i?.close() } finally { i = null; if (on) { on = false; transferEnded() } }
        }

        class Factory(private val st: DashStream) : DataSource.Factory { override fun createDataSource() = Source(st) }
    }
}
