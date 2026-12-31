package fr.popov.homerun

import android.content.Context
import android.os.Build
import android.os.SystemClock
import android.util.Log
import org.videolan.libvlc.interfaces.IMedia
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.io.RandomAccessFile
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.net.URL
import java.util.concurrent.atomic.AtomicInteger

/**
 * Son des chaînes ATSC 3.0 (États-Unis) : Dolby AC-4, que libVLC 3 ne décode pas (image sans son).
 *
 * ffmpeg (librempeg, qui contient un décodeur AC-4) est inclus dans l'APK : jniLibs/<abi>/libffmpeg_ac4.so,
 * installé par Android dans nativeLibraryDir (seul endroit d'où une appli peut lancer un programme
 * depuis Android 10).  Compilé par .github/workflows/ffmpeg-ac4-android.yml ; licence AGPL v3+ et
 * source dans assets/ffmpeg-ac4/.
 *
 *  - Détection : quelques secondes après le début de la lecture, image présente mais aucune piste son
 *    d'un codec que VLC sait lire → la chaîne (son URL) est notée comme AC-4.
 *  - Relais (option activée) : ffmpeg lit le flux du tuner, garde l'image et convertit le son en AC-3 ;
 *    un petit serveur HTTP local (127.0.0.1) passe le résultat à libVLC.  Un relais par image (Relay) ;
 *    celui de la seconde image ne démarre que si on lui donne le son.
 *  - Décodeur de l'appareil (certains boîtiers TV) : essayé d'abord s'il existe (Codecs, Ac4Remux), par le
 *    même serveur local et sans ffmpeg ; s'il échoue, ffmpeg prend la suite jusqu'à la fermeture de l'appli.
 *
 *  Journaux (⚙ Paramètres › Journaux AC-4…, dossier files/ de l'appli), bornés à 4 Mo (l'ancien en .old) :
 *   - HomeRunPlayer-ac4.log : ce que fait l'appli (pistes vues, relais, connexions de libVLC, ligne de
 *     commande et pid de ffmpeg, octets relayés, fin et code de sortie, événements de libVLC) ;
 *   - HomeRunPlayer-ffmpeg.log : ffmpeg en mode détaillé, chaque lancement précédé d'un en-tête « === ».
 *  Si la lecture par le relais échoue, l'image affiche l'erreur de ffmpeg (failText).
 *                                                                              (↔ src/ac4.h)
 */
object Ac4 {
    private const val TAG = "HomeRun-AC4"
    private const val KEY_ON = "ac4"
    private const val KEY_CHANNELS = "ac4_channels"

    /** Exécutable ffmpeg inclus dans l'APK (absent d'une compilation locale sans le workflow). */
    fun binary(ctx: Context): File? =
        File(ctx.applicationInfo.nativeLibraryDir, "libffmpeg_ac4.so").takeIf { it.isFile }

    fun enabled(ctx: Context) = Prefs.get(ctx).sp.getBoolean(KEY_ON, false)

    /** Réglage « décodeur de l'appareil » ; [HwPolicy] = ses échecs, et qui l'utilise. */
    fun hwEnabled(ctx: Context) = Prefs.get(ctx).sp.getBoolean("ac4_hw", true)
    fun hwReady(ctx: Context, r: Relay = main) = hw.ready(r.pic) && hwEnabled(ctx) && Codecs.ac4 != null
    fun hwRetry() = hw.reset()
    private val hw = HwPolicy()
    /** Seconde image fermée : vrai si l'image principale, passée à ffmpeg à cause d'elle, peut reprendre le décodeur de l'appareil. */
    fun pipClosed(): Boolean = hw.pipClosed()
    /** Appli quittée : un échec passager du décodeur ne dure pas. */
    fun left() = hw.left()

    /**
     * Option « AC-4 direct » : le son part tel quel à la sortie audio, qui le décode (Media3, DashPlayer.kt) ; image principale
     * seulement.  Une chaîne où cela échoue revient à la conversion jusqu'à la fermeture de l'appli.
     */
    fun directOn(ctx: Context) = Prefs.get(ctx).sp.let { it.getBoolean("ac4_direct", false) &&
        (Codecs.directAc4() || BuildConfig.DEBUG && it.getBoolean("ac4_direct_force", false)) }      // émulateur : aucune sortie AC-4
    private val directBad = java.util.Collections.synchronizedSet(HashSet<String>())
    fun direct(ctx: Context, url: String) = known(ctx, url) && url !in directBad && directOn(ctx)
    fun directFailed(url: String, why: String) { log("AC-4 direct abandonné pour cette chaîne ($why) : conversion par ffmpeg si elle est activée"); directBad += url }
    fun directRetry() = directBad.clear()

    // ---- langues : seule celle qu'on écoute est convertie (chacune coûte autant de processeur)

    private val langs = java.util.concurrent.ConcurrentHashMap<String, List<String>>()
    /** Langues des pistes son de cette chaîne (codes, « eng »), vues par ffmpeg à son dernier passage ; vide si inconnues. */
    fun langs(url: String): List<String> = langs[url].orEmpty()

    /** Les mêmes, dans le journal de ffmpeg : dernier flux ouvert à cette adresse ; vide s'il n'a pas fini de l'analyser. */
    fun parseLangs(log: String, url: String): List<String> {
        val a = log.lastIndexOf("from '$url'")
        val b = if (a < 0) -1 else log.indexOf("Stream mapping", a)
        if (b < 0) return emptyList()
        return log.substring(a, b).lineSequence().filter { "Stream #0:" in it && ": Audio:" in it }
            .map { Regex("""Stream #0:\d+[^:]*\((\w+)\): Audio:""").find(it)?.groupValues?.get(1) ?: "und" }.toList()
    }

    /** Piste à convertir : la langue mémorisée, sinon la première ; -1 = toutes (langue voulue, mais pistes encore inconnues). */
    fun pickTrack(l: List<String>, pref: String): Int = when {
        pref.isEmpty() -> 0
        l.isEmpty() -> -1
        else -> Tracks.langKeys(l).indexOf(pref).coerceAtLeast(0)
    }

    private fun ffReady(ctx: Context) = enabled(ctx) && binary(ctx) != null

    /** Le son AC-4 peut-il être lu (par le décodeur de l'appareil ou par ffmpeg) ? */
    fun ready(ctx: Context, r: Relay = main) = hwReady(ctx, r) || ffReady(ctx)

    fun known(ctx: Context, url: String) = url in Prefs.get(ctx).sp.getStringSet(KEY_CHANNELS, emptySet())!!
    fun anyKnown(ctx: Context) = Prefs.get(ctx).sp.getStringSet(KEY_CHANNELS, emptySet())!!.isNotEmpty()
    fun remember(ctx: Context, url: String) {
        val sp = Prefs.get(ctx).sp
        val s = HashSet(sp.getStringSet(KEY_CHANNELS, emptySet())!!)
        if (s.add(url)) sp.edit().putStringSet(KEY_CHANNELS, s).apply()
    }

    /** Temps de processeur pris par les ffmpeg des relais depuis leur lancement (ms), ou null si aucun ne tourne. */
    fun ffCpuMs(): Long? = listOfNotNull(cpuMs(main.proc), cpuMs(pip.proc)).takeIf { it.isNotEmpty() }?.sum()
    private fun cpuMs(p: Process?): Long? = runCatching {
        val id = pid(p ?: return null) ?: return null
        val f = File("/proc/$id/stat").readText().substringAfterLast(')').trim().split(' ')      // utime, stime : champs 14 et 15
        (f[11].toLong() + f[12].toLong()) * 1000 / android.system.Os.sysconf(android.system.OsConstants._SC_CLK_TCK)
    }.getOrNull()

    /** Licence / source de ffmpeg (assets/ffmpeg-ac4/), ou null. */
    fun notice(ctx: Context, name: String): String? =
        runCatching { ctx.assets.open("ffmpeg-ac4/$name").use { it.readBytes().toString(Charsets.UTF_8) } }.getOrNull()

    // ------------------------------------------------------------------ journaux

    private const val LOG_MAX = 4L * 1024 * 1024
    @Volatile private var appLog: File? = null
    @Volatile private var ffLog: File? = null
    private val logLock = Any()
    private fun stamp(fmt: String) = SimpleDateFormat(fmt, Locale.ROOT).format(Date())

    fun appLogFile(ctx: Context) = File(ctx.filesDir, "HomeRunPlayer-ac4.log")
    fun ffLogFile(ctx: Context) = File(ctx.filesDir, "HomeRunPlayer-ffmpeg.log")

    /** Au démarrage de l'appli : journaux bornés (au-delà de 4 Mo, l'ancien devient .old), en-tête de session. */
    fun initLogs(ctx: Context) {
        if (appLog != null) return
        val a = appLogFile(ctx); val f = ffLogFile(ctx)
        for (x in listOf(a, f)) if (x.length() > LOG_MAX) { val o = File(x.path + ".old"); o.delete(); x.renameTo(o) }
        appLog = a; ffLog = f
        val b = binary(ctx)
        val ver = runCatching { ctx.packageManager.getPackageInfo(ctx.packageName, 0).versionName }.getOrNull() ?: "?"
        log("=== HomeRun Player $ver — option son AC-4 ${if (enabled(ctx)) "ACTIVÉE" else "désactivée"} ; " +
            "Android ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT}), ABI ${Build.SUPPORTED_ABIS.joinToString(",")} ; " +
            "ffmpeg ${if (b != null) "présent" else "ABSENT"} (${File(ctx.applicationInfo.nativeLibraryDir, "libffmpeg_ac4.so")}, " +
            "${b?.length() ?: 0} octets)")
        Thread({ runCatching { log(Codecs.report(ctx.applicationContext)) } }, "codecs").start()
    }

    /** Ajoute une ligne horodatée (à la milliseconde) au journal de l'appli. */
    fun log(msg: String) {
        val f = appLog ?: return
        synchronized(logLock) {
            runCatching { FileOutputStream(f, true).use { it.write("${stamp("yyyy-MM-dd HH:mm:ss.SSS")}  $msg\n".toByteArray()) } }
        }
    }

    /**
     * Erreur utile du journal de ffmpeg, pour l'écran : dans le dernier lancement (après le dernier « === »),
     * la première ligne [error] / [fatal], sinon la dernière ligne non vide ; on ignore les avertissements sans
     * importance (non-existing PPS, Last message repeated), les statistiques et les lignes [info] / [verbose] ;
     * préfixes « [mpegts @ 0x…] » et « [error] » retirés.  "" si rien.
     */
    fun usefulError(text: String): String {
        var best: String? = null; var firstErr: String? = null
        for (raw in text.split('\n', '\r')) {
            val l = raw.trimStart(' ')
            if (l.startsWith("===")) { best = null; firstErr = null; continue }
            if (l.isBlank() || "non-existing PPS" in l || "Last message repeated" in l || l.startsWith("frame=") ||
                l.startsWith("size=") || "[info]" in l || "[verbose]" in l || "[debug]" in l) continue
            if (firstErr == null && ("[error]" in l || "[fatal]" in l)) firstErr = l
            best = l
        }
        var r = firstErr ?: best ?: return ""
        for (pass in 0 until 3) {
            if (!r.startsWith("[")) break
            val e = r.indexOf(']'); if (e < 0) break
            r = r.substring(e + 1).trimStart(' ')
        }
        return r.trimEnd()
    }

    /** Fin du journal de ffmpeg (64 Ko au plus). */
    private fun ffTail(): String {
        val f = ffLog ?: return ""
        return runCatching {
            RandomAccessFile(f, "r").use { r ->
                val n = minOf(r.length(), 65536L); r.seek(r.length() - n)
                val b = ByteArray(n.toInt()); r.readFully(b); String(b, Charsets.UTF_8)
            }
        }.getOrDefault("")
    }

    /** Cause du dernier échec du relais (texte prêt pour l'écran), ou null. */
    fun failText(r: Relay = main): String? = r.lastErr

    // ------------------------------------------------------------------ détection

    private fun fcc(s: String) = s[0].code or (s[1].code shl 8) or (s[2].code shl 16) or (s[3].code shl 24)
    private val audioOk = listOf("mp4a", "a52 ", "eac3", "mpga", "mp3 ", "mp2 ", "lpcm", "araw", "dts ", "opus",
        "vorb", "flac", "alac", "mlp ", "trhd", "s16l", "s16b", "f32l", "ADTS", "LATM", "LOAS").map(::fcc).toSet()

    /** Image présente et aucune piste son lisible par VLC ?  Pistes vues et décision au journal. */
    fun looksLikeAc4(m: IMedia?, name: String = ""): Boolean {
        m ?: return false
        var video = 0; var audio = 0
        val seen = ArrayList<String>()
        for (i in 0 until m.trackCount) {
            val t = m.getTrack(i) ?: continue
            when (t.type) {
                IMedia.Track.Type.Video -> video++
                IMedia.Track.Type.Audio -> if (t.fourcc in audioOk) audio++
            }
            val ty = when (t.type) { IMedia.Track.Type.Audio -> "audio"; IMedia.Track.Type.Video -> "vidéo"
                                     IMedia.Track.Type.Text -> "texte"; else -> "?" }
            seen += "$ty:${fccName(t.fourcc)}" + (t.language?.takeIf { it.isNotEmpty() }?.let { "/$it" } ?: "")
        }
        log("pistes de « $name » : ${if (seen.isEmpty()) "(aucune)" else seen.joinToString(", ")} → " +
            when { video == 0 -> "pas d'image, rien à faire"; audio > 0 -> "son lisible par VLC"
                   else -> "AUCUN son lisible : chaîne notée AC-4" })
        return video > 0 && audio == 0
    }

    fun fccName(v: Int): String = String(CharArray(4) { k ->
        val c = (v ushr (8 * k)) and 0xff
        if (c in 32..126) c.toChar() else '?'
    })

    // ------------------------------------------------------------------ relais

    /** État du relais d'une image : l'image principale et la seconde image ont chacune le leur. */
    class Relay internal constructor(internal val path: String, internal val label: String) {
        internal val pic get() = if (path == "ac4pip") 1 else 0
        internal val gen = AtomicInteger(0)
        @Volatile internal var src: String = ""
        @Volatile internal var track = -1                         // piste son convertie, -1 = toutes
        @Volatile internal var bin: File? = null
        @Volatile internal var hw = false
        @Volatile internal var proc: Process? = null
        @Volatile internal var lastErr: String? = null
        @Volatile internal var ffPos = 0L                         // journal de ffmpeg déjà examiné
        @Volatile internal var whyAt = 0L
        internal val lock = Any()
        internal fun kill() = synchronized(lock) { proc?.destroy(); proc = null }
    }
    val main = Relay("ac4", "")
    val pip = Relay("ac4pip", " de la seconde image")

    @Volatile private var server: ServerSocket? = null

    /** Adresse locale à donner à libVLC si cette chaîne passe par ffmpeg, sinon null (relais arrêté). */
    fun playUrl(ctx: Context, url: String, name: String = "", r: Relay = main): String? {
        initLogs(ctx)
        val b = binary(ctx)
        val hwOk = hwReady(ctx, r)
        if ((!hwOk && !ffReady(ctx)) || !known(ctx, url) || !serverUp()) { stop(r); return null }
        r.bin = b.takeIf { enabled(ctx) }
        r.hw = hwOk
        r.src = url
        r.lastErr = null
        val g = r.gen.incrementAndGet()
        r.kill()
        val u = "http://127.0.0.1:${server!!.localPort}/${r.path}/$g"
        log("relais${r.label} pour « $name » ($url) : génération $g, $u")
        return u
    }

    /** Zapping vers une chaîne normale, arrêt, fermeture. */
    fun stop(r: Relay = main) {
        if (r.proc != null) log("relais${r.label} arrêté (zapping vers une chaîne normale, arrêt ou arrière-plan)")
        r.gen.incrementAndGet()
        r.kill()
    }

    private fun serverUp(): Boolean {
        if (server != null) return true
        return try {
            val s = ServerSocket(0, 4, InetAddress.getByName("127.0.0.1"))
            server = s
            Thread({
                while (true) {
                    val c = try { s.accept() } catch (e: Exception) { break }
                    Thread({ client(c) }, "ac4-client").start()
                }
            }, "ac4-server").apply { isDaemon = true }.start()
            true
        } catch (e: Exception) { Log.w(TAG, "serveur local : $e"); false }
    }

    /** Une connexion de libVLC : « GET /ac4/<gen> » (ac4pip : seconde image), puis le flux converti jusqu'à la fin ou au zapping. */
    private fun client(s: Socket) {
        s.use { sock ->
            val req = readHead(sock.getInputStream())
            val q = Regex("^GET /(ac4|ac4pip)/(\\d+)").find(req)?.groupValues
            val r = if (q?.get(1) == pip.path) pip else main
            val gen = r.gen
            val g = q?.get(2)?.toIntOrNull()
            log("connexion de libVLC : « ${req.lineSequence().firstOrNull().orEmpty()} » (génération attendue ${gen.get()})")
            val out = sock.getOutputStream()
            if (g == null || g != gen.get()) {
                log("  → 404 (ancienne génération ou requête inconnue)")
                out.write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n".toByteArray()); return
            }
            log("  source : ${r.src}")
            if (r.hw && client302(r, g, out)) return
            val sp = spawn(r, g) ?: run {
                log("  → 503 (ffmpeg non lancé)")
                out.write("HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n".toByteArray()); return
            }
            val p = sp.first
            val t0 = SystemClock.elapsedRealtime()
            var total = 0L; var lastLog = t0
            var why = "réponse 200 non envoyée à libVLC"
            try {
                out.write("HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\n\r\n".toByteArray())
                why = "fin de la sortie de ffmpeg (ffmpeg arrêté)"
                val buf = ByteArray(188 * 512)
                val inp = p.inputStream
                val w = TsWatch(packets = false, sound = true, log = ::log)
                var cpu = cpuMs(p) ?: 0L
                while (true) {
                    if (g != gen.get()) { why = "zapping (nouvelle génération)"; break }
                    val r0 = SystemClock.elapsedRealtime()
                    val n = inp.read(buf)
                    if (n < 0) break
                    val r1 = SystemClock.elapsedRealtime()
                    if (w.feed(buf, n, r1, if (total == 0L) 0 else r1 - r0)) explain(r)
                    if (total == 0L) {
                        log("  premiers octets de ffmpeg après ${SystemClock.elapsedRealtime() - t0} ms")
                        val l = parseLangs(ffTail(), r.src)
                        if (l.isNotEmpty()) {
                            langs[r.src] = l
                            log("  langues : ${l.joinToString(", ")} ; convertie : ${if (r.track < 0) "toutes" else l.getOrNull(r.track) ?: "piste ${r.track} absente"}")
                            if (r.track >= l.size) { why = "piste son absente : relance"; break }      // la chaîne a changé de pistes
                        }
                    }
                    total += n
                    try { out.write(buf, 0, n) } catch (e: Exception) { why = "libVLC a fermé la connexion"; break }
                    val now = SystemClock.elapsedRealtime()
                    if (now - lastLog >= 30_000) { lastLog = now; 
                        val c = cpuMs(p) ?: cpu
                        log("  …${r.label} ${total / 1024} Ko relayés en ${(now - t0) / 1000} s ; ${w.summary(now)} ; " +
                            "processeur pour la conversion : ${(c - cpu) / 300} % d'un cœur" + ffNews(r))
                        cpu = c
                    }
                }
            } catch (e: Exception) {
                if (why.startsWith("fin de la sortie")) why = "lecture de la sortie de ffmpeg : $e"
            } finally {
                val mine = g == gen.get()
                if (!mine && why.startsWith("fin de la sortie")) why = "zapping (ffmpeg arrêté par l'appli)"
                synchronized(r.lock) { if (r.proc === p) r.proc = null }
                p.destroy()                                  // toujours : jamais de ffmpeg oublié, qui garderait un tuner
                if (!mine) runCatching { p.inputStream.close() }
                val code = exitCode(p, 2000)
                runCatching { sp.second.join(1500) }          // fin du journal de ffmpeg écrite
                log("  relais terminé : $why ; ${total / 1024} Ko en ${(SystemClock.elapsedRealtime() - t0) / 1000} s ; " +
                    "code de sortie de ffmpeg ${code ?: "?"}")
                // ffmpeg s'est arrêté tout seul : la cause pour l'écran (avant que libVLC ne voie la fin du flux)
                if (mine && why.startsWith("fin de la sortie")) {
                    r.lastErr = stoppedText(usefulError(ffTail()), code)
                    log("  erreur affichée : ${r.lastErr}")
                }
            }
        }
    }

    /**
     * Flux relu par l'appli, son décodé par l'appareil (Ac4Remux).  Faux = échec sans rien avoir envoyé :
     * l'appelant continue avec ffmpeg sur la même connexion (s'il est activé).
     */
    private fun client302(rl: Relay, g: Int, out: OutputStream): Boolean {
        val gen = rl.gen
        val t0 = SystemClock.elapsedRealtime()
        var sent = 0L
        var why: String; var bad = false
        log("  décodeur de l'appareil : ${Codecs.ac4}")
        var r: Ac4Remux? = null; var heard = false
        val c = runCatching { URL(rl.src).openConnection() as HttpURLConnection }.getOrElse { log("  adresse : $it"); return false }
        // la chaîne d'avant rend d'abord le décodeur : l'appareil n'en a peut-être qu'un
        val use = hw.enter(rl.pic, 3000) { g == gen.get() }
        val waited = SystemClock.elapsedRealtime() - t0
        if (waited > 200) log("  décodeur rendu par la chaîne précédente après $waited ms")
        try {
            c.connectTimeout = 8000; c.readTimeout = 8000
            val st = c.responseCode
            if (st != 200) throw IOException("HTTP $st ${c.getHeaderField("X-HDHomeRun-Error") ?: c.responseMessage ?: ""}")
            val wOut = TsWatch(packets = false, sound = true, log = ::log)
            r = Ac4Remux({ Codecs.openAc4(::log) }, ::log, SystemClock::elapsedRealtime) { b, o, n ->
                if (wOut.feed(b, n, SystemClock.elapsedRealtime(), 0, o)) explain(rl)
                try {
                    if (sent == 0L) {
                        out.write("HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\n\r\n".toByteArray())
                        log("  premier son décodé après ${SystemClock.elapsedRealtime() - t0} ms")
                    }
                    out.write(b, o, n); sent += n
                } catch (e: IOException) { throw Ac4Closed() }
            }
            val buf = ByteArray(188 * 128)
            val inp = c.inputStream
            why = "fin du flux"
            val wIn = TsWatch(packets = true, sound = false, log = ::log)
            var lastLog = t0; var first = true
            while (true) {
                if (g != gen.get()) { why = "zapping (nouvelle génération)"; break }
                val r0 = SystemClock.elapsedRealtime()
                val n = inp.read(buf)
                if (n < 0) break
                val r1 = SystemClock.elapsedRealtime()
                if (wIn.feed(buf, n, r1, if (first) 0 else r1 - r0)) explain(rl)
                first = false
                r.feed(buf, n)
                if (!heard && r.channels > 0) { heard = true; hw.works() }
                if (r1 - lastLog >= 30_000) {
                    lastLog = r1
                    log("  …${rl.label} ${sent / 1024} Ko relayés en ${(r1 - t0) / 1000} s ; ${wOut.summary(r1)} ; réception : ${wIn.summary(r1)}")
                }
            }
        } catch (e: Ac4Closed) { why = "libVLC a fermé la connexion"
        } catch (e: Ac4Exception) { why = "ÉCHEC du décodeur : ${e.message}"; bad = true
        } catch (e: Exception) { why = "lecture du flux : $e"
            if (g == gen.get()) rl.lastErr = e.message ?: e.javaClass.simpleName
        } finally {
            runCatching { r?.close() }
            runCatching { c.disconnect() }
        }
        log("  décodeur de l'appareil, fin : $why ; ${r?.channels ?: 0} voies, ${sent / 1024} Ko en ${(SystemClock.elapsedRealtime() - t0) / 1000} s")
        if (bad && g == gen.get()) {
            // l'appareil n'a peut-être qu'un seul décodeur, demandé par les deux images
            val temp = hw.failed(use); hw.leave(use)
            rl.hw = false
            log("  → ${if (rl.bin != null) "ffmpeg à la place" else "conversion par ffmpeg désactivée : pas de son"} " +
                if (temp) "jusqu'à la fermeture de la seconde image ou de l'appli" else "jusqu'à l'arrêt complet de l'appli")
            return sent > 0
        }
        hw.leave(use)
        if (sent == 0L) runCatching { out.write("HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n".toByteArray()) }
        return true
    }

    // ------------------------------------------------------------------ causes d'une coupure

    /** Après un incident (une fois par 10 s au plus) : nouvelles erreurs de ffmpeg et réception du tuner, au journal. */
    private fun explain(r: Relay) {
        val now = SystemClock.elapsedRealtime()
        if (r.whyAt != 0L && now - r.whyAt < 10_000) return
        r.whyAt = now
        val src = r.src
        Thread({
            val s = tunerStatus(src) + ffNews(r)
            if (s.isNotEmpty()) log("    à ce moment-là : ${s.removePrefix(" ; ")}")
        }, "ac4-why").apply { isDaemon = true }.start()
    }

    /** « ; N erreur(s) de ffmpeg, la dernière : … » depuis le dernier appel, sinon "". */
    private fun ffNews(r: Relay): String {
        val f = ffLog ?: return ""
        val txt = synchronized(r.lock) {
            if (r.proc == null) return ""
            runCatching {
                RandomAccessFile(f, "r").use { x ->
                    val len = x.length(); val from = maxOf(r.ffPos, len - 65536).coerceAtMost(len)
                    x.seek(from); val b = ByteArray((len - from).toInt()); x.readFully(b); r.ffPos = len
                    String(b, Charsets.UTF_8)
                }
            }.getOrDefault("")
        }
        val e = ffErrors(txt)
        return if (e.isEmpty()) "" else " ; ${e.size} erreur(s) de ffmpeg, la dernière : ${e.last().take(200)}"
    }

    internal fun ffErrors(txt: String) = txt.split('\n', '\r').filter { !it.startsWith("===") && ("[error]" in it || "[fatal]" in it || "corrupt" in it) }.map { it.trim() }

    private val tunerRe = Regex("^(https?://[^/:]+)(?::\\d+)?/(?:auto|tuner\\d+)/v([\\d.]+)", RegexOption.IGNORE_CASE)

    /** Réception du tuner HDHomeRun qui lit cette chaîne (status.json), sinon "". */
    private fun tunerStatus(src: String): String {
        val m = tunerRe.find(src) ?: return ""
        return runCatching { tunerText(Net.get(m.groupValues[1] + "/status.json", 3000), m.groupValues[2]) }.getOrElse { "tuner muet ($it)" }
    }

    internal fun tunerText(json: String, num: String): String {
        val a = org.json.JSONArray(json)
        val all = (0 until a.length()).mapNotNull { a.optJSONObject(it) }.filter { it.has("VctNumber") }
        return all.filter { it.optString("VctNumber") == num }.ifEmpty { all }.joinToString(" ; ") { o ->
            fun v(k: String) = if (o.has(k)) "${o.optInt(k)} %" else "?"
            "${o.optString("Resource")} (${o.optString("VctNumber")}) : signal ${v("SignalStrengthPercent")}, " +
                "qualité ${v("SignalQualityPercent")}, symboles ${v("SymbolQualityPercent")}"
        }
    }

    /** « Son AC-4 : ffmpeg s'est arrêté — <erreur> (code N) ». */
    private fun stoppedText(err: String, code: Int?): String {
        val e = when {
            err.isEmpty() -> "code ${code ?: "?"}"
            code != null && code != 0 -> "$err (code $code)"
            else -> err
        }
        val c = App.instanceOrNull()
        return c?.getString(R.string.ac4_ff_stopped, e) ?: "Son AC-4 : ffmpeg s'est arrêté — $e"
    }

    /** Code de sortie de ffmpeg (attend au plus [ms]), ou null. */
    private fun exitCode(p: Process, ms: Long): Int? {
        val end = SystemClock.elapsedRealtime() + ms
        while (true) {
            try { return p.exitValue() } catch (_: IllegalThreadStateException) {}
            if (SystemClock.elapsedRealtime() >= end) return null
            Thread.sleep(50)
        }
    }

    /** pid du processus (champ interne, faute d'API avant Java 9), ou null. */
    private fun pid(p: Process): Int? = runCatching {
        val f = p.javaClass.getDeclaredField("pid"); f.isAccessible = true; f.getInt(p)
    }.getOrNull()

    private fun readHead(i: InputStream): String {
        val sb = StringBuilder()
        while (sb.length < 4096) {
            val c = i.read()
            if (c < 0) break
            sb.append(c.toChar())
            if (sb.endsWith("\r\n\r\n")) break
        }
        return sb.toString()
    }

    /** Enregistrer cette chaîne avec le son converti en AC-3 (option active, ffmpeg présent, chaîne notée) ? */
    fun recConvert(ctx: Context, url: String) = enabled(ctx) && binary(ctx) != null && known(ctx, url)

    /**
     * ffmpeg pour un enregistrement (RecordService) : mêmes options que le relais, sortie MPEG-TS sur
     * stdout ; indépendant du relais de l'image, arrêté par l'appelant.
     */
    fun spawnRec(ctx: Context, url: String): Process? {
        initLogs(ctx)
        val b = binary(ctx) ?: return null
        return spawn(b, url, null)?.first
    }

    /** Lance ffmpeg ; renvoie le processus et le thread qui recopie son journal. */
    private fun spawn(r: Relay, g: Int): Pair<Process, Thread>? = r.bin?.let { spawn(it, r.src, r, g) }

    private fun spawn(b: File, src: String, relay: Relay?, g: Int = 0): Pair<Process, Thread>? {
        // enregistrement (relay null) : toutes les langues sont gardées
        val track = if (relay == null) -1 else pickTrack(langs(src), Prefs.get(App.instance).audioPref)
        relay?.track = track
        val cmd = listOf(b.absolutePath, "-hide_banner", "-nostdin", "-loglevel", "level+verbose", "-stats", "-stats_period", "10",
            "-fflags", "+genpts+discardcorrupt", "-probesize", "5000000", "-analyzeduration", "3000000",
            "-i", src, "-map", "0:v:0?", "-map", if (track < 0) "0:a?" else "0:a:$track?", "-c:v", "copy", "-c:a", "ac3", "-b:a", "384k",
            "-f", "mpegts", "pipe:1")
        val line = cmd.joinToString(" ")
        val ffl = ffLog
        val ver = runCatching { App.instance.packageManager.getPackageInfo(App.instance.packageName, 0).versionName }.getOrNull() ?: "?"
        // en-tête de ce lancement dans le journal de ffmpeg (ajout : les lancements précédents restent)
        if (ffl != null) runCatching { FileOutputStream(ffl, true).use {
            it.write("\n=== ${stamp("yyyy-MM-dd HH:mm:ss")}  HomeRun Player $ver — $line\n".toByteArray()) } }
        relay?.ffPos = ffl?.length() ?: 0L
        return try {
            // (ProcessBuilder.Redirect n'existe qu'à partir d'Android 8 : entrée fermée, erreurs recopiées à la main)
            val p = ProcessBuilder(cmd).start()
            runCatching { p.outputStream.close() }
            val t = Thread({
                runCatching {
                    p.errorStream.use { e ->
                        if (ffl != null) FileOutputStream(ffl, true).use { o ->
                            val buf = ByteArray(4096)
                            while (true) { val n = e.read(buf); if (n < 0) break; o.write(buf, 0, n); o.flush() }
                        }
                        else { val bb = ByteArray(4096); while (e.read(bb) >= 0) Unit }
                    }
                }
            }, "ac4-log").apply { isDaemon = true; start() }
            // zapping pendant le lancement : celui-ci est arrêté tout de suite, sans toucher à celui de la nouvelle chaîne
            val late = relay != null && synchronized(relay.lock) {
                if (relay.gen.get() != g) true else { relay.proc?.destroy(); relay.proc = p; false }
            }
            if (late) {
                p.destroy(); runCatching { p.inputStream.close() }
                log("ffmpeg lancé trop tard${relay?.label} (chaîne changée) : arrêté")
                return null
            }
            log("ffmpeg lancé${relay?.label ?: " (enregistrement)"}, pid ${pid(p) ?: "?"} : $line")
            Log.i(TAG, "ffmpeg lancé : $src")
            p to t
        } catch (e: Exception) {
            log("ÉCHEC du lancement de ffmpeg ($e) : $line")
            Log.w(TAG, "ffmpeg : $e")
            val why = e.message?.takeIf { it.isNotBlank() } ?: e.javaClass.simpleName
            relay?.lastErr = App.instanceOrNull()?.getString(R.string.ac4_ff_nostart, why) ?: "Son AC-4 : ffmpeg n'a pas pu démarrer ($why)"
            null
        }
    }
}
