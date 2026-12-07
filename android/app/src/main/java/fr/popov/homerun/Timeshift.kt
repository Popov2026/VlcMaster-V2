package fr.popov.homerun

import android.content.Context
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.OutputStream
import java.io.RandomAccessFile
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread

/**
 * Pause en différé (option de ⚙ Paramètres, désactivée par défaut).                (↔ src/timeshift.h)
 *
 * Avec l'option, l'image principale ne lit plus le tuner directement mais
 * http://127.0.0.1:<port>/live/<clé>/<n>, servi ici.  Pour chaque connexion de libVLC :
 *   - un thread lit le flux du tuner sans s'arrêter et l'écrit dans des segments de 32 Mo
 *     (dossier cache de l'appli, sous-dossier timeshift) ;
 *   - le thread de la connexion renvoie ces segments à libVLC à son rythme et efface chaque segment lu.
 * En pause, libVLC ne lit plus : le tuner continue d'être mis de côté et, à la reprise, l'émission
 * repart là où elle s'était arrêtée.  Une seule session à la fois (un seul tuner) : une nouvelle
 * connexion arrête la précédente.  Disque : seulement ce qui n'a pas été regardé ; l'espace libre est
 * vérifié (au-delà, les données sont jetées).  Segments effacés au fur et à mesure, au retour au direct,
 * au changement de chaîne, quand l'appli passe en arrière-plan (lecteur arrêté) et au démarrage suivant.
 *
 * Un seul tuner : si la chaîne regardée est en cours d'enregistrement, le serveur lit le fichier de
 * l'enregistrement qui grossit (départ ≈ 0,5 s avant la fin) au lieu d'ouvrir un second tuner ;
 * la pause garde alors le différé même sans l'option.  À la fin de l'enregistrement, le tuner prend
 * le relais dans les segments (copie lancée dès la fin, pas de trou si l'on regarde en différé).
 */
object Timeshift {
    const val MAX_DELAY_MS = 30 * 60 * 1000L
    private const val SEG = 32L * 1024 * 1024
    private const val BUF = 256 * 1024
    private const val MAX_BYTES = 8L * 1024 * 1024 * 1024
    private const val KEEP_FREE = 300L * 1024 * 1024           // espace laissé libre sur le stockage

    @Volatile private var server: ServerSocket? = null
    private var port = 0
    private val key = (System.nanoTime() xor 0x5DEECE66DL).toInt().toUInt().toString(16)
    private val gen = AtomicInteger(0)
    private val sessN = AtomicInteger(0)
    @Volatile private var url = ""
    private lateinit var dir: File
    @Volatile private var current: Sess? = null
    @Volatile private var rec: RecSource? = null

    /** Enregistrement en cours de la chaîne regardée : fichier qui grossit, vivant jusqu'à sa fin. */
    interface RecSource {
        val file: File
        val alive: Boolean
    }

    private class Sess(val url: String, val base: File, val rec: RecSource?) {
        @Volatile var stop = false
        @Volatile var recNoWait = false
        @Volatile var conn: java.net.HttpURLConnection? = null
        @Volatile var wseg = 0
        @Volatile var wdone = false
        @Volatile var written = 0L
        @Volatile var sent = 0L
        val lock = Object()
        fun seg(i: Int) = File(base.parentFile, "${base.name}-$i.ts")
        fun signal() = synchronized(lock) { lock.notifyAll() }
        fun await(ms: Long) = synchronized(lock) { lock.wait(ms) }
        fun halt() { stop = true; runCatching { conn?.disconnect() }; signal() }
    }

    /** Démarre le petit serveur local (une fois) ; efface les segments d'une session précédente. */
    @Synchronized
    private fun start(ctx: Context): Boolean = start(File(ctx.cacheDir, "timeshift"))

    @Synchronized
    internal fun start(d: File): Boolean {
        if (server != null) return true
        dir = d
        dir.mkdirs()
        dir.listFiles()?.forEach { it.delete() }
        val s = runCatching { ServerSocket(0, 8, InetAddress.getByName("127.0.0.1")) }.getOrNull() ?: return false
        port = s.localPort
        server = s
        thread(name = "ts-accept", isDaemon = true) {
            while (!s.isClosed) {
                val c = runCatching { s.accept() }.getOrNull() ?: break
                thread(name = "ts-conn", isDaemon = true) { runCatching { serve(c) }; runCatching { c.close() } }
            }
        }
        return true
    }

    /** Adresse à donner au lecteur pour la chaîne (nouvelle connexion = direct) ; r = son enregistrement en cours. */
    fun playUrl(ctx: Context, chUrl: String, r: RecSource? = null): String? = if (start(ctx)) playUrl(chUrl, r) else null

    internal fun playUrl(chUrl: String, r: RecSource? = null): String {
        url = chUrl
        rec = r
        return "http://127.0.0.1:$port/live/$key/${gen.incrementAndGet()}"
    }

    /** Fermeture : session arrêtée, segments effacés. */
    fun stop() {
        current?.halt()
        current = null
    }

    private fun serve(c: Socket) {
        val inp = c.getInputStream()
        val req = StringBuilder()
        while (req.length < 2048 && !req.endsWith("\r\n\r\n")) { val b = inp.read(); if (b < 0) break; req.append(b.toChar()) }
        val m = Regex("^GET /live/([0-9a-f]+)/(\\d+)").find(req)
        val out = c.getOutputStream()
        if (m == null || m.groupValues[1] != key || m.groupValues[2].toInt() != gen.get() || url.isEmpty()) {
            out.write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n".toByteArray()); out.flush()
            return
        }
        current?.halt()                                    // un seul tuner : la session précédente s'arrête
        dir.mkdirs()                                       // dossier cache vidé par Android entre-temps
        val s = Sess(url, File(dir, "${sessN.incrementAndGet()}"), rec)
        current = s
        val wt = thread(name = "ts-writer", isDaemon = true) { writer(s) }
        var rseg = 0
        var rf: FileInputStream? = null
        val buf = ByteArray(BUF)
        try {
            var ok = false
            val r = s.rec
            if (r != null) {
                // un seul tuner : d'abord le fichier de l'enregistrement en cours
                val k = fromRec(s, r, out, buf)
                if (k == 0) return
                if (k == 2) { s.recNoWait = true; s.signal() } else ok = true
            }
            if (!ok) {
                // Attend les premières données du tuner : sans elles (aucun tuner libre…), erreur 503.
                for (i in 0 until 200) {
                    if (s.written > 0) { ok = true; break }
                    if (s.wdone) break
                    s.await(100)
                }
                out.write((if (ok) HDR else "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n").toByteArray())
                out.flush()
            }
            while (ok && !s.stop) {
                if (rf == null) {
                    val f = s.seg(rseg)
                    if (!f.exists()) { if (s.wdone) break; s.await(200); continue }
                    rf = FileInputStream(f)
                }
                val n = rf.read(buf)
                if (n > 0) { send(out, buf, n) ?: break; s.sent += n; continue }
                val complete = rseg < s.wseg
                if (complete || s.wdone) {
                    // le writer a fini ce segment : une dernière lecture récupère ce qui est arrivé entre-temps
                    val n2 = rf.read(buf)
                    if (n2 > 0) { send(out, buf, n2) ?: break; s.sent += n2; continue }
                    if (!complete) break                      // flux du tuner terminé
                    rf.close(); rf = null
                    s.seg(rseg).delete()
                    rseg++
                    continue
                }
                s.await(300)
            }
        } finally {
            // fin (zapping, arrêt, arrière-plan) : arrête la copie du tuner, efface les segments restants
            s.halt()
            runCatching { wt.join(20000) }
            runCatching { rf?.close() }
            for (i in rseg..s.wseg) s.seg(i).delete()
            if (current === s) current = null
        }
    }

    private const val HDR = "HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n"

    /**
     * Lit l'enregistrement en cours à partir d'≈ 0,5 s avant sa fin, sur un début de paquet TS, et le suit
     * tant qu'il grossit.  1 = enregistrement terminé (le tuner prend la suite), 2 = pas de données
     * (en-tête pas encore envoyé), 0 = connexion à fermer.
     */
    private fun fromRec(s: Sess, r: RecSource, out: OutputStream, buf: ByteArray): Int {
        var size = 0L
        for (i in 0 until 200) {                                  // fichier et premières données : 20 s au plus
            size = r.file.length()
            if (size >= 188 * 64 || !r.alive || s.stop) break
            Thread.sleep(100)
        }
        if (s.stop) return 0
        if (size < 188 * 64) return 2
        val f = runCatching { RandomAccessFile(r.file, "r") }.getOrNull() ?: return 2
        f.use {
            var start = (size - 188L * 4096).coerceAtLeast(0)
            start -= start % 188
            f.seek(start)
            var got = 0
            while (got < 188 * 3) { val n = f.read(buf, got, 188 * 3 - got); if (n <= 0) break; got += n }
            if (got == 188 * 3) {
                var k = 0
                while (k < 188 && !(buf[k] == 0x47.toByte() && buf[k + 188] == 0x47.toByte() && buf[k + 376] == 0x47.toByte())) k++
                if (k < 188) start += k
            }
            f.seek(start)
            if (send(out, HDR.toByteArray(), HDR.length) == null) return 0
            while (!s.stop) {
                val n = f.read(buf)
                if (n > 0) { send(out, buf, n) ?: return 0; continue }
                if (r.alive) { Thread.sleep(40); continue }
                val n2 = f.read(buf)                              // dernières données écrites avant la fin
                if (n2 > 0) { send(out, buf, n2) ?: return 0; continue }
                return 1
            }
            return 0
        }
    }

    private fun send(o: OutputStream, b: ByteArray, n: Int): Unit? = runCatching { o.write(b, 0, n); o.flush() }.getOrNull()

    /** Lit le flux du tuner et l'écrit dans les segments ; jette les données si le disque est trop plein. */
    private fun writer(s: Sess) {
        var f: FileOutputStream? = null
        var segBytes = 0L
        val limit = minOf(MAX_BYTES, (dir.usableSpace - KEEP_FREE).coerceAtLeast(0))
        try {
            // un seul tuner : le tuner n'est ouvert qu'à la fin de l'enregistrement lu
            while (!s.stop && !s.recNoWait && s.rec?.alive == true) s.await(200)
            if (s.stop) return
            val c = Net.open(s.url, timeout = 15000)
            s.conn = c
            if (c.responseCode != 200) return
            c.inputStream.use { inp ->
                val buf = ByteArray(BUF)
                while (!s.stop) {
                    val n = inp.read(buf)
                    if (n <= 0) break
                    if (s.written - s.sent > limit) continue          // garde-fou disque : on jette
                    if (f == null) { f = FileOutputStream(s.seg(s.wseg)); segBytes = 0 }
                    f!!.write(buf, 0, n)
                    segBytes += n
                    s.written += n
                    if (segBytes >= SEG) { f!!.close(); f = null; s.wseg++ }
                    s.signal()
                }
            }
        } catch (_: Exception) {
        } finally {
            runCatching { f?.close() }
            runCatching { s.conn?.disconnect() }
            s.wdone = true
            s.signal()
        }
    }

    /** « 05:12 » ou « 1:02:03 ». */
    fun fmt(ms: Long): String {
        val t = ms / 1000
        return if (t >= 3600) "%d:%02d:%02d".format(t / 3600, t / 60 % 60, t % 60) else "%02d:%02d".format(t / 60, t % 60)
    }
}
