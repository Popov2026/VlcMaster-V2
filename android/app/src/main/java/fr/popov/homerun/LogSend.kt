package fr.popov.homerun

import android.content.ClipData
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import androidx.core.content.FileProvider
import java.io.File
import java.io.RandomAccessFile
import java.net.Inet4Address
import java.net.InetAddress
import java.net.NetworkInterface
import java.net.ServerSocket
import java.net.Socket

/**
 * « Envoyer au développeur » : la fin des journaux AC-4 réunie dans un fichier, joint à un e-mail tout prêt.
 * Sans messagerie (boîtier TV), le fichier est servi sur le réseau local le temps d'une fenêtre (LogServer) :
 * on l'y prend avec un téléphone ou un PC.  Rien ne part sans l'utilisateur.          (↔ src/update.h)
 */
object LogSend {
    const val MAIL = "contact.popovradio@gmail.com"
    const val FILE = "HomeRunPlayer-log.txt"
    /** Fin gardée de chaque journal. */
    private const val TAIL = 2 shl 20

    fun version(ctx: Context) = runCatching { ctx.packageManager.getPackageInfo(ctx.packageName, 0).versionName }.getOrNull() ?: "?"

    /** Appareil et version, en tête du fichier et dans le message. */
    fun about(ctx: Context) = "HomeRun Player ${version(ctx)} — ${Build.MANUFACTURER} ${Build.MODEL} (${Build.HARDWARE}), " +
        "Android ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})"

    fun subject(ctx: Context) = "HomeRun Player ${version(ctx)} — AC-4 log — ${Build.MODEL}"

    /** Réunit la fin de chaque journal dans [out] ; false s'il n'y en a aucun. */
    fun build(out: File, head: String, logs: List<File>, tail: Int = TAIL): Boolean {
        val l = logs.filter { it.isFile && it.length() > 0 }
        if (l.isEmpty()) return false
        out.parentFile?.mkdirs()
        out.outputStream().buffered().use { o ->
            o.write("$head\n$MAIL\n".toByteArray())
            for (f in l) RandomAccessFile(f, "r").use { r ->
                val len = r.length(); val n = minOf(len, tail.toLong()).toInt()
                val b = ByteArray(n); r.seek(len - n); r.readFully(b)
                // coupé : on reprend au début d'une ligne
                val from = if (n < len) b.indexOf('\n'.code.toByte()) + 1 else 0
                o.write("\n##### ${f.name} (${len / 1024} Ko)${if (n < len) " — fin" else ""}\n".toByteArray())
                o.write(b, from, n - from)
            }
        }
        return true
    }

    /**
     * Messageries installées qui acceptent un fichier joint (paquet, nom affiché).  Android TV et certains boîtiers
     * ont une fausse appli qui répond « rien à faire » : elle ne compte pas.
     */
    fun mailApps(ctx: Context): List<Pair<String, String>> = runCatching {
        val pm = ctx.packageManager
        pm.queryIntentActivities(Intent(Intent.ACTION_SENDTO, Uri.parse("mailto:")), 0)
            .map { it.activityInfo.packageName to it.loadLabel(pm).toString() }.distinctBy { it.first }
            .filter { (p, _) -> realMail(p) && Intent(Intent.ACTION_SEND).setType("text/plain").setPackage(p).resolveActivity(pm) != null }
    }.getOrDefault(emptyList())

    /** Écran d'écriture d'e-mail de [pkg] qui accepte aussi un fichier (Gmail en a un autre, pour Chat) ; null : au choix d'Android. */
    private fun composer(ctx: Context, pkg: String): ComponentName? {
        val pm = ctx.packageManager
        fun of(i: Intent) = pm.queryIntentActivities(i.setPackage(pkg), 0).map { ComponentName(it.activityInfo.packageName, it.activityInfo.name) }
        val send = of(Intent(Intent.ACTION_SEND).setType("text/plain"))
        return of(Intent(Intent.ACTION_SENDTO, Uri.parse("mailto:"))).firstOrNull { it in send }
    }

    fun realMail(pkg: String) = !pkg.contains("stub", true) && !pkg.endsWith(".fallback")

    /** E-mail tout prêt, journal joint, pour la messagerie [pkg] (un « selector » mailto: est refusé par Android 15). */
    fun mailIntent(ctx: Context, f: File, pkg: String): Intent {
        val uri = FileProvider.getUriForFile(ctx, ctx.packageName + ".logs", f)
        return Intent(Intent.ACTION_SEND).setType("text/plain")
            .putExtra(Intent.EXTRA_EMAIL, arrayOf(MAIL))
            .putExtra(Intent.EXTRA_SUBJECT, subject(ctx))
            .putExtra(Intent.EXTRA_TEXT, ctx.getString(R.string.log_send_body) + "\n\n\n" + about(ctx) + "\n")
            .putExtra(Intent.EXTRA_STREAM, uri)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            .setPackage(pkg)
            .apply { clipData = ClipData.newRawUri(FILE, uri); composer(ctx, pkg)?.let { component = it } }
    }

    /** Adresse IPv4 de l'appareil sur le réseau local (ni VPN, ni réseau mobile). */
    fun lanAddress(): InetAddress? = runCatching {
        NetworkInterface.getNetworkInterfaces().toList()
            .filter { it.isUp && !it.isLoopback && !it.isPointToPoint && !it.name.startsWith("rmnet") }
            .sortedBy { if (it.name.startsWith("eth") || it.name.startsWith("wlan")) 0 else 1 }
            .flatMap { it.inetAddresses.toList() }
            .firstOrNull { it is Inet4Address && it.isSiteLocalAddress }
    }.getOrNull()
}

/** Petit serveur local du journal : « / » la page, « /HomeRunPlayer-log.txt » le fichier.  Fermé avec la fenêtre. */
class LogServer(private val file: File, private val page: String, addr: InetAddress, port: Int = 8099) {
    private val srv: ServerSocket = runCatching { ServerSocket(port, 8, addr) }.getOrElse { ServerSocket(0, 8, addr) }
    val url = "http://${addr.hostAddress}:${srv.localPort}"

    init {
        Thread({
            while (!srv.isClosed) {
                val s = runCatching { srv.accept() }.getOrNull() ?: continue
                if (srv.isClosed) { runCatching { s.close() }; break }        // arrivée pendant la fermeture : plus rien n'est servi
                Thread({ runCatching { s.use { serve(it) } } }, "journal").apply { isDaemon = true }.start()
            }
        }, "journaux").apply { isDaemon = true }.start()
    }

    private fun serve(s: Socket) {
        s.soTimeout = 10000
        val r = s.getInputStream().bufferedReader(Charsets.ISO_8859_1)
        val req = (r.readLine() ?: return).split(' ')
        while (true) { if ((r.readLine() ?: break).isEmpty()) break }
        val path = req.getOrElse(1) { "/" }.substringBefore('?')
        val o = s.getOutputStream()
        fun head(st: String, type: String, len: Long, more: String = "") =
            o.write("HTTP/1.1 $st\r\nContent-Type: $type; charset=utf-8\r\nContent-Length: $len\r\n${more}Cache-Control: no-store\r\nConnection: close\r\n\r\n".toByteArray())
        when {
            req[0] != "GET" && req[0] != "HEAD" -> head("405 Method Not Allowed", "text/plain", 0)
            path == "/" -> page.toByteArray().let { head("200 OK", "text/html", it.size.toLong()); if (req[0] == "GET") o.write(it) }
            path == "/${LogSend.FILE}" -> {
                head("200 OK", "text/plain", file.length(), "Content-Disposition: attachment; filename=\"${LogSend.FILE}\"\r\n")
                if (req[0] == "GET") file.inputStream().use { it.copyTo(o) }
            }
            else -> head("404 Not Found", "text/plain", 0)
        }
        o.flush()
    }

    fun close() { runCatching { srv.close() } }

    companion object {
        private fun esc(s: String) = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace("\"", "&quot;")
        private fun enc(s: String) = java.net.URLEncoder.encode(s, "UTF-8").replace("+", "%20")

        /** Page à deux étapes : télécharger, puis écrire. */
        fun page(step1: String, step2: String, subject: String, body: String) =
            "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">" +
            "<title>HomeRun Player</title><style>body{font:18px sans-serif;max-width:34em;margin:2em auto;padding:0 1em}" +
            "a{display:block;margin:1em 0;padding:1em;border-radius:.5em;background:#1f5fbf;color:#fff;text-align:center;text-decoration:none;overflow-wrap:anywhere}</style></head>" +
            "<body><h1>HomeRun Player</h1><a href=\"/${LogSend.FILE}\">${esc(step1)}</a>" +
            "<a href=\"${esc("mailto:${LogSend.MAIL}?subject=${enc(subject)}&body=${enc(body)}")}\">${esc(step2)}</a></body></html>"
    }
}
