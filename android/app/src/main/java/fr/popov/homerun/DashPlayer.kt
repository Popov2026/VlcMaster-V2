package fr.popov.homerun

import android.content.Context
import android.media.MediaDrm
import android.net.Uri
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.view.SurfaceView
import androidx.annotation.OptIn
import androidx.media3.common.AudioAttributes
import androidx.media3.common.C
import androidx.media3.common.MediaItem
import androidx.media3.common.PlaybackException
import androidx.media3.common.Player
import androidx.media3.common.TrackSelectionOverride
import androidx.media3.common.Tracks as MTracks
import androidx.media3.common.VideoSize
import androidx.media3.common.util.UnstableApi
import androidx.media3.datasource.DefaultHttpDataSource
import androidx.media3.datasource.HttpDataSource
import androidx.media3.exoplayer.DefaultLoadControl
import androidx.media3.exoplayer.DefaultRenderersFactory
import androidx.media3.exoplayer.ExoPlayer
import androidx.media3.exoplayer.analytics.AnalyticsListener
import androidx.media3.exoplayer.dash.DashMediaSource
import androidx.media3.exoplayer.dash.DefaultDashChunkSource
import androidx.media3.exoplayer.drm.DefaultDrmSessionManager
import androidx.media3.exoplayer.drm.ExoMediaDrm
import androidx.media3.exoplayer.drm.FrameworkMediaDrm
import androidx.media3.exoplayer.drm.MediaDrmCallback
import androidx.media3.exoplayer.source.MediaSource
import androidx.media3.exoplayer.source.ProgressiveMediaSource
import androidx.media3.exoplayer.upstream.DefaultLoadErrorHandlingPolicy
import java.io.File
import java.util.UUID
import kotlin.concurrent.thread

/**
 * Chaînes ATSC 3.0 chiffrées (Widevine), lues par Media3 : libVLC ne gère pas ce chiffrement.
 *
 * Le module Widevine de l'appareil fait tout le déchiffrement, avec les licences de groupe ATSC 3.0 que le
 * fabricant y a installées ; l'appli lui demande seulement d'utiliser celle que nomme le manifeste.  Sans ces
 * licences (la plupart des appareils), la chaîne ne peut pas être lue.
 *       Méthode publiée par SiliconDust : https://forum.silicondust.com/forum/viewtopic.php?t=80958
 *
 * [clear] : chaîne AC-4 non chiffrée (option « AC-4 direct », Ac4.direct) ; le flux MPEG-TS du tuner est lu tel quel
 * et le son envoyé sans conversion à la sortie audio, que l'appareil ou la télé décode : ni ffmpeg, ni libVLC.
 */
@OptIn(UnstableApi::class)
class DashPlayer(ctx: Context, private val surface: SurfaceView, private val url: String,
                 private val clear: Boolean, private val cb: Callback) {
    enum class Fail { BUSY, NO_LICENSE, STREAM, PLAYER }
    interface Callback {
        fun onDashPicture()
        fun onDashSize(ratio: Float)
        /** Son présent mais que l'appareil ne sait pas lire (AC-4). */
        fun onDashNoSound()
        fun onDashError(f: Fail, detail: String)
    }

    private val app = ctx.applicationContext
    private val h = Handler(Looper.getMainLooper())
    private val st = DashStream(url, File(app.cacheDir, "dash/" + System.nanoTime()), Ac4::log)
    private var player: ExoPlayer? = null
    private var closed = false
    private var behind = 0
    private var told = false

    var volume = 1f
        set(v) { field = v.coerceIn(0f, 1f); player?.let { it.volume = field; mute(it) } }

    /** Son non décodé (AC-4 direct) : le volume n'agit pas dessus ; pour le couper, la piste est arrêtée. */
    private fun mute(p: ExoPlayer) {
        val off = volume == 0f
        if ((C.TRACK_TYPE_AUDIO in p.trackSelectionParameters.disabledTrackTypes) != off)
            p.trackSelectionParameters = p.trackSelectionParameters.buildUpon().setTrackTypeDisabled(C.TRACK_TYPE_AUDIO, off).build()
    }

    fun start() {
        if (clear) { openTs(); return }
        if (!swept) { swept = true; File(app.cacheDir, "dash").deleteRecursively() }      // restes d'un arrêt brutal
        Ac4.log("chaîne chiffrée : $url")
        st.start()
        thread(name = "dash-open", isDaemon = true) {
            val name = st.waitManifest(25_000)
            val mpd = st.text(name)
            val enc = DashStream.encrypted(mpd)
            val group = DashStream.group(mpd)
            var lic: ByteArray? = null
            var why: Pair<Fail, String>? = null
            if (name.isEmpty()) why = (if (st.code == 503) Fail.BUSY else Fail.STREAM) to (st.error ?: "aucun manifeste reçu")
            else {
                Ac4.log("  manifeste $name (${mpd.length} caractères), chiffré : ${if (enc) "oui" else "non"}, licence : ${group ?: "non nommée"}")
                if (enc) {
                    val ids = AtscDrm.licenses()
                    Ac4.log("  licences de l'appareil : " + (ids?.joinToString(", ") { AtscDrm.name(it) }?.ifEmpty { "aucune" } ?: "liste indisponible"))
                    lic = AtscDrm.pick(ids, group)
                    if (lic == null) why = Fail.NO_LICENSE to (group ?: "?")
                }
            }
            h.post {
                if (closed) return@post
                val w = why
                if (w != null) fail(w.first, w.second) else open(name, enc, lic)
            }
        }
    }

    private fun open(manifest: String, enc: Boolean, lic: ByteArray?) {
        val ds = DashStream.Source.Factory(st)
        val f = DashMediaSource.Factory(DefaultDashChunkSource.Factory(ds), ds)
        if (enc) {
            val mgr = DefaultDrmSessionManager.Builder()
                .setUuidAndExoMediaDrmProvider(C.WIDEVINE_UUID) { AtscDrm.create(lic!!) }
                .setMultiSession(true)                       // une session par jeu de clés (image, son, changement d'émission)
                .build(AtscDrm.NoServer)
            f.setDrmSessionManagerProvider { mgr }
        }
        // vitesse fixe : pas d'accélération ni de ralenti pour rattraper le direct
        val live = MediaItem.LiveConfiguration.Builder().setMinPlaybackSpeed(1f).setMaxPlaybackSpeed(1f).build()
        val item = MediaItem.Builder().setUri(Uri.parse("hdhrdash://live/" + Uri.encode(manifest, "/"))).setLiveConfiguration(live).build()
        play(f.createMediaSource(item))
    }

    /** Chaîne non chiffrée : MPEG-TS du tuner.  Une coupure remonte tout de suite : c'est l'appli qui rouvre la chaîne. */
    private fun openTs() {
        Ac4.log("AC-4 direct : $url")
        val http = DefaultHttpDataSource.Factory().setConnectTimeoutMs(8_000).setReadTimeoutMs(25_000)      // réglage du tuner : plusieurs secondes
        play(ProgressiveMediaSource.Factory(http).setLoadErrorHandlingPolicy(DefaultLoadErrorHandlingPolicy(0))
            .createMediaSource(MediaItem.fromUri(url)))
    }

    private fun play(src: MediaSource) {
        val b = ExoPlayer.Builder(app, DefaultRenderersFactory(app).setEnableDecoderFallback(true))
        // direct sans durée connue : 2 s d'avance au départ, 3 s après une attente
        if (clear) b.setLoadControl(DefaultLoadControl.Builder().setBufferDurationsMs(10_000, 20_000, 2_000, 3_000).build())
        val p = b.setAudioAttributes(AudioAttributes.Builder().setUsage(C.USAGE_MEDIA).setContentType(C.AUDIO_CONTENT_TYPE_MOVIE).build(), false)
            .build()
        player = p
        p.addListener(object : Player.Listener {
            override fun onRenderedFirstFrame() { behind = 0; Ac4.log("  première image"); cb.onDashPicture() }
            override fun onVideoSizeChanged(s: VideoSize) {
                if (s.height > 0) cb.onDashSize(s.width * s.pixelWidthHeightRatio / s.height)
            }
            override fun onTracksChanged(t: MTracks) {
                if (told || t.groups.isEmpty()) return
                for (g in t.groups) for (k in 0 until g.length) g.getTrackFormat(k).let {
                    Ac4.log("  piste ${it.sampleMimeType} ${it.codecs} ${it.language ?: ""} ${it.width}x${it.height} : " +
                        (if (g.isTrackSupported(k)) "lisible" else "NON LISIBLE ici") + (if (g.isTrackSelected(k)) ", choisie" else ""))
                }
                told = true
                val a = t.groups.filter { it.type == C.TRACK_TYPE_AUDIO }
                // [clear] : la chaîne a du son ; aucune piste reconnue est aussi un échec
                if ((clear || a.isNotEmpty()) && a.none { it.isSupported }) cb.onDashNoSound()
            }
            private var stall = 0L
            override fun onPlaybackStateChanged(s: Int) {
                val now = android.os.SystemClock.elapsedRealtime()
                if (s == Player.STATE_BUFFERING && told) { stall = now; Ac4.log("  ! lecture en attente de données") }
                else if (s == Player.STATE_READY && stall > 0) { Ac4.log("    … reprise après ${now - stall} ms"); stall = 0 }
                if (s == Player.STATE_ENDED) fail(Fail.STREAM, "fin du flux")
            }
            override fun onPlayerError(e: PlaybackException) {
                Ac4.log("  Media3 : ${e.errorCodeName} ${generateSequence(e as Throwable) { it.cause }.take(4).joinToString(" <- ") { "${it.javaClass.simpleName}: ${it.message}" }}")
                if (e.errorCode == PlaybackException.ERROR_CODE_BEHIND_LIVE_WINDOW && behind++ < 5) {
                    p.seekToDefaultPosition(); p.prepare(); return
                }
                val http = generateSequence(e as Throwable) { it.cause }.filterIsInstance<HttpDataSource.InvalidResponseCodeException>().firstOrNull()
                fail(when {
                    http?.responseCode == 503 -> Fail.BUSY                 // tous les tuners sont pris
                    if (clear) e.errorCode in 2000..2999 else st.ended -> Fail.STREAM
                    else -> Fail.PLAYER
                }, e.errorCodeName)
            }
        })
        p.addAnalyticsListener(object : AnalyticsListener {
            override fun onAudioUnderrun(e: AnalyticsListener.EventTime, size: Int, sizeMs: Long, since: Long) =
                Ac4.log("  ! COUPURE DU SON : la sortie audio a manqué de données (tampon de $sizeMs ms, rien depuis $since ms)")
            override fun onDroppedVideoFrames(e: AnalyticsListener.EventTime, n: Int, ms: Long) =
                Ac4.log("  ! $n images sautées en $ms ms")
            override fun onAudioDecoderInitialized(e: AnalyticsListener.EventTime, name: String, at: Long, dur: Long) =
                Ac4.log("  décodeur du son : $name")
        })
        p.setVideoSurfaceView(surface)
        p.volume = volume
        mute(p)
        Tracks.code(Prefs.get(app).audioPref)?.let { p.trackSelectionParameters = p.trackSelectionParameters.buildUpon().setPreferredAudioLanguage(it).build() }
        p.setMediaSource(src)
        p.playWhenReady = true
        p.prepare()
    }

    private fun fail(f: Fail, detail: String) {
        if (closed) return
        Ac4.log("  échec : $f $detail")
        cb.onDashError(f, detail)
    }

    /** Pistes son lisibles : libellé, piste en cours, choix. */
    fun audio(): List<Triple<String, Boolean, () -> Unit>> {
        val p = player ?: return emptyList()
        val out = ArrayList<Triple<String, Boolean, () -> Unit>>()
        for (g in p.currentTracks.groups) if (g.type == C.TRACK_TYPE_AUDIO) for (k in 0 until g.length) if (g.isTrackSupported(k)) {
            val f = g.getTrackFormat(k)
            val n = f.language?.let { java.util.Locale(it).displayLanguage.replaceFirstChar(Char::titlecase) } ?: "Audio ${out.size + 1}"
            out += Triple(f.label?.let { "$n — $it" } ?: n, g.isTrackSelected(k)) {
                p.trackSelectionParameters = p.trackSelectionParameters.buildUpon()
                    .setOverrideForType(TrackSelectionOverride(g.mediaTrackGroup, k)).build()
                f.language?.let { Prefs.get(app).audioPref = Tracks.langKey(it) }      // gardée pour les autres chaînes
            }
        }
        return out
    }

    fun close() {
        if (closed) return
        closed = true
        player?.release()
        player = null
        st.close()
    }

    private companion object { var swept = false }
}

/** Widevine avec les licences de groupe ATSC 3.0 déjà présentes dans l'appareil. */
@OptIn(UnstableApi::class)
object AtscDrm {
    fun name(id: ByteArray): String = String(id, Charsets.ISO_8859_1).filter { it in ' '..'~' }.take(80)

    /** Licences que le fabricant a installées ; null si l'appareil ne sait pas les lister (avant Android 10). */
    fun licenses(): List<ByteArray>? {
        if (Build.VERSION.SDK_INT < 29) return null
        return runCatching {
            val d = MediaDrm(C.WIDEVINE_UUID)
            try {
                d.setPropertyString("atscMode", "enable")
                Ac4.log("  Widevine ${runCatching { d.getPropertyString("securityLevel") }.getOrDefault("?")}, " +
                    "version ${runCatching { d.getPropertyString(MediaDrm.PROPERTY_VERSION) }.getOrDefault("?")}")
                d.offlineLicenseKeySetIds
            } finally { d.close() }
        }.onFailure { Ac4.log("  liste des licences : $it") }.getOrNull()
    }

    /** Appareil dont on sait qu'il n'a aucune licence ATSC 3.0 : le zapping saute les chaînes chiffrées. */
    @Volatile var none = false; private set
    fun probe() { if (licenses()?.none { DashStream.group(name(it)) != null } == true) none = true }

    /** Licence du groupe demandé.  Liste indisponible : le nom le plus courant est tenté. */
    fun pick(ids: List<ByteArray>?, group: String?): ByteArray? {
        if (group == null) return null
        if (ids == null) return "atsc_$group".toByteArray(Charsets.ISO_8859_1)
        return ids.firstOrNull { DashStream.group(name(it)) == group }
    }

    /** « atscMode » doit être activé avant l'ouverture de toute session. */
    fun create(lic: ByteArray): ExoMediaDrm {
        val d = FrameworkMediaDrm.newInstance(C.WIDEVINE_UUID)
        d.setPropertyString("atscMode", "enable")
        return Atsc(d, lic)
    }

    /**
     * Chaque session restaure d'abord la licence de groupe ; la demande de clés qui suit donne le PSSH de la
     * chaîne à Widevine, sans serveur de licences : la réponse est vide.
     */
    internal class Atsc(private val d: ExoMediaDrm, private val lic: ByteArray) : ExoMediaDrm by d {
        override fun openSession(): ByteArray {
            val s = d.openSession()
            try { d.restoreKeys(s, lic) }
            catch (e: Exception) { Ac4.log("  licence ${name(lic)} refusée : $e"); d.closeSession(s); throw e }
            return s
        }
        override fun provideKeyResponse(s: ByteArray, r: ByteArray): ByteArray? =
            try { d.provideKeyResponse(s, r) }
            catch (e: Exception) {
                // réponse vide refusée par certains modules : les clés sont déjà là, ou la lecture le dira
                if (r.isNotEmpty()) throw e
                Ac4.log("  réponse vide : $e"); null
            }
        // méthodes par défaut de l'interface : non déléguées par Kotlin
        override fun setPlayerIdForSession(s: ByteArray, id: androidx.media3.exoplayer.analytics.PlayerId) = d.setPlayerIdForSession(s, id)
        override fun getOfflineLicenseKeySetIds(): List<ByteArray> = d.offlineLicenseKeySetIds
        override fun removeOfflineLicense(id: ByteArray) {}       // jamais : licences du fabricant
    }

    object NoServer : MediaDrmCallback {
        override fun executeKeyRequest(uuid: UUID, r: ExoMediaDrm.KeyRequest) = ByteArray(0)
        override fun executeProvisionRequest(uuid: UUID, r: ExoMediaDrm.ProvisionRequest): ByteArray =
            throw UnsupportedOperationException("Widevine n'est pas initialisé sur cet appareil")
    }
}
