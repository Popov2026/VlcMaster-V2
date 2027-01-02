package fr.popov.homerun

import android.Manifest
import android.annotation.SuppressLint
import android.app.PictureInPictureParams
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.util.Rational
import android.view.GestureDetector
import android.view.Gravity
import android.view.KeyEvent
import android.view.LayoutInflater
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.Button
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.SeekBar
import android.widget.TextView
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.lifecycle.lifecycleScope
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject
import org.videolan.libvlc.LibVLC
import org.videolan.libvlc.Media
import org.videolan.libvlc.MediaPlayer
import org.videolan.libvlc.interfaces.IMedia
import org.videolan.libvlc.util.VLCVideoLayout
import kotlin.math.abs

/**
 * Écran principal : lecture de la chaîne, liste des chaînes, zapping (boutons,
 * glisser, D-pad / télécommande, chiffres), HUD, volume, image dans l'image,
 * nouvelle tentative si le flux coupe, reprise de la dernière chaîne.
 *                                               (↔ src/vlcmaster.c, src/pip.h)
 */
class MainActivity : AppCompatActivity() {

    private lateinit var prefs: Prefs
    private var libVLC: LibVLC? = null
    private var mp: MediaPlayer? = null
    private var pip: MediaPlayer? = null

    private lateinit var video: VLCVideoLayout
    private lateinit var pipVideo: VLCVideoLayout
    private lateinit var pipBox: FrameLayout
    private lateinit var pipLabel: TextView
    private lateinit var mainBox: FrameLayout
    private lateinit var touch: View
    private lateinit var status: TextView
    private lateinit var hud: View
    private lateinit var hudTitle: TextView
    private lateinit var hudProg: TextView
    private lateinit var hudNext: TextView
    private lateinit var hudProgress: ProgressBar
    private lateinit var flashView: TextView
    private lateinit var recIndicator: TextView
    private lateinit var panel: View
    private lateinit var list: RecyclerView
    private lateinit var controls: View
    private lateinit var updBanner: TextView
    private lateinit var vol: SeekBar
    private lateinit var btnMute: Button
    private lateinit var btnPause: Button
    private lateinit var tsBadge: TextView

    private val h = Handler(Looper.getMainLooper())
    /** Toutes les chaînes de la playlist ; [channels] = celles affichées (groupe choisi, liens web masqués). */
    private var all: List<Channel> = emptyList()
    /** Chaînes telles que la playlist les donne (avant noms, masquage et ordre de ChEdit). */
    private var rawAll: List<Channel> = emptyList()
    private var groups: List<String> = emptyList()
    private var channels: List<Channel> = emptyList()
    private var cur = -1
    /** Chaîne en cours (même si le filtre de groupe la masque de la liste). */
    private var curCh: Channel? = null
    private lateinit var btnGroup: Button
    private lateinit var btnPlaylist: Button
    /** Guide XMLTV annoncé par la playlist (#EXTM3U url-tvg / x-tvg-url). */
    private var plTvg = ""
    private var pipCh: Channel? = null
    private var soundOnPip = false
    private var muted = false
    private var retries = 0
    private var pipRetries = 0
    private var playing = false
    private var stoppedByLifecycle = false
    private var loadedUrl: String? = null
    private var digits = ""
    private var firmwareTold = false
    private var inSystemPip = false
    private var scanSeen = System.currentTimeMillis()
    private var viewsAttached = false
    private val adapter = ChannelAdapter()
    /** Chaîne chiffrée en cours (Media3) : libVLC est alors arrêté et détaché.   Voir DashPlayer.kt */
    private var dash: DashPlayer? = null
    private lateinit var dashVideo: android.view.SurfaceView
    private var dashRatio = 16f / 9

    // ------------------------------------------------------------------ cycle de vie

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        prefs = Prefs.get(this)
        setContentView(R.layout.activity_main)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        immersive()
        if (savedInstanceState == null) SplashView.show(findViewById(R.id.root))   // animation de lancement (2 s, fondu)

        video = findViewById(R.id.video)
        dashVideo = findViewById(R.id.dashVideo)
        // Relais AC-4 : langue changée dans le menu, l'image est relue avec cette piste
        Tracks.relayOf = { p -> when { p === mp && ac4Relay -> Ac4.main; p === pip && pipRelay -> Ac4.pip; else -> null } }
        Tracks.relayRestart = { r -> if (r === Ac4.pip) pipCh?.let { startPip(it) } else curCh?.let { playCh(it, true) } }
        pipVideo = findViewById(R.id.pipVideo)
        pipBox = findViewById(R.id.pipBox)
        pipLabel = findViewById(R.id.pipLabel)
        mainBox = findViewById(R.id.mainBox)
        mainBox.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> dashFit() }
        touch = findViewById(R.id.touch)
        status = findViewById(R.id.status)
        hud = findViewById(R.id.hud)
        hudTitle = findViewById(R.id.hudTitle)
        hudProg = findViewById(R.id.hudProg)
        hudNext = findViewById(R.id.hudNext)
        hudProgress = findViewById(R.id.hudProgress)
        flashView = findViewById(R.id.flash)
        recIndicator = findViewById(R.id.recIndicator)
        panel = findViewById(R.id.panel)
        list = findViewById(R.id.list)
        btnGroup = findViewById(R.id.btnGroup)
        btnGroup.setOnClickListener { groupMenu() }
        btnPlaylist = findViewById(R.id.btnPlaylist)
        btnPlaylist.setOnClickListener { playlistMenu() }
        controls = findViewById(R.id.controls)
        updBanner = findViewById(R.id.updBanner)
        vol = findViewById(R.id.vol)
        btnMute = findViewById(R.id.btnMute)
        btnPause = findViewById(R.id.btnPause)
        tsBadge = findViewById(R.id.tsBadge)
        tsBadge.setOnClickListener { tsLive() }

        list.layoutManager = LinearLayoutManager(this)
        list.adapter = adapter
        list.itemAnimator = null

        setupGestures()
        setupButtons()
        layoutPip()
        applySafeInsets()

        lifecycleScope.launch {
            RecordService.active.collect { l ->
                // un seul tuner : la chaîne regardée vient d'être mise en enregistrement → relue depuis le fichier
                // (avec le relais AC-4, seulement si l'enregistrement est converti : sinon le fichier serait muet)
                val fresh = l.filter { r -> recSeen.none { it.id == r.id } }
                val gone = recSeen.filter { r -> l.none { it.id == r.id } }
                recSeen = l
                val ch = curCh
                if (ch != null && playing && fresh.any { it.url == ch.url && (!ac4Relay || it.ac4) }) playCh(ch)
                // fin d'un enregistrement converti de la chaîne regardée : le tuner seul serait muet, le relais reprend
                else if (ch != null && playing && gone.any { it.url == ch.url && it.ac4 } && Ac4.recConvert(this@MainActivity, ch.url)) playCh(ch)
                recIndicator.visibility = if (l.isEmpty()) View.GONE else View.VISIBLE
                recIndicator.text = if (l.size > 1) getString(R.string.rec_indicator) + " ×" + l.size else getString(R.string.rec_indicator)
            }
        }
        lifecycleScope.launch {
            RecordService.lastEvent.collect { m -> if (m != null) { flash(m); RecordService.lastEvent.value = null } }
        }

        createPlayers()
        // enregistrements programmés : alarmes reposées, programmations manquées signalées
        val missed = Sched.rearm(this).map { "${it.chName} — ${it.title}" } +
            prefs.sp.getString("sched_missed", "")!!.lines().filter { it.isNotBlank() }
        prefs.sp.edit().remove("sched_missed").apply()
        if (missed.isNotEmpty()) h.postDelayed({ flash(getString(R.string.sched_missed, missed.joinToString(" · ")), 8000) }, 1500)
        loadPlaylist()
        if (prefs.checkUpdates) checkUpdate()
        h.postDelayed(minuteTick, 60_000)
        handleIntent(intent)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handleIntent(intent)
    }

    /** Depuis le guide : « Regarder » une chaîne. */
    private fun handleIntent(i: Intent?) {
        val url = i?.getStringExtra(EXTRA_PLAY) ?: return
        i.removeExtra(EXTRA_PLAY)
        val ch = all.firstOrNull { it.url == url }
        if (ch != null) playCh(ch) else { prefs.lastChannel = url; wanted = true }
    }

    override fun onStart() {
        super.onStart()
        immersive()
        // La surface vidéo est recréée à chaque retour au premier plan : on rattache libVLC.
        if (!viewsAttached && dash == null) { mp?.attachViews(video, null, true, false); viewsAttached = mp != null }
        // Retour de Paramètres : options libVLC ou adresse de la playlist changées ?
        if (App.libVLC(this) !== libVLC) {
            releasePlayers()
            createPlayers()
            if (playing) curCh?.let { playCh(it) }
        }
        val scanAt = prefs.sp.getLong("scan_done_at", 0)
        updatePlaylistButton()
        if (loadedUrl != null && (loadedUrl != loadKey() || scanAt > scanSeen)) { scanSeen = scanAt; loadPlaylist() }
        else if ((prefs.showWeb != shownWeb || prefs.sp.getLong("ch_edit_at", 0) > editSeen) && all.isNotEmpty()) { reapplyEdits(); if (stoppedByLifecycle) curCh?.let { playCh(it) } }
        else if (stoppedByLifecycle) curCh?.let { playCh(it) }
        stoppedByLifecycle = false
        resumePip()
        findViewById<View>(R.id.root).requestLayout()          // taille de l'encart PIP réglée
        tsUpdate()                                               // option « pause en différé » changée
        adapter.notifyDataSetChanged()
        refreshGuide(false)
    }

    override fun onStop() {
        super.onStop()
        if (!isInPip()) {
            // Libère les tuners quand l'appli n'est plus visible.
            stoppedByLifecycle = playing          // arrêtée par l'utilisateur : elle le reste au retour
            playing = false
            h.removeCallbacks(retryRun)
            h.removeCallbacks(ac4Run)
            mp?.stop()
            stopDash()
            Ac4.stop()
            Timeshift.stop()            // arrière-plan : différé abandonné, segments effacés
            tsReset()
            stopPip()
            Ac4.left()
            if (viewsAttached) { mp?.detachViews(); viewsAttached = false }
        }
    }

    override fun onDestroy() {
        h.removeCallbacksAndMessages(null)
        releasePlayers()
        Ac4.stop()
        Timeshift.stop()
        if (isFinishing) { Tracks.relayOf = { null }; Tracks.relayRestart = {} }
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) immersive()
    }

    private fun immersive() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val c = WindowInsetsControllerCompat(window, window.decorView)
        c.hide(WindowInsetsCompat.Type.systemBars())
        c.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
    }

    // ------------------------------------------------------------------ PIP Android (système)

    private fun isInPip() = Build.VERSION.SDK_INT >= 24 && isInPictureInPictureMode

    override fun onUserLeaveHint() {
        super.onUserLeaveHint()
        if (Build.VERSION.SDK_INT >= 26 && playing &&
            packageManager.hasSystemFeature(PackageManager.FEATURE_PICTURE_IN_PICTURE)) {
            try {
                enterPictureInPictureMode(PictureInPictureParams.Builder().setAspectRatio(Rational(16, 9)).build())
            } catch (_: Exception) {}
        }
    }

    override fun onPictureInPictureModeChanged(inPip: Boolean, newConfig: Configuration) {
        super.onPictureInPictureModeChanged(inPip, newConfig)
        inSystemPip = inPip
        if (inPip) {
            hideUi()
            hud.visibility = View.GONE
            flashView.visibility = View.GONE
            if (pip != null) { if (soundOnPip) setSound(false); if (stopPip()) mainBackToHw() }
        } else resumePip()
    }

    // ------------------------------------------------------------------ lecteurs libVLC

    private fun createPlayers() {
        val lib = App.libVLC(this)
        libVLC = lib
        val p = MediaPlayer(lib)
        p.setUseOrientationFromBounds(true)       // écran debout : l'image remplit sa case, même plus large que haute
        p.attachViews(video, null, true, false)
        viewsAttached = true
        p.setEventListener { ev -> onMainEvent(ev) }
        mp = p
        applyVolume()
    }

    private fun releasePlayers() {
        stopPip()
        stopDash()
        mp?.let { it.setEventListener(null); it.stop(); if (viewsAttached) it.detachViews(); it.release() }
        viewsAttached = false
        mp = null
    }

    private fun newMedia(url: String, hw: Boolean = prefs.hwDecoding, lib: LibVLC? = libVLC): Media {
        val m = Media(lib, Uri.parse(url))
        m.setHWDecoderEnabled(hw, false)
        m.addOption(":network-caching=" + prefs.caching)
        return m
    }

    /** Lit la chaîne idx (de la liste affichée) sur l'image principale. */
    private fun play(idx: Int, fromRetry: Boolean = false) {
        if (idx !in channels.indices) return
        playCh(channels[idx], fromRetry)
    }

    /** Lit une chaîne (affichée ou non dans la liste) sur l'image principale. */
    private fun playCh(ch: Channel, fromRetry: Boolean = false) {
        val p = mp ?: return
        curCh?.let { if (it.url != ch.url) lastCh = it }
        cur = channels.indexOf(ch)
        curCh = ch
        if (!fromRetry) { retries = 0; everPlayed = false }
        voutUp = false; ac4Waits = 0
        mediaUp = false                     // l'arrêt de l'ancien média qui va suivre est voulu
        failStop = false
        h.removeCallbacks(retryRun)
        h.removeCallbacks(ac4Run)
        prefs.lastChannel = ch.url
        if (ch.drm) { playDash(ch, fromRetry); return }
        // Son AC-4 envoyé tel quel à la sortie audio (option) ; pas pendant un enregistrement converti : l'image lit ce fichier
        if (!RecordService.convTap(ch.url) && Ac4.direct(this, ch.url)) { playDash(ch, fromRetry); return }
        stopDash()
        // Son AC-4 (ATSC 3.0) : chaîne déjà repérée → relue par ffmpeg (Ac4.kt)
        // (sauf si la chaîne est en cours d'enregistrement au son converti : l'image lit ce fichier, déjà en AC-3)
        val relay = if (RecordService.convTap(ch.url)) { Ac4.stop(); null } else Ac4.playUrl(this, ch.url, ch.name)
        ac4Relay = relay != null
        // Pause en différé : lecture par le serveur local (pas avec le relais AC-4) ; nouvelle connexion = direct.
        // Chaîne en cours d'enregistrement : lue depuis le fichier (un seul tuner), même sans l'option.
        tsBase = 0; tsPauseAt = 0
        val tap = if (relay == null) RecordService.tap(ch.url) else null
        val ts = if (relay == null && (prefs.timeshift || tap != null)) Timeshift.playUrl(this, ch.url, tap) else null
        tsOn = ts != null
        tsUpdate()
        val m = newMedia(relay ?: ts ?: ch.url)
        val t0 = android.os.SystemClock.elapsedRealtime()
        p.media = m                         // libVLC attend ici la fin du média précédent
        val dt = android.os.SystemClock.elapsedRealtime() - t0
        if (dt > 1000) Ac4.log("arrêt du flux précédent par libVLC : $dt ms")
        m.release()
        val a = prefs.aspect
        p.aspectRatio = a.ifEmpty { null }
        p.play()
        playing = true
        if (!fromRetry) showStatus(getString(R.string.opening, ch.name))
        adapter.setCurrent(cur)
        if (pip != null) refreshBadges()
        showHud()
    }

    // ---- chaîne ATSC 3.0 chiffrée, ou au son AC-4 direct : Media3 à la place de libVLC (DashPlayer.kt)

    /** AC-4 direct : aucune image au bout de 25 s. */
    private val directRun = Runnable { curCh?.takeIf { playing && dash != null && !it.drm && !everPlayed }?.let { directBack(it, "aucune image") } }

    /** AC-4 direct impossible sur cette chaîne : relue par libVLC, avec la conversion si elle est activée. */
    private fun directBack(ch: Channel, why: String) {
        Ac4.directFailed(ch.url, why)
        flash(getString(R.string.ac4_direct_failed), 6000)
        playCh(ch)
    }

    private fun playDash(ch: Channel, fromRetry: Boolean) {
        val p = mp ?: return
        stopDash()
        if (ch.drm) stopPip()                       // un seul décodeur protégé, et pas de seconde image
        p.stop()
        if (viewsAttached) { p.detachViews(); viewsAttached = false }
        Ac4.stop(); ac4Relay = false
        Timeshift.stop(); tsReset()
        video.visibility = View.GONE
        dashVideo.visibility = View.VISIBLE
        playing = true
        if (!fromRetry) showStatus(getString(R.string.opening, ch.name))
        adapter.setCurrent(cur)
        showHud()
        if (pip != null) refreshBadges()
        if (!ch.drm) h.postDelayed(directRun, 25_000)
        val d = DashPlayer(this, dashVideo, ch.url, !ch.drm, object : DashPlayer.Callback {
            override fun onDashPicture() {
                everPlayed = true
                hideStatus()
                h.removeCallbacks(resetRetries)
                h.postDelayed(resetRetries, 15_000)
            }
            override fun onDashSize(ratio: Float) { dashRatio = ratio; dashFit() }
            override fun onDashNoSound() {
                if (ch.drm) flash(getString(R.string.drm_nosound), 8000)
                else h.post { if (playing && dash != null && curCh?.url == ch.url) directBack(ch, "son refusé") }
            }
            override fun onDashError(f: DashPlayer.Fail, detail: String) {
                if (!playing || curCh?.url != ch.url) return
                if (!ch.drm && f == DashPlayer.Fail.PLAYER && (!everPlayed || retries > 0)) { directBack(ch, detail); return }
                stopDash(false)
                // sans licence, ou jamais lue : inutile d'insister ; sinon, flux coupé
                if (f == DashPlayer.Fail.NO_LICENSE) showStatus(getString(R.string.drm_nolic, ch.name, detail))
                else if (ch.drm && f == DashPlayer.Fail.BUSY) showStatus(getString(R.string.cannot_play, ch.name))
                else if (retries >= (if (everPlayed) 12 else if (ch.drm) 2 else 4))
                    showStatus(if (ch.drm) getString(R.string.drm_error, ch.name, detail) else getString(R.string.cannot_play, ch.name))
                else {
                    retries++
                    showStatus(getString(R.string.retrying, retries))
                    h.removeCallbacks(retryRun)
                    h.postDelayed(retryRun, 1500L * minOf(retries, 6))
                }
            }
        })
        dash = d
        applyVolume()
        d.start()
    }

    /** Ferme la chaîne chiffrée ; [back] : libVLC reprend l'écran. */
    private fun stopDash(back: Boolean = true) {
        val d = dash
        dash = null
        h.removeCallbacks(directRun)
        d?.close()
        if (!back || video.visibility == View.VISIBLE) return
        dashVideo.visibility = View.GONE
        video.visibility = View.VISIBLE
        val p = mp ?: return
        if (!viewsAttached && lifecycle.currentState.isAtLeast(androidx.lifecycle.Lifecycle.State.STARTED)) {
            p.attachViews(video, null, true, false)
            viewsAttached = true
        }
    }

    /** L'image chiffrée garde ses proportions (ou celles choisies dans Paramètres). */
    private fun dashFit() {
        if (dashVideo.visibility != View.VISIBLE) return
        val w = mainBox.width - mainBox.paddingLeft - mainBox.paddingRight
        val ht = mainBox.height - mainBox.paddingTop - mainBox.paddingBottom
        if (w <= 0 || ht <= 0) return
        val a = prefs.aspect.split(':').mapNotNull { it.toFloatOrNull() }
        val r = if (a.size == 2 && a[1] > 0) a[0] / a[1] else dashRatio
        val nw = minOf(w, Math.round(ht * r))
        val nh = minOf(ht, Math.round(w / r))
        place(dashVideo, nw, nh, Gravity.CENTER, 0, 0, 0, 0)
    }

    /** Arrête la lecture et libère le tuner ; Lecture, OK sur la chaîne ou ⋮ la relance.   (↔ StopPlayback) */
    private fun stopPlayback() {
        if (!playing) return
        playing = false
        for (r in arrayOf(retryRun, ac4Run, resetRetries)) h.removeCallbacks(r)
        mp?.stop()
        stopDash()
        Ac4.stop()
        Timeshift.stop()
        tsReset()
        hud.visibility = View.GONE
        showStatus(getString(R.string.stopped))          // gardé jusqu'à la prochaine lecture
    }

    /** Chaîne regardée juste avant celle-ci.   (↔ PlayLast) */
    private fun playLast() {
        val ch = lastCh?.let { l -> all.firstOrNull { it.url == l.url } }
        if (ch != null) playCh(ch) else flash(getString(R.string.no_last_channel))
    }

    private fun onMainEvent(ev: MediaPlayer.Event) {
        if (BuildConfig.DEBUG && ev.type != MediaPlayer.Event.TimeChanged && ev.type != MediaPlayer.Event.PositionChanged &&
            ev.type != MediaPlayer.Event.Buffering) {
            android.util.Log.i("HomeRun", "event 0x" + Integer.toHexString(ev.type) + " vout=" + ev.voutCount +
                " audio=" + mp?.audioTracks?.joinToString { "${it.id}:${it.name}" } +
                " spu=" + mp?.spuTracks?.joinToString { "${it.id}:${it.name}" } + " cur=" + mp?.audioTrack + "/" + mp?.spuTrack)
        }
        if (ac4Relay && ev.type != MediaPlayer.Event.TimeChanged && ev.type != MediaPlayer.Event.PositionChanged &&
            ev.type != MediaPlayer.Event.Buffering) {
            // relais AC-4 : tout ce que fait libVLC va au journal
            val nm = when (ev.type) {
                MediaPlayer.Event.MediaChanged -> "MediaChanged"
                MediaPlayer.Event.Opening -> "Opening"; MediaPlayer.Event.Playing -> "Playing"
                MediaPlayer.Event.Paused -> "Paused"; MediaPlayer.Event.Stopped -> "Stopped"
                MediaPlayer.Event.EndReached -> "EndReached"; MediaPlayer.Event.EncounteredError -> "EncounteredError"
                MediaPlayer.Event.Vout -> "Vout(${ev.voutCount})"; MediaPlayer.Event.ESAdded -> "ESAdded"
                MediaPlayer.Event.ESDeleted -> "ESDeleted"; MediaPlayer.Event.ESSelected -> "ESSelected"
                else -> "0x" + Integer.toHexString(ev.type)
            }
            Ac4.log("libVLC : $nm (essai $retries)")
        }
        when (ev.type) {
            MediaPlayer.Event.Opening -> mediaUp = true
            MediaPlayer.Event.Playing -> {
                mediaUp = true
                everPlayed = true
                mp?.setAudioDelay(prefs.audioDelay * 1000L)          // synchro audio (µs)
                hideStatus()
                h.removeCallbacks(resetRetries)
                h.postDelayed(resetRetries, 15_000)
                scheduleTracks()
                h.removeCallbacks(lostRun); vlcLost = 0
                if (ac4Relay) h.postDelayed(lostRun, 5000)
                h.removeCallbacks(ac4Run)
                if (!ac4Relay) h.postDelayed(ac4Run, 4000)
            }
            MediaPlayer.Event.Vout -> if (ev.voutCount > 0) { voutUp = true; everPlayed = true; hideStatus() }
            MediaPlayer.Event.ESAdded -> scheduleTracks()
            MediaPlayer.Event.EncounteredError, MediaPlayer.Event.EndReached -> if (playing) { mediaUp = false; scheduleRetry() }
            // Arrêt que personne n'a demandé (flux IPTV injoignable : libVLC abandonne sans signaler
            // d'erreur) : traité comme une erreur, donc nouvelle tentative puis message.
            MediaPlayer.Event.Stopped -> if (playing && mediaUp && !failStop) { mediaUp = false; scheduleRetry() }
        }
    }

    private val resetRetries = Runnable { retries = 0 }

    /** Image principale lue par le relais ffmpeg (son AC-4). */
    private var ac4Relay = false
    private var voutUp = false
    private var ac4Waits = 0
    private val ac4Run = Runnable { ac4Check() }

    /** Quelques secondes après le début de la lecture : image sans aucun son lisible par VLC → AC-4 ? */
    private fun ac4Check() {
        val p = mp ?: return
        val ch = curCh ?: return
        if (!playing || ac4Relay || !p.isPlaying) return
        // Premier lancement après l'installation : VLC prépare ses polices (une dizaine de secondes) avant
        // d'afficher l'image ; relancer la chaîne à ce moment-là figerait l'appli jusqu'à la fin.
        if (!voutUp && ac4Waits++ < 30) { h.postDelayed(ac4Run, 1000); return }
        val m = p.media ?: return
        val ac4 = try {
            videoCodec(m)?.let { prefs.setHevc(ch.url, it == "hevc") }       // servira si la chaîne passe dans l'encart
            Ac4.looksLikeAc4(m, ch.name)
        } finally { m.release() }
        if (!ac4) return
        Ac4.remember(this, ch.url)
        if (Ac4.direct(this, ch.url)) { flash(getString(R.string.ac4_direct)); playCh(ch, true) }
        else if (Ac4.ready(this)) {
            flash(getString(if (Ac4.hwReady(this)) R.string.ac4_device else R.string.ac4_converting))
            playCh(ch, true)
        } else flash(getString(if (Ac4.binary(this) == null) R.string.ac4_unreadable_nobin else R.string.ac4_unreadable), 8000)
    }
    private val retryRun = Runnable { if (playing) curCh?.let { playCh(it, true) } }

    /** Image reçue depuis le zapping ; média ouvert (un arrêt inattendu est alors une panne) ; arrêt voulu après échec. */
    private var everPlayed = false
    private var mediaUp = false
    private var failStop = false

    /** Chaîne IPTV (pas un tuner HDHomeRun) qui n'a encore donné aucune image : flux sans doute mort ou géo-bloqué. */
    private fun deadIptv() = !everPlayed && curCh?.let { !Iptv.isTuner(it.url) } == true

    /** Relais AC-4 en échec : la cause donnée par ffmpeg (gardée pendant les nouvelles tentatives). */
    private fun ac4Why(): String? = if (ac4Relay) Ac4.failText() else null

    /** Le flux a coupé : nouvelle tentative (délai croissant). */
    private fun scheduleRetry() {
        h.removeCallbacks(retryRun)
        val dead = deadIptv()
        if (retries >= (if (dead) 0 else 12)) {
            // lecteur arrêté : plus d'image figée sous le message
            failStop = true
            mp?.stop()
            val msg = if (dead) getString(R.string.iptv_dead) else getString(R.string.cannot_play, curCh?.name ?: "")
            showStatus(ac4Why()?.let { "$it\n$msg" } ?: msg)
            return
        }
        retries++
        val msg = getString(R.string.retrying, retries)
        showStatus(ac4Why()?.let { "$it\n$msg" } ?: msg)
        h.postDelayed(retryRun, 1500L * minOf(retries, 6))
    }

    private val tracksRun = Runnable {
        Tracks.applyPrefs(this, mp, !soundOnPip)
        Tracks.applyPrefs(this, pip, soundOnPip)
    }
    private fun scheduleTracks() { h.removeCallbacks(tracksRun); h.postDelayed(tracksRun, 600) }

    private fun applyVolume() {
        val v = if (muted) 0 else prefs.volume
        mp?.setVolume(if (soundOnPip) 0 else v)
        pip?.setVolume(if (soundOnPip) v else 0)
        dash?.volume = if (soundOnPip) 0f else v / 100f
        btnMute.text = getString(if (muted) R.string.btn_muted else R.string.btn_sound)
    }

    private fun changeVolume(delta: Int) {
        muted = false
        prefs.volume = (prefs.volume + delta).coerceIn(0, 150)
        vol.progress = prefs.volume
        applyVolume()
        flash(getString(R.string.volume_pct, prefs.volume))
    }

    // ------------------------------------------------------------------ image dans l'image (encart)

    private fun layoutPip() {
        findViewById<View>(R.id.root).addOnLayoutChangeListener { v, _, _, _, _, _, _, _, _ ->
            val i = safe
            val m = (16 * resources.displayMetrics.density).toInt()
            if (sideOn) {
                // deux 16:9 qui se touchent au milieu de l'écran : côte à côte, ou l'une sur l'autre si l'écran est debout
                val e = (2 * resources.displayMetrics.density).toInt()
                val aw = v.width - i.left - i.right
                val ah = v.height
                val tall = ah > aw
                var w = if (tall) aw else aw / 2
                var bh = (w - 2 * e) * 9 / 16 + 2 * e
                val maxH = if (tall) (ah - i.top - i.bottom) / 2 else ah
                if (bh > maxH) { bh = maxH; w = (bh - 2 * e) * 16 / 9 + 2 * e }
                val x = i.left + aw / 2
                if (tall) {
                    place(mainBox, w, bh, Gravity.TOP or Gravity.START, x - w / 2, ah / 2 - bh, 0, 0)
                    place(pipBox, w, bh, Gravity.TOP or Gravity.START, x - w / 2, ah / 2, 0, 0)
                } else {
                    place(mainBox, w, bh, Gravity.TOP or Gravity.START, x - w, (ah - bh) / 2, 0, 0)
                    place(pipBox, w, bh, Gravity.TOP or Gravity.START, x, (ah - bh) / 2, 0, 0)
                }
            } else {
                val w = (v.width * prefs.pipPct / 100f).toInt().coerceAtLeast(160)
                val corner = prefs.sp.getInt("pip_corner", 3)
                val g = (if (corner % 2 == 0) Gravity.START else Gravity.END) or (if (corner < 2) Gravity.TOP else Gravity.BOTTOM)
                place(mainBox, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT, Gravity.TOP or Gravity.START, 0, 0, 0, 0)
                place(pipBox, w, w * 9 / 16, g, m + i.left, m + i.top, m + i.right, m + i.bottom)
            }
        }
    }

    /** Marges à garder libres (encoche, barres système). */
    private var safe = androidx.core.graphics.Insets.NONE

    /** Taille et place d'une image, si elles ont changé (appelé pendant la mise en page : appliqué juste après). */
    private fun place(v: View, w: Int, ht: Int, g: Int, l: Int, t: Int, r: Int, b: Int) {
        val lp = v.layoutParams as FrameLayout.LayoutParams
        if (lp.width == w && lp.height == ht && lp.gravity == g && lp.leftMargin == l && lp.topMargin == t && lp.rightMargin == r && lp.bottomMargin == b) return
        lp.width = w; lp.height = ht; lp.gravity = g
        lp.setMargins(l, t, r, b)
        v.post { v.layoutParams = lp }
    }

    /** Deux images de même taille, au lieu de l'encart. */
    private val sideOn get() = pip != null && prefs.pipSide

    /** Encart <-> côte à côte : nouvelle place et liseré des images. */
    private fun sideLayout() {
        updatePipBorder()
        findViewById<View>(R.id.root).requestLayout()
    }

    /** J, bouton ou menu : côte à côte, ou retour à l'encart.  PIP fermé : l'ouvre ainsi.   (↔ SideToggle) */
    private fun toggleSide() {
        if (channels.isEmpty() || inSystemPip) return
        val ch = pipCh
        if (pip == null || ch == null) {
            val last = channels.firstOrNull { it.url == prefs.pipLast && it.url != curCh?.url && !it.drm }
            if (curCh?.drm == true) { flash(getString(R.string.drm_nopip)); return }
            val i = channels.indexOfFirst { it.url == curCh?.url }
            val next = last ?: (1..channels.size).map { channels[(i + it) % channels.size] }.firstOrNull { !it.drm } ?: return
            prefs.pipSide = true
            startPip(next)
            return
        }
        prefs.pipSide = !prefs.pipSide
        sideLayout()
        if (!pipHw) startPip(ch)                  // décodage complet (côte à côte) ou allégé (encart)
        flash(getString(if (prefs.pipSide) R.string.side_on else R.string.pip_title))
    }

    /** Garde panneau, barre de commandes et encart hors de l'encoche et des barres système. */
    private fun applySafeInsets() {
        val base = (16 * resources.displayMetrics.density).toInt()
        androidx.core.view.ViewCompat.setOnApplyWindowInsetsListener(findViewById(R.id.root)) { _, wi ->
            val i = wi.getInsetsIgnoringVisibility(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
            panel.setPadding(i.left, i.top, 0, 0)
            controls.setPadding(i.left, 0, i.right, i.bottom)
            safe = i                                             // encart et côte à côte : voir layoutPip
            (hud.layoutParams as FrameLayout.LayoutParams).setMargins(base + 8 + i.left, base + 8 + i.top, base, base)
            (recIndicator.layoutParams as FrameLayout.LayoutParams).setMargins(base, base + i.top, base + i.right, base)
            findViewById<View>(R.id.root).requestLayout()
            wi
        }
    }

    private fun startPip(ch: Channel) {
        if (ch.drm || curCh?.drm == true) { flash(getString(R.string.drm_nopip)); return }
        val lib = App.libVLCPip(this)
        var p = pip
        if (p == null) {
            p = MediaPlayer(lib)
            // SurfaceView placée au-dessus de l'image principale (moins coûteux qu'une TextureView).
            val sid = resources.getIdentifier("surface_video", "id", packageName)
            if (sid != 0) pipVideo.findViewById<android.view.SurfaceView>(sid)?.setZOrderMediaOverlay(true)
            p.setUseOrientationFromBounds(true)
            p.attachViews(pipVideo, null, false, false)
            p.setEventListener { ev ->
                when (ev.type) {
                    MediaPlayer.Event.Playing -> {
                        pipRetries = 0
                        h.removeCallbacks(pipCodecRun)
                        pipCodecTries = 0; pipSoundTries = 0
                        h.post(pipCodecRun)
                        scheduleTracks()
                    }
                    MediaPlayer.Event.ESAdded -> scheduleTracks()
                    MediaPlayer.Event.EncounteredError, MediaPlayer.Event.EndReached ->
                        if (pip != null && pipRetries++ < 8) h.postDelayed({ if (pip != null) pipCh?.let { c -> startPip(c) } }, 2000)
                }
            }
            pip = p
        }
        pipCh = ch
        prefs.pipOn = true
        prefs.pipLast = ch.url
        // Deux décodeurs vidéo matériels à la fois : image verte ou saccades sur les puces Amlogic, surtout avec
        // l'image entrelacée des chaînes ATSC 1.0.  Là, l'encart est décodé par le processeur ; sauf en HEVC
        // (ATSC 3.0), trop lourd pour lui et bien affiché par ces puces.
        pipHw = prefs.hwDecoding && when (prefs.pipDecoding) {
            "hw" -> true; "sw" -> false
            else -> !Codecs.amlogic || prefs.isHevc(ch.url) || Ac4.known(this, ch.url)
        }
        h.removeCallbacks(pipCodecRun)
        Ac4.log("PIP « ${ch.name} » : décodage ${if (pipHw) "matériel" else "logiciel"} (réglage ${prefs.pipDecoding})")
        // Son AC-4 : converti seulement si c'est cette image qu'on écoute (sinon rien à décoder)
        val relay = if (soundOnPip) Ac4.playUrl(this, ch.url, ch.name, Ac4.pip) else { Ac4.stop(Ac4.pip); null }
        pipRelay = relay != null
        val m = newMedia(relay ?: ch.url, pipHw, lib)
        // petite image : on allège le décodage (filtre anti-blocs sauté)
        if (!prefs.pipSide) m.addOption(":avcodec-skiploopfilter=4")
        p.media = m
        m.release()
        p.play()
        pipBox.visibility = View.VISIBLE
        pipLabel.text = ch.label
        pipName.text = "${ch.label} ▾"
        applyVolume()
        sideLayout()
        refreshBadges()
        cpuFrom = 0
        h.removeCallbacks(cpuRun)
        h.postDelayed(cpuRun, 20_000)
    }

    private var pipHw = true
    private var pipCodecTries = 0
    /** Seconde image lue par le relais (son AC-4 converti). */
    private var pipRelay = false

    /** Le son vient d'être donné à la seconde image et il est en AC-4 : elle est relue par le relais. */
    private fun pipAc4() {
        val ch = pipCh ?: return
        if (pip == null || !soundOnPip || pipRelay || !Ac4.known(this, ch.url)) return
        if (Ac4.ready(this, Ac4.pip)) {
            flash(getString(if (Ac4.hwReady(this, Ac4.pip)) R.string.ac4_device else R.string.ac4_converting))
            startPip(ch)
        } else flash(getString(if (Ac4.binary(this) == null) R.string.ac4_unreadable_nobin else R.string.ac4_unreadable), 8000)
    }

    private var pipSoundTries = 0

    /** Codec de l'image (« hevc », « h264 », « mpgv »…), null s'il n'est pas encore connu. */
    private fun videoCodec(m: IMedia): String? = (0 until m.trackCount).firstNotNullOfOrNull { i ->
        m.getTrack(i)?.takeIf { it.type == IMedia.Track.Type.Video }?.let { Ac4.fccName(it.fourcc) }
    }

    /** Charge du processeur avec deux images, mesurée sur 10 s : pour le journal (100 % = un cœur occupé). */
    private var cpuFrom = 0L
    private var cpuApp = 0L
    private var cpuFf = 0L
    /** Relais AC-4 : sons que libVLC a reçus trop tard et jetés (l'autre cause possible d'une coupure). */
    private var vlcLost = 0
    private val lostRun: Runnable = object : Runnable {
        override fun run() {
            if (!ac4Relay) return
            mp?.media?.let { m ->
                val s = m.stats; m.release()
                if (s != null) {
                    if (s.lostAbuffers > vlcLost) Ac4.log("  ! libVLC a jeté ${s.lostAbuffers - vlcLost} morceau(x) de son arrivé(s) trop tard")
                    vlcLost = s.lostAbuffers
                }
            }
            h.postDelayed(this, 5000)
        }
    }

    private val cpuRun: Runnable = Runnable {
        if (pip == null) return@Runnable
        val now = android.os.SystemClock.elapsedRealtime()
        val app = android.os.Process.getElapsedCpuTime()
        val ff = Ac4.ffCpuMs()
        if (cpuFrom == 0L) {
            cpuFrom = now; cpuApp = app; cpuFf = ff ?: 0
            h.postDelayed(cpuRun, 10_000)
        } else {
            val dt = (now - cpuFrom).coerceAtLeast(1)
            Ac4.log("processeur, ${if (sideOn) "côte à côte" else "encart"} : appli ${(app - cpuApp) * 100 / dt} %, conversion du son " +
                (if (ff != null && ff >= cpuFf) "${(ff - cpuFf) * 100 / dt} %" else "aucune") +
                " (100 % = un cœur sur ${Runtime.getRuntime().availableProcessors()}) ; « ${pipCh?.name} » en décodage ${if (pipHw) "matériel" else "logiciel"}")
        }
    }

    /**
     * Codec de l'encart, dès que le lecteur annonce une piste vidéo (certaines chaînes mettent plusieurs secondes).
     * HEVC décodé par le processeur : on passe au décodeur matériel.  Le média garde la première liste de pistes
     * qu'on lui demande : ne pas la lire avant.
     */
    private val pipCodecRun: Runnable = Runnable {
        val ch = pipCh ?: return@Runnable
        val p = pip ?: return@Runnable
        if (p.videoTracksCount <= 0) {
            if (pipCodecTries++ < 100) h.postDelayed(pipCodecRun, 300)
            return@Runnable
        }
        // le son arrive parfois après l'image : 3 s de plus avant de conclure qu'il n'y en a pas de lisible
        if (!pipRelay && !Ac4.known(this, ch.url) && p.audioTracksCount <= 0 && pipSoundTries++ < 10) {
            h.postDelayed(pipCodecRun, 300)
            return@Runnable
        }
        val m = p.media ?: return@Runnable
        val codec = try {
            if (!pipRelay && !Ac4.known(this, ch.url) && Ac4.looksLikeAc4(m, ch.name)) Ac4.remember(this, ch.url)
            videoCodec(m)
        } finally { m.release() }
        if (codec == null) { pipAc4(); return@Runnable }
        val hevc = codec == "hevc"
        prefs.setHevc(ch.url, hevc)
        Ac4.log("PIP « ${ch.name} » : image $codec")
        // plus en HEVC, ou repéré maintenant : le décodeur qui convient
        val want = hevc || Ac4.known(this, ch.url)
        if (Codecs.amlogic && prefs.hwDecoding && prefs.pipDecoding == "auto" && want != pipHw) startPip(ch) else pipAc4()
    }

    /** Encart laissé ouvert : rouvert au démarrage et au retour dans l'appli.   (↔ PipResume) */
    private fun resumePip() {
        if (pip != null || !prefs.pipOn || !playing || inSystemPip) return
        val ch = channels.firstOrNull { it.url == prefs.pipLast } ?: return
        if (ch.url != curCh?.url && !ch.drm && curCh?.drm != true) startPip(ch)
    }

    /** Fermé par l'utilisateur : il ne sera pas rouvert au prochain démarrage. */
    private fun closePip() { prefs.pipOn = false; if (stopPip()) mainBackToHw() }

    /** La seconde image avait pris le décodeur AC-4 : la principale le reprend, au lieu de rester sur ffmpeg. */
    private fun mainBackToHw() {
        val ch = curCh ?: return
        if (!playing || !ac4Relay || !Ac4.hwReady(this)) return
        Ac4.log("seconde image fermée : l'image principale reprend le décodeur de l'appareil")
        playCh(ch, true)
    }

    /** Repères « TV » et « PIP » de la liste. */
    private fun refreshBadges() { adapter.notifyItemRangeChanged(0, channels.size, "badge") }

    /** Ferme la seconde image ; vrai si la principale peut reprendre le décodeur AC-4 de l'appareil. */
    private fun stopPip(): Boolean {
        val p = pip ?: return false
        pip = null
        h.removeCallbacks(pipCodecRun)
        h.removeCallbacks(cpuRun)
        p.setEventListener(null)
        p.stop()
        p.detachViews()
        p.release()
        Ac4.stop(Ac4.pip); pipRelay = false
        pipCh = null
        if (soundOnPip) { soundOnPip = false; applyVolume(); tracksRun.run() }
        pipBox.visibility = View.GONE
        sideLayout()
        refreshBadges()
        return Ac4.pipClosed()
    }

    /** Le son suit l'image touchée. */
    private fun setSound(onPip: Boolean) {
        if (onPip && pip == null) return
        soundOnPip = onPip
        applyVolume()
        updatePipBorder()
        refreshBadges()
        tracksRun.run()
        flash(if (sideOn) sideSound(onPip) else getString(if (onPip) R.string.pip_sound_pip else R.string.pip_sound_main))
        if (onPip) pipAc4()
    }

    /** « Son : image de droite » ; la chaîne quand les images sont l'une sur l'autre (écran debout). */
    private fun sideSound(onPip: Boolean): String {
        val root = findViewById<View>(R.id.root)
        return if (root.height > root.width) "♪ " + ((if (onPip) pipCh else curCh)?.label ?: "")
        else getString(if (onPip) R.string.side_sound_right else R.string.side_sound_left)
    }

    private fun updatePipBorder() {
        pipBox.setBackgroundResource(if (soundOnPip) R.drawable.pip_border_active else R.drawable.pip_border)
        val e = if (sideOn) (2 * resources.displayMetrics.density).toInt() else 0
        if (sideOn) mainBox.setBackgroundResource(if (soundOnPip) R.drawable.pip_border else R.drawable.pip_border_active)
        else mainBox.background = null
        mainBox.setPadding(e, e, e, e)
    }

    private fun swapPip() {
        if (pip == null) return
        val a = curCh ?: return
        val b = pipCh ?: return
        if (pipRelay) { pip?.stop(); Ac4.stop(Ac4.pip) }          // rend le décodeur AC-4 à l'image principale
        playCh(b)
        startPip(a)
    }

    // ---- encart au doigt ou à la souris : barre de chaînes et déplacement ----

    private lateinit var pipBar: View
    private lateinit var pipName: TextView
    private val pipBarOff = Runnable { pipBar.visibility = View.GONE; pipLabel.visibility = View.VISIBLE }

    /** Montre « ◀ chaîne ▾ ▶ » en bas de l'encart, pendant 4 s. */
    private fun pipBarWake() {
        if (pip == null || inSystemPip) return
        h.removeCallbacks(pipBarOff)
        h.postDelayed(pipBarOff, 4000)
        pipBar.visibility = View.VISIBLE
        pipLabel.visibility = View.GONE                        // le nom est dans la barre
    }

    /** Chaîne précédente ou suivante dans l'encart, sans toucher au son ; celle de l'image principale est sautée.   (↔ PipZap) */
    private fun zapPip(d: Int) {
        if (pip == null || channels.isEmpty()) return
        val n = channels.size
        var i = channels.indexOfFirst { it.url == pipCh?.url }
        if (i < 0) i = if (d > 0) -1 else 0
        for (k in 0 until n) {
            i = (i + d + n) % n
            if (channels[i].url != curCh?.url && !channels[i].drm) break
        }
        if (channels[i].url != pipCh?.url) startPip(channels[i])
    }

    /** Toucher : le son ; appui long : le menu ; tirer : l'encart suit le doigt et se cale dans le coin le plus proche.   (↔ PipDrag, PipDrop) */
    @SuppressLint("ClickableViewAccessibility")
    private fun setupPipTouch() {
        pipBar = findViewById(R.id.pipBar)
        pipName = findViewById(R.id.pipName)
        findViewById<View>(R.id.pipPrev).setOnClickListener { pipBarWake(); zapPip(-1) }
        findViewById<View>(R.id.pipNext).setOnClickListener { pipBarWake(); zapPip(1) }
        pipName.setOnClickListener { chooseChannel(getString(R.string.pip_choose)) { startPip(channels[it]) } }
        pipLabel.setOnClickListener { pipBarWake() }           // la barre, sans changer le son
        val t = findViewById<View>(R.id.pipTouch)
        t.setOnClickListener { setSound(true) }
        t.setOnLongClickListener { pipMenu(); true }
        t.setOnHoverListener { _, _ -> pipBarWake(); false }
        val slop = android.view.ViewConfiguration.get(this).scaledTouchSlop
        var x0 = 0f
        var y0 = 0f
        var drag = false
        t.setOnTouchListener { v, e ->
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { x0 = e.rawX; y0 = e.rawY; drag = false; pipBarWake(); false }
                MotionEvent.ACTION_MOVE -> {
                    val dx = e.rawX - x0
                    val dy = e.rawY - y0
                    if (!drag && !sideOn && (abs(dx) > slop || abs(dy) > slop)) {
                        drag = true
                        val c = MotionEvent.obtain(e).apply { action = MotionEvent.ACTION_CANCEL }
                        v.onTouchEvent(c)                      // ni clic ni appui long
                        c.recycle()
                    }
                    if (drag) {
                        val root = findViewById<View>(R.id.root)
                        pipBox.translationX = dx.coerceIn(-pipBox.left.toFloat(), (root.width - pipBox.right).toFloat().coerceAtLeast(-pipBox.left.toFloat()))
                        pipBox.translationY = dy.coerceIn(-pipBox.top.toFloat(), (root.height - pipBox.bottom).toFloat().coerceAtLeast(-pipBox.top.toFloat()))
                    }
                    drag
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    if (drag) dropPip(e.actionMasked == MotionEvent.ACTION_UP)
                    drag.also { drag = false }
                }
                else -> drag
            }
        }
    }

    private fun dropPip(save: Boolean) {
        val root = findViewById<View>(R.id.root)
        val right = pipBox.x + pipBox.width / 2f > root.width / 2f
        val bottom = pipBox.y + pipBox.height / 2f > root.height / 2f
        if (save) prefs.sp.edit().putInt("pip_corner", (if (right) 1 else 0) or (if (bottom) 2 else 0)).apply()
        root.requestLayout()
        pipBox.post { pipBox.post { pipBox.translationX = 0f; pipBox.translationY = 0f } }   // après la nouvelle place
    }

    private fun pipMenu() {
        if (channels.isEmpty()) return
        if (curCh?.drm == true) { flash(getString(R.string.drm_nopip)); return }
        if (pip == null) { chooseChannel(getString(R.string.pip_choose)) { startPip(channels[it]) }; return }
        val items = ArrayList<Pair<String, () -> Unit>>()
        items += getString(R.string.pip_change) to { chooseChannel(getString(R.string.pip_choose)) { startPip(channels[it]) } }
        items += getString(R.string.pip_swap) to { swapPip() }
        val snd = if (sideOn) sideSound(!soundOnPip)
            else getString(if (soundOnPip) R.string.pip_sound_to_main else R.string.pip_sound_to_pip)
        items += snd to { setSound(!soundOnPip) }
        items += getString(if (sideOn) R.string.side_off else R.string.side_on) to { toggleSide() }
        if (!sideOn) items += getString(R.string.pip_move) to {
            prefs.sp.edit().putInt("pip_corner", (prefs.sp.getInt("pip_corner", 3) + 1) % 4).apply()
            findViewById<View>(R.id.root).requestLayout()
        }
        items += getString(R.string.pip_close) to { closePip() }
        AlertDialog.Builder(this).setTitle(R.string.pip_title)
            .setItems(items.map { it.first }.toTypedArray()) { _, w -> items[w].second() }.show()
    }

    /** Chaîne de l'encart : les chaînes chiffrées n'y sont pas proposées. */
    private fun chooseChannel(title: String, cb: (Int) -> Unit) {
        val l = channels.indices.filter { !channels[it].drm }
        AlertDialog.Builder(this).setTitle(title)
            .setItems(l.map { channels[it].label }.toTypedArray()) { _, w -> cb(l[w]) }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    // ------------------------------------------------------------------ playlist, guide, mises à jour

    private var autoDetected = false
    /** Chaîne demandée (guide) avant que la playlist soit lue : lancée même sans lecture automatique. */
    private var wanted = false
    private var switching = false

    /** Playlist chargée : numéro et adresse (un changement dans Paramètres la recharge). */
    private fun loadKey() = "${prefs.plCur}|${prefs.playlistUrl}|${prefs.showDrm}"

    private fun loadPlaylist() {
        val url = prefs.playlistUrl
        loadedUrl = loadKey()
        val go = playing || stoppedByLifecycle || switching      // déjà en train de regarder : la lecture continue
        switching = false
        updatePlaylistButton()
        if (url.isEmpty()) {             // emplacement vide choisi dans Paramètres
            rawAll = emptyList(); all = emptyList(); groups = emptyList(); curCh = null; applyFilter(false)
            showStatus(getString(R.string.playlist_empty)); showUi(false); return
        }
        showStatus(getString(R.string.loading_playlist))
        lifecycleScope.launch {
            val res = withContext(Dispatchers.IO) { runCatching { Playlist.loadFull(url, prefs.showDrm).also { l -> if (l.channels.any { it.drm }) AtscDrm.probe() } } }
            res.onSuccess { pl ->
                if (loadedUrl != loadKey()) return@onSuccess        // autre playlist choisie entre-temps
                rawAll = pl.channels
                all = ChEdit.apply(rawAll, ChEdit.load(this@MainActivity))
                plTvg = pl.tvg
                groups = Iptv.groups(all)
                curCh = null
                applyFilter(false)
                if (all.isEmpty()) { showStatus(getString(R.string.playlist_empty)); showUi(true); return@onSuccess }
                hideStatus()
                val last = if (prefs.resume) all.firstOrNull { it.url == prefs.lastChannel } else null
                val first = last ?: channels.firstOrNull() ?: all.first()
                if (prefs.autoplay || go || wanted) { playCh(first); resumePip() }
                else {                                   // seulement sélectionnée dans la liste
                    cur = channels.indexOf(first)
                    showUi(true)
                    cur = -1
                }
                wanted = false
                refreshGuide(true)
                checkFirmware()
            }.onFailure { e ->
                // Adresse par défaut injoignable (le HDHomeRun a une autre IP) : détection automatique, une fois.
                if (url == Prefs.DEFAULT_URL && !autoDetected) {
                    autoDetected = true
                    showStatus(getString(R.string.disc_searching))
                    val found = withContext(Dispatchers.IO) { Discover.find() }
                    if (found.isNotEmpty()) {
                        hideStatus()
                        DiscoverUi.show(this@MainActivity, found) { t -> flash(DiscoverUi.adopt(this@MainActivity, t)); loadPlaylist() }
                        return@launch
                    }
                }
                showStatus(getString(R.string.playlist_error, e.message ?: e.javaClass.simpleName))
                showUi(false)
            }
        }
    }

    private var shownWeb = false

    /** Recalcule la liste affichée (groupe choisi, liens web) ; garde la chaîne en cours. */
    private fun applyFilter(playIfNone: Boolean = true) {
        shownWeb = prefs.showWeb
        curCh = curCh?.let { c -> all.firstOrNull { it.url == c.url } ?: c }
        val g = Iptv.pick(all, groups, prefs.group, java.util.Locale.getDefault().country, shownWeb)
        if (g != prefs.group && groups.isNotEmpty()) prefs.group = g
        channels = Iptv.visible(all, groups, g, shownWeb)
        cur = curCh?.let { channels.indexOf(it) } ?: -1
        if (groups.isEmpty()) btnGroup.visibility = View.GONE
        else {
            btnGroup.visibility = View.VISIBLE
            btnGroup.text = groupLabel(g) + "  ▾"
        }
        adapter.setCurrent(cur)
        adapter.notifyDataSetChanged()
        if (playIfNone && curCh == null) channels.firstOrNull()?.let { playCh(it) }
    }

    // ---- chaînes renommées, masquées, réordonnées (ChEdit.kt)

    private var editSeen = System.currentTimeMillis()

    private fun reapplyEdits() {
        editSeen = System.currentTimeMillis()
        all = ChEdit.apply(rawAll, ChEdit.load(this))
        groups = Iptv.groups(all)
        applyFilter(false)
        Guide.map(all)
    }

    private fun renameChannel(ch: Channel) {
        val ed = android.widget.EditText(this).apply { setText(ch.name); setSelectAllOnFocus(true); isSingleLine = true }
        val pad = (20 * resources.displayMetrics.density).toInt()
        val box = FrameLayout(this).apply { setPadding(pad, pad / 2, pad, 0); addView(ed) }
        AlertDialog.Builder(this).setTitle(R.string.ch_rename).setMessage(getString(R.string.ch_orig, ch.orig)).setView(box)
            .setPositiveButton(android.R.string.ok) { _, _ -> ChEdit.rename(this, ch, ed.text.toString()); reapplyEdits() }
            .setNeutralButton(R.string.ch_orig_btn) { _, _ -> ChEdit.rename(this, ch, ""); reapplyEdits() }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    private fun groupLabel(g: String): String {
        val (cnt, n) = Iptv.counts(all, prefs.showWeb)
        return if (g.isEmpty() || g == Iptv.ALL) getString(R.string.grp_all, n)
        else "${if (g == Iptv.NONE) getString(R.string.grp_none) else g} (${cnt[g] ?: 0})"
    }

    /** Menu des groupes (« Toutes les chaînes (2190) », « France (33) »…) ; choix mémorisé. */
    private fun groupMenu() {
        if (groups.isEmpty()) return
        val keys = listOf(Iptv.ALL) + groups
        val sel = keys.indexOf(prefs.group.ifEmpty { Iptv.ALL }).coerceAtLeast(0)
        AlertDialog.Builder(this).setTitle(R.string.channels)
            .setSingleChoiceItems(keys.map { groupLabel(it) }.toTypedArray(), sel) { d, w ->
                prefs.group = keys[w]
                applyFilter()
                d.dismiss()
                showUi(true)
            }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    // ---- pause en différé (↔ TsOnPause, TsTick, TsLive de src/timeshift.h)

    private var tsOn = false
    private var recSeen = emptyList<RecordService.Rec>()   // enregistrements déjà vus (départ / fin d'un enregistrement de la chaîne regardée)
    private var tsBase = 0L                 // différé cumulé (ms)
    private var tsPauseAt = 0L              // début de la pause en cours (elapsedRealtime ; 0 = pas en pause)
    private fun now() = android.os.SystemClock.elapsedRealtime()
    private fun tsDelay(): Long = if (!tsOn) 0 else tsBase + if (tsPauseAt > 0) now() - tsPauseAt else 0

    /** Pause / reprise de l'image principale (avec l'option : le direct est gardé, jusqu'à 30 min). */
    private fun togglePause() {
        val p = mp ?: return
        if (!playing) { curCh?.let { playCh(it) }; return }       // après un arrêt
        if (!tsOn) { showHud(); return }
        if (tsPauseAt > 0) {
            tsBase = minOf(Timeshift.MAX_DELAY_MS, tsBase + now() - tsPauseAt); tsPauseAt = 0
            p.play()
        } else {
            tsPauseAt = now()
            p.pause()
        }
        tsUpdate()
    }

    /** Retour au direct : nouvelle connexion, donc nouveau flux et segments effacés. */
    private fun tsLive() {
        if (!tsOn || (tsPauseAt == 0L && tsDelay() < 1000)) return
        curCh?.let { playCh(it) }
        flash(getString(R.string.ts_live))
    }

    private fun tsReset() { tsOn = false; tsBase = 0; tsPauseAt = 0; tsUpdate() }

    private val tsTick = Runnable { tsUpdate() }

    /** Compteur, bouton pause, limite de 30 min ; toutes les 500 ms pendant une pause ou un différé. */
    private fun tsUpdate() {
        h.removeCallbacks(tsTick)
        btnPause.visibility = if (prefs.timeshift || tsOn) View.VISIBLE else View.GONE
        val paused = tsPauseAt > 0
        btnPause.text = getString(if (paused) R.string.btn_play else R.string.btn_pause)
        if (paused && tsDelay() >= Timeshift.MAX_DELAY_MS) {
            tsBase = Timeshift.MAX_DELAY_MS; tsPauseAt = 0
            mp?.play()
            flash(getString(R.string.ts_max))
            btnPause.text = getString(R.string.btn_pause)
        }
        val d = tsDelay()
        val show = tsOn && (tsPauseAt > 0 || d >= 1000) && !inSystemPip
        if (!show) { tsBadge.visibility = View.GONE; return }
        tsBadge.text = getString(if (tsPauseAt > 0) R.string.ts_paused else R.string.ts_delay, Timeshift.fmt(d))
        tsBadge.setBackgroundColor(if (tsPauseAt > 0) 0xE6101116.toInt() else 0xE6964600.toInt())
        tsBadge.visibility = View.VISIBLE
        h.postDelayed(tsTick, 500)
    }

    // ---- 5 playlists mémorisées (↔ PlSwitch / PlFillCombo de src/vlcmaster.c)

    /** Bouton des playlists au-dessus de la liste, montré s'il y en a au moins deux. */
    private fun updatePlaylistButton() {
        if (prefs.plCount < 2) { btnPlaylist.visibility = View.GONE; return }
        btnPlaylist.visibility = View.VISIBLE
        btnPlaylist.text = prefs.plLabel(prefs.plCur, getString(R.string.pl_empty)) + "  ▾"
    }

    private fun playlistMenu() {
        val idx = (0 until Prefs.NPL).filter { prefs.plUrl(it).isNotEmpty() || it == prefs.plCur }
        val empty = getString(R.string.pl_empty)
        AlertDialog.Builder(this).setTitle(R.string.set_pl)
            .setSingleChoiceItems(idx.map { prefs.plLabel(it, empty) }.toTypedArray(), idx.indexOf(prefs.plCur)) { d, w ->
                d.dismiss()
                switchPlaylist(idx[w])
            }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    /** Passe à la playlist i : ses chaînes, son guide et sa dernière chaîne. */
    private fun switchPlaylist(i: Int) {
        if (i == prefs.plCur || i !in 0 until Prefs.NPL) return
        switching = playing
        stopPip()                       // les chaînes de l'autre playlist ne sont plus dans la liste
        playing = false
        h.removeCallbacks(retryRun)
        mp?.stop()
        stopDash()
        Ac4.stop()
        prefs.plCur = i
        plTvg = ""
        loadPlaylist()
        flash(prefs.plLabel(i, getString(R.string.pl_empty)))
    }

    private var guideLoading = false
    private fun refreshGuide(force: Boolean) {
        if (!prefs.showGuide || guideLoading || all.isEmpty()) return
        val base = prefs.tunerBase
        val src = Guide.xmlSrc(prefs, plTvg)
        val key = Guide.keyFor(src, base)
        if (!force && !Guide.stale(key)) { if (Guide.key == key) Guide.map(all); return }
        guideLoading = true
        val list = all
        lifecycleScope.launch {
            val r = withContext(Dispatchers.IO) { runCatching { Guide.load(base, src); Guide.map(list) } }
            guideLoading = false
            if (r.isSuccess) {
                adapter.notifyDataSetChanged(); if (hud.visibility == View.VISIBLE) fillHud()
                if (Guide.xml != null) flash(getString(R.string.xmltv_linked, Guide.linked))
            }
        }
    }

    private val minuteTick = object : Runnable {
        override fun run() {
            adapter.notifyDataSetChanged()
            refreshGuide(false)
            h.postDelayed(this, 60_000)
        }
    }

    private fun checkFirmware() {
        if (firmwareTold) return
        val base = prefs.tunerBase
        lifecycleScope.launch {
            val up = withContext(Dispatchers.IO) {
                runCatching { JSONObject(Net.get("$base/discover.json")).optString("UpgradeAvailable", "") }.getOrDefault("")
            }
            if (up.isNotEmpty()) { firmwareTold = true; flash(getString(R.string.firmware_available, up)) }
        }
    }

    private fun checkUpdate() {
        lifecycleScope.launch {
            val info = withContext(Dispatchers.IO) { runCatching { Updater.check() }.getOrNull() } ?: return@launch
            if (!info.newer || info.apkUrl == null || prefs.skippedVersion == info.version) return@launch
            updBanner.text = getString(R.string.update_banner, info.version)
            updBanner.visibility = View.VISIBLE
            updBanner.setOnClickListener {
                startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(info.apkUrl)))
            }
            updBanner.setOnLongClickListener {
                prefs.skippedVersion = info.version
                updBanner.visibility = View.GONE
                true
            }
        }
    }

    // ------------------------------------------------------------------ interface

    private fun setupButtons() {
        findViewById<Button>(R.id.btnList).setOnClickListener { togglePanel() }
        findViewById<Button>(R.id.btnPrev).setOnClickListener { zap(-1) }
        findViewById<Button>(R.id.btnNext).setOnClickListener { zap(1) }
        btnPause.setOnClickListener { togglePause(); bumpUi() }
        btnMute.setOnClickListener { muted = !muted; applyVolume(); flash(getString(if (muted) R.string.muted else R.string.unmuted)) }
        vol.progress = prefs.volume
        vol.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(s: SeekBar?, v: Int, fromUser: Boolean) {
                if (!fromUser) return
                muted = false; prefs.volume = v; applyVolume(); bumpUi()
            }
            override fun onStartTrackingTouch(s: SeekBar?) {}
            override fun onStopTrackingTouch(s: SeekBar?) {}
        })
        findViewById<Button>(R.id.btnGuide).setOnClickListener { openGuide() }
        findViewById<Button>(R.id.btnLang).setOnClickListener { langMenu() }
        findViewById<Button>(R.id.btnRec).setOnClickListener { recMenu() }
        findViewById<Button>(R.id.btnPip).setOnClickListener { pipMenu() }
        findViewById<Button>(R.id.btnSide).setOnClickListener { toggleSide() }
        findViewById<Button>(R.id.btnRecs).setOnClickListener { startActivity(Intent(this, RecordingsActivity::class.java)) }
        findViewById<Button>(R.id.btnFull).setOnClickListener { hideUi() }
        findViewById<Button>(R.id.btnSleep).setOnClickListener { sleepMenu() }
        findViewById<Button>(R.id.sleepMore).setOnClickListener { sleepMore() }
        findViewById<Button>(R.id.sleepCancel).setOnClickListener { sleepCancel() }
        findViewById<Button>(R.id.btnMore).setOnClickListener { videoMenu() }
        findViewById<Button>(R.id.btnSettings).setOnClickListener { startActivity(Intent(this, SettingsActivity::class.java)) }
        setupPipTouch()
        controls.addOnLayoutChangeListener { _, l, _, r, _, ol, _, or, _ -> if (r - l != or - ol) controls.post { fitControls() } }
    }

    /** Libellés courts des boutons (barre trop étroite, ex. téléphone en paysage). */
    private val compactLabels = mapOf(
        R.id.btnList to "☰", R.id.btnPause to "❚❚", R.id.btnLang to "♫", R.id.btnRec to "●",
        R.id.btnRecs to "▤", R.id.btnSide to "◫", R.id.btnFull to "⛶", R.id.btnSettings to "⚙",
    )
    private var compactUi: Boolean? = null

    /** Passe la barre de commandes en mode compact si elle ne tient pas en largeur. */
    private fun fitControls() {
        val row = (controls as ViewGroup).getChildAt(0) as ViewGroup
        val avail = controls.width - controls.paddingLeft - controls.paddingRight
        if (avail <= 0) return
        setCompact(false)
        row.measure(View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED),
            View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED))
        setCompact(row.measuredWidth > avail)
    }

    private fun setCompact(c: Boolean) {
        if (compactUi == c) return
        compactUi = c
        val d = resources.displayMetrics.density
        val row = (controls as ViewGroup).getChildAt(0) as ViewGroup
        for (i in 0 until row.childCount) {
            val b = row.getChildAt(i) as? Button ?: continue
            val short = compactLabels[b.id]
            if (short != null) {
                val full = (b.getTag(R.id.controls) as? CharSequence) ?: b.text.also { b.setTag(R.id.controls, it) }
                b.text = if (c) short else full
                b.contentDescription = full
                androidx.appcompat.widget.TooltipCompat.setTooltipText(b, if (c) full else null)
            }
            val pad = ((if (c) 9 else 12) * d).toInt()
            b.setPadding(pad, b.paddingTop, pad, b.paddingBottom)
        }
        vol.layoutParams = vol.layoutParams.apply { width = ((if (c) 110 else 150) * d).toInt() }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun setupGestures() {
        val gd = GestureDetector(this, object : GestureDetector.SimpleOnGestureListener() {
            private var volAcc = 0f
            override fun onDown(e: MotionEvent): Boolean { volAcc = 0f; return true }
            override fun onSingleTapConfirmed(e: MotionEvent): Boolean {
                if (soundOnPip) setSound(false) else toggleUi()
                return true
            }
            override fun onLongPress(e: MotionEvent) { if (!inSystemPip) videoMenu() }
            override fun onDoubleTap(e: MotionEvent): Boolean { hideUi(); return true }
            override fun onFling(e1: MotionEvent?, e2: MotionEvent, vx: Float, vy: Float): Boolean {
                val s = e1 ?: return false
                val dx = e2.x - s.x
                val dy = e2.y - s.y
                if (abs(dx) > abs(dy) * 1.5f && abs(dx) > 120) { zap(if (dx < 0) 1 else -1); return true }
                return false
            }
            override fun onScroll(e1: MotionEvent?, e2: MotionEvent, dx: Float, dy: Float): Boolean {
                val s = e1 ?: return false
                // glisser verticalement sur la moitié droite : volume
                if (s.x > touch.width / 2 && abs(e2.y - s.y) > abs(e2.x - s.x)) {
                    volAcc += dy
                    val step = touch.height / 60f
                    if (abs(volAcc) >= step) {
                        changeVolume((volAcc / step).toInt() * 2)
                        volAcc %= step
                    }
                    return true
                }
                return false
            }
        })
        touch.setOnTouchListener { _, e -> gd.onTouchEvent(e) }
    }

    private fun zap(d: Int) {
        if (channels.isEmpty()) return
        val n = channels.size
        var i = if (cur < 0) (if (d > 0) 0 else n - 1) else (cur + d + n) % n
        // appareil sans licence ATSC 3.0 : les chaînes chiffrées restent dans la liste, le zapping les saute
        if (AtscDrm.none) for (k in 0 until n) { if (!channels[i].drm) break; i = (i + d + n) % n }
        play(i)
    }

    private var uiVisible = false
    private val hideUiRun = Runnable { hideUi() }

    private fun showUi(focusList: Boolean) {
        uiVisible = true
        panel.visibility = View.VISIBLE
        controls.visibility = View.VISIBLE
        hud.visibility = View.GONE
        if (focusList) {
            focusChannel()
        } else {
            findViewById<View>(R.id.btnList).requestFocus()
        }
        bumpUi()
    }

    private fun focusChannel() {
        val pos = cur.coerceAtLeast(0)
        (list.layoutManager as LinearLayoutManager).scrollToPositionWithOffset(pos, list.height / 3)
        list.post { list.findViewHolderForAdapterPosition(pos)?.itemView?.requestFocus() ?: list.requestFocus() }
    }

    /** Interface affichée mais rien de choisi (première touche après le doigt, liste rechargée) : on rend la main à la liste. */
    private fun regainFocus(k: Int): Boolean {
        val f = currentFocus
        if (!uiVisible || (f != null && f !== touch && f.isShown) || k !in setOf(KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN,
                KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER)) return false
        if (panel.visibility == View.VISIBLE) focusChannel() else findViewById<View>(R.id.btnList).requestFocus()
        bumpUi()
        return true
    }

    private fun hideUi() {
        uiVisible = false
        h.removeCallbacks(hideUiRun)
        panel.visibility = View.GONE
        controls.visibility = View.GONE
        touch.requestFocus()
    }

    private fun toggleUi() = if (uiVisible) hideUi() else showUi(false)
    private fun togglePanel() {
        if (panel.visibility == View.VISIBLE) panel.visibility = View.GONE else showUi(true)
    }

    /** Masque l'interface après 10 s sans action (pas tant qu'aucune chaîne n'est choisie : l'écran serait noir). */
    private fun bumpUi() {
        h.removeCallbacks(hideUiRun)
        if (uiVisible && channels.isNotEmpty() && curCh != null) h.postDelayed(hideUiRun, 10_000)
    }

    private val hideHudRun = Runnable { hud.visibility = View.GONE }
    /** HUD : au zapping et aux actions pendant la durée réglée (0 = aucun) ; touche I : toujours. */
    private fun showHud(force: Boolean = false) {
        if (inSystemPip || curCh == null || panel.visibility == View.VISIBLE) return
        val secs = prefs.hudSecs.let { if (it <= 0 && force) 5 else it }
        if (secs <= 0) return
        fillHud()
        hud.visibility = View.VISIBLE
        h.removeCallbacks(hideHudRun)
        h.postDelayed(hideHudRun, secs * 1000L)
    }

    private fun fillHud() {
        val ch = curCh ?: return
        hudTitle.text = if (digits.isNotEmpty()) "${digits}_" else ch.label
        val p = Guide.at(ch)
        if (p != null) {
            hudProg.text = "${p.timeRange()}  ${p.title}" + (p.episode?.let { " — $it" } ?: "")
            hudProg.visibility = View.VISIBLE
            hudProgress.visibility = View.VISIBLE
            hudProgress.progress = ((nowEpoch() - p.start) * 1000 / (p.end - p.start)).toInt()
            val n = Guide.next(ch)
            hudNext.text = n?.let { getString(R.string.next_prog, hm(it.start), it.title) } ?: ""
            hudNext.visibility = if (n != null) View.VISIBLE else View.GONE
        } else {
            hudProg.visibility = View.GONE
            hudProgress.visibility = View.GONE
            hudNext.visibility = View.GONE
        }
    }

    private val hideFlashRun = Runnable { flashView.visibility = View.GONE }
    private fun flash(msg: String, ms: Long = 3500) {
        if (inSystemPip) return
        flashView.text = msg
        flashView.visibility = View.VISIBLE
        h.removeCallbacks(hideFlashRun)
        h.postDelayed(hideFlashRun, ms)
    }

    private fun showStatus(msg: String) { status.text = msg; status.visibility = View.VISIBLE }
    private fun hideStatus() { status.visibility = View.GONE }

    private fun openGuide() {
        startActivity(Intent(this, GuideActivity::class.java).putExtra(GuideActivity.EXTRA_CURRENT, curCh?.url))
    }

    /** Menu de l'image (appui long, bouton ⋮).   (↔ clic droit des versions de bureau) */
    private fun videoMenu() {
        val labels = ArrayList<String>()
        val acts = ArrayList<() -> Unit>()
        fun add(s: String, a: () -> Unit) { labels += s; acts += a }
        if (tsOn && (tsPauseAt > 0 || tsDelay() >= 1000)) add(getString(R.string.ts_live)) { tsLive() }
        if (playing) add(getString(R.string.km_act_stop)) { stopPlayback() }
        else if (curCh != null) add(getString(R.string.btn_play)) { togglePause() }
        add(getString(R.string.km_act_last)) { playLast() }
        add(getString(R.string.lang_title)) { langMenu() }
        add(getString(R.string.set_aspect) + "…") {
            choose(R.string.set_aspect, R.array.aspect_labels, R.array.aspect_values, "aspect", prefs.aspect) {
                mp?.aspectRatio = prefs.aspect.ifEmpty { null }
                dashFit()
            }
        }
        add(getString(R.string.set_deint) + "…") {
            choose(R.string.set_deint, R.array.deint_labels, R.array.deint_values, "deinterlace", prefs.deinterlace) {
                val on = playing                  // option de libVLC : lecteurs recréés
                releasePlayers()
                createPlayers()
                if (on) { curCh?.let { playCh(it) }; resumePip() }
            }
        }
        add(getString(R.string.pip_title)) { pipMenu() }
        add(getString(if (sideOn) R.string.side_off else R.string.side_on)) { toggleSide() }
        add(getString(R.string.sleep_title) + (if (sleepEnd > 0) "  (${hm(sleepEnd)})" else "") + "…") { sleepMenu() }
        add(getString(R.string.keys_title)) { showKeysHelp(this) }
        AlertDialog.Builder(this).setTitle(curCh?.label ?: getString(R.string.app_name))
            .setItems(labels.toTypedArray()) { _, w -> acts[w]() }.show()
    }

    // ------------------------------------------------------------------ arrêt auto   (↔ src/sleep.h)
    // Une appli ne peut pas éteindre l'appareil : la lecture s'arrête et l'appli se ferme, l'écran n'est plus
    // gardé allumé et l'appareil se met en veille selon ses propres réglages.  Les enregistrements continuent
    // (RecordService).  Toujours désactivé au lancement.

    private var sleepEnd = 0L                    // heure de l'arrêt (0 : désactivé)
    private var sleepSel = 0                     // rang dans le menu (-1 : prolongé)
    private var sleepLast = 0L
    private var sleepTold = false                // avertissement donné par-dessus un autre écran de l'appli

    private val sleepTick = object : Runnable {
        override fun run() {
            val now = nowEpoch()
            val gap = now - sleepLast
            sleepLast = now
            if (sleepEnd == 0L) return
            if (now >= sleepEnd && gap > 90) { sleepCancel(); return }       // l'appareil dormait à l'heure dite
            if (now >= sleepEnd) { sleepOff(); stopPlayback(); stopPip(); finishAndRemoveTask(); return }
            sleepButton()
            if (sleepEnd - now <= 60) {
                val s = getString(R.string.sleep_warn_close, (sleepEnd - now).toInt())
                findViewById<TextView>(R.id.sleepText).text = s
                if (!inSystemPip) findViewById<View>(R.id.sleepBox).visibility = View.VISIBLE
                if (!sleepTold && !lifecycle.currentState.isAtLeast(androidx.lifecycle.Lifecycle.State.STARTED)) {
                    sleepTold = true
                    android.widget.Toast.makeText(applicationContext, s, android.widget.Toast.LENGTH_LONG).show()
                }
            }
            h.postDelayed(this, 1000)
        }
    }

    private fun sleepButton() {
        val n = (maxOf(0, sleepEnd - nowEpoch()) + 59) / 60
        val t = if (sleepEnd > 0) "☾ $n" else "☾"
        val b = findViewById<Button>(R.id.btnSleep)
        if (b.text.toString() != t) b.text = t
    }

    private fun sleepOff() {
        h.removeCallbacks(sleepTick)
        sleepEnd = 0
        sleepSel = 0
        sleepTold = false
        findViewById<View>(R.id.sleepBox).visibility = View.GONE
        sleepButton()
    }

    private fun sleepCancel() {
        if (sleepEnd == 0L) return
        sleepOff()
        flash(getString(R.string.sleep_cancelled))
    }

    private fun sleepAt(t: Long, sel: Int) {
        sleepOff()
        sleepEnd = t
        sleepSel = sel
        sleepLast = nowEpoch()
        flash(getString(R.string.sleep_at, hm(t)))
        h.post(sleepTick)
    }

    private fun sleepMore() = sleepAt(maxOf(sleepEnd, nowEpoch()) + 15 * 60, -1)

    /** Pendant le message : OK ajoute 15 minutes, Retour annule. */
    private fun sleepKey(e: KeyEvent): Boolean {
        if (findViewById<View>(R.id.sleepBox).visibility != View.VISIBLE) return false
        val ok = when (e.keyCode) {
            KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER, KeyEvent.KEYCODE_BUTTON_A -> true
            KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_ESCAPE, KeyEvent.KEYCODE_BUTTON_B -> false
            else -> return false
        }
        // au relâchement : sinon celui-ci irait à l'écran en dessous une fois le message fermé
        if (e.action == KeyEvent.ACTION_UP) { if (ok) sleepMore() else sleepCancel() }
        return true
    }

    private fun sleepMenu() {
        val mins = intArrayOf(15, 30, 45, 60, 90)
        val end = curCh?.let { Guide.at(it)?.end }
        val labels = ArrayList<String>()
        labels += getString(R.string.sleep_none)
        for (m in mins) labels += getString(R.string.sleep_in, m)
        if (end != null) labels += getString(R.string.sleep_prog) + "  (" + hm(end) + ")"
        AlertDialog.Builder(this).setTitle(getString(R.string.sleep_title))
            .setSingleChoiceItems(labels.toTypedArray(), sleepSel) { d, w ->
                when {
                    w == 0 -> sleepCancel()
                    w <= mins.size -> sleepAt(nowEpoch() + mins[w - 1] * 60L, w)
                    end != null -> sleepAt(end, w)
                }
                d.dismiss()
            }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    /** Choix d'un réglage de Paramètres appliqué tout de suite. */
    private fun choose(title: Int, names: Int, values: Int, key: String, now: String, done: () -> Unit) {
        val v = resources.getStringArray(values)
        AlertDialog.Builder(this).setTitle(title)
            .setSingleChoiceItems(resources.getStringArray(names), v.indexOf(now)) { d, w ->
                d.dismiss()
                if (v[w] != now) { prefs.sp.edit().putString(key, v[w]).apply(); done() }
            }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    /** Piste audio suivante de l'image écoutée. */
    private fun nextAudio() {
        val d = dash?.takeIf { !soundOnPip }
        if (d == null) { flash(Tracks.cycleAudio(this, if (soundOnPip) pip else mp) ?: getString(R.string.trk_none)); return }
        val l = d.audio()
        if (l.isEmpty()) { flash(getString(R.string.trk_none)); return }
        val t = l[(l.indexOfFirst { it.second } + 1) % l.size]
        t.third()
        flash(t.first)
    }

    private fun langMenu() {
        dash?.takeIf { !soundOnPip }?.let { d ->
            val l = d.audio()
            if (l.isEmpty()) { flash(getString(R.string.trk_none)); return }
            AlertDialog.Builder(this).setTitle(R.string.lang_title)
                .setSingleChoiceItems(l.map { it.first }.toTypedArray(), l.indexOfFirst { it.second }) { w, i -> w.dismiss(); l[i].third() }
                .setNegativeButton(android.R.string.cancel, null).show()
            return
        }
        Tracks.showDialog(this, if (soundOnPip) pip else mp) { flash(it) }
    }

    // ------------------------------------------------------------------ enregistrement

    private fun recMenu() {
        val ch = curCh ?: return
        if (ch.drm) { flash(getString(R.string.drm_norec)); return }
        if (Build.VERSION.SDK_INT >= 33 &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), 1)
        }
        val recs = RecordService.active.value
        val mine = recs.filter { it.url == ch.url }
        val p = Guide.at(ch)
        val labels = ArrayList<String>()
        val acts = ArrayList<() -> Unit>()
        val margin = prefs.recPost.toLong()
        for (r in mine) {
            labels += getString(R.string.rec_stop_one, r.chName)
            acts += { RecordService.stop(this, r.id) }
        }
        if (p != null) {
            labels += getString(R.string.rec_until_end, p.title, hm(p.end + margin))
            acts += { startRec(ch, p.title, p.end + margin) }
        }
        for (m in intArrayOf(30, 60, 120, 180)) {
            labels += getString(R.string.rec_for, RecordService.fmtDur(m * 60L))
            acts += { startRec(ch, p?.title, nowEpoch() + m * 60L) }
        }
        labels += getString(R.string.rec_unlimited)
        acts += { startRec(ch, p?.title, 0) }
        labels += getString(R.string.recordings)
        acts += { startActivity(Intent(this, RecordingsActivity::class.java)) }
        AlertDialog.Builder(this).setTitle(getString(R.string.rec_title, ch.name))
            .setItems(labels.toTypedArray()) { _, w -> acts[w]() }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    private fun startRec(ch: Channel, title: String?, endAt: Long) {
        RecordService.start(this, ch, title, endAt)
        val s = if (endAt > 0) getString(R.string.rec_started_until, ch.name, hm(endAt)) else getString(R.string.rec_started, ch.name)
        flash(if (Ac4.recConvert(this, ch.url)) s + " · " + getString(R.string.rec_ac4_conv) else s)
    }

    // ------------------------------------------------------------------ télécommande / clavier

    private val digitsRun = Runnable { goDigits() }

    private fun goDigits() {
        val d = digits
        digits = ""
        if (d.isEmpty()) return
        val ch = channels.firstOrNull { it.num == d } ?: channels.firstOrNull { it.num.startsWith(d) }
            ?: all.firstOrNull { it.num == d && Iptv.listed(it, prefs.showWeb) }
        if (ch != null) playCh(ch) else { flash(getString(R.string.no_channel_num, d)); fillHud() }
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (sleepKey(event)) return true
        if (event.action == KeyEvent.ACTION_DOWN) {
            bumpUi()
            if (handleKey(event.keyCode, event) || regainFocus(event.keyCode)) return true
        } else if (event.action == KeyEvent.ACTION_UP && (isHandledKey(event.keyCode) || userAction(event) != null)) return true
        return super.dispatchKeyEvent(event)
    }

    /** Gâchettes des manettes qui n'envoient qu'un axe (pas de bouton L2 / R2). */
    private val triggers = TriggerKeys { dispatchKeyEvent(it) }
    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        triggers.onMotion(ev)
        return super.dispatchGenericMotionEvent(ev)
    }

    /** Liste ou commandes affichées : ces touches y gardent leur rôle, même affectées ailleurs. */
    private val navKeys = setOf(
        KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT,
        KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_ESCAPE,
        KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B,
    )

    /** Rôle choisi dans Paramètres › Manette / télécommande, null si la touche garde celui d'origine. */
    private fun userAction(e: KeyEvent): KeyAction? =
        if (isDigit(e.keyCode) || (uiVisible && e.keyCode in navKeys)) null else KeyMap.user(this, KeyMap.id(e))

    private fun runAction(a: KeyAction) {
        when (a) {
            KeyAction.NONE -> {}
            KeyAction.OK -> if (uiVisible) hideUi() else showUi(true)
            KeyAction.CHUP -> zap(1)
            KeyAction.CHDOWN -> zap(-1)
            KeyAction.LAST -> playLast()
            KeyAction.STOP -> stopPlayback()
            KeyAction.VOLUP, KeyAction.VOLDOWN -> (getSystemService(AUDIO_SERVICE) as android.media.AudioManager).adjustStreamVolume(
                android.media.AudioManager.STREAM_MUSIC,
                if (a == KeyAction.VOLUP) android.media.AudioManager.ADJUST_RAISE else android.media.AudioManager.ADJUST_LOWER,
                android.media.AudioManager.FLAG_SHOW_UI)
            KeyAction.MUTE -> btnMute.performClick()
            KeyAction.PAUSE -> togglePause()
            KeyAction.LIVE -> tsLive()
            KeyAction.GUIDE -> openGuide()
            KeyAction.RECS -> startActivity(Intent(this, RecordingsActivity::class.java))
            KeyAction.RECORD -> recMenu()
            KeyAction.INFO -> showHud(true)
            KeyAction.PIP -> pipMenu()
            KeyAction.SWAP -> if (pip != null) swapPip()
            KeyAction.SIDE -> toggleSide()
            KeyAction.AUDIO -> nextAudio()
            KeyAction.SUBS -> flash(Tracks.cycleSpu(this, if (soundOnPip) pip else mp) ?: getString(R.string.trk_none))
            KeyAction.LIST -> toggleUi()
            KeyAction.SETTINGS -> startActivity(Intent(this, SettingsActivity::class.java))
        }
    }

    private val ownKeys = setOf(
        KeyEvent.KEYCODE_CHANNEL_UP, KeyEvent.KEYCODE_CHANNEL_DOWN, KeyEvent.KEYCODE_PAGE_UP, KeyEvent.KEYCODE_PAGE_DOWN,
        KeyEvent.KEYCODE_GUIDE, KeyEvent.KEYCODE_CAPTIONS, KeyEvent.KEYCODE_MEDIA_AUDIO_TRACK, KeyEvent.KEYCODE_MEDIA_RECORD,
        KeyEvent.KEYCODE_PROG_RED, KeyEvent.KEYCODE_PROG_GREEN, KeyEvent.KEYCODE_PROG_YELLOW, KeyEvent.KEYCODE_PROG_BLUE,
        KeyEvent.KEYCODE_LAST_CHANNEL, KeyEvent.KEYCODE_G, KeyEvent.KEYCODE_L, KeyEvent.KEYCODE_V, KeyEvent.KEYCODE_U,
        KeyEvent.KEYCODE_R, KeyEvent.KEYCODE_P, KeyEvent.KEYCODE_M, KeyEvent.KEYCODE_F, KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE,
        KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_SETTINGS, KeyEvent.KEYCODE_E,
        KeyEvent.KEYCODE_MEDIA_PAUSE, KeyEvent.KEYCODE_MEDIA_PLAY, KeyEvent.KEYCODE_D, KeyEvent.KEYCODE_I, KeyEvent.KEYCODE_INFO,
        KeyEvent.KEYCODE_MEDIA_NEXT, KeyEvent.KEYCODE_MEDIA_PREVIOUS,
        KeyEvent.KEYCODE_MEDIA_STOP, KeyEvent.KEYCODE_X, KeyEvent.KEYCODE_DEL, KeyEvent.KEYCODE_H, KeyEvent.KEYCODE_F1, KeyEvent.KEYCODE_HELP,
        KeyEvent.KEYCODE_J,
    ) + padKeys

    /** Boutons d'une manette. A et B n'y sont pas : liste affichée, Android en fait OK et Retour. */
    private val padKeys get() = setOf(
        KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y, KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1,
        KeyEvent.KEYCODE_BUTTON_L2, KeyEvent.KEYCODE_BUTTON_R2, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_BUTTON_SELECT,
        KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR,
    )

    private fun isHandledKey(k: Int) = k in ownKeys || isDigit(k) ||
        (!uiVisible && k in setOf(KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT,
            KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_MENU,
            KeyEvent.KEYCODE_BUTTON_A))

    private fun isDigit(k: Int) = k in KeyEvent.KEYCODE_0..KeyEvent.KEYCODE_9 || k in KeyEvent.KEYCODE_NUMPAD_0..KeyEvent.KEYCODE_NUMPAD_9

    private var lastCh: Channel? = null
    private fun handleKey(k: Int, e: KeyEvent): Boolean {
        if (isDigit(k)) {
            val d = if (k >= KeyEvent.KEYCODE_NUMPAD_0) k - KeyEvent.KEYCODE_NUMPAD_0 else k - KeyEvent.KEYCODE_0
            digits += d
            hudTitle.text = "${digits}_"
            hud.visibility = View.VISIBLE
            h.removeCallbacks(hideHudRun)
            h.postDelayed(hideHudRun, 4000)
            h.removeCallbacks(digitsRun)
            h.postDelayed(digitsRun, if (digits.length >= 3) 200 else 1500)
            return true
        }
        userAction(e)?.let { a ->
            if (e.repeatCount > 0 && !a.repeats) return true
            runAction(a)
            return true
        }
        if (k in padKeys && e.repeatCount > 0) return true          // bouton maintenu : une seule action
        when (k) {
            KeyEvent.KEYCODE_CHANNEL_UP, KeyEvent.KEYCODE_PAGE_UP, KeyEvent.KEYCODE_MEDIA_NEXT, KeyEvent.KEYCODE_BUTTON_R1 -> zap(1)
            KeyEvent.KEYCODE_CHANNEL_DOWN, KeyEvent.KEYCODE_PAGE_DOWN, KeyEvent.KEYCODE_MEDIA_PREVIOUS, KeyEvent.KEYCODE_BUTTON_L1 -> zap(-1)
            KeyEvent.KEYCODE_BUTTON_Y -> openGuide()
            KeyEvent.KEYCODE_BUTTON_X -> recMenu()
            KeyEvent.KEYCODE_BUTTON_L2 -> pipMenu()
            KeyEvent.KEYCODE_BUTTON_R2 -> nextAudio()
            KeyEvent.KEYCODE_BUTTON_START -> if (uiVisible) hideUi() else showUi(true)
            KeyEvent.KEYCODE_BUTTON_SELECT -> showHud(true)
            KeyEvent.KEYCODE_BUTTON_THUMBL -> btnMute.performClick()
            KeyEvent.KEYCODE_BUTTON_THUMBR -> toggleUi()
            KeyEvent.KEYCODE_LAST_CHANNEL, KeyEvent.KEYCODE_DEL -> playLast()
            KeyEvent.KEYCODE_MEDIA_STOP, KeyEvent.KEYCODE_X -> stopPlayback()
            KeyEvent.KEYCODE_F1, KeyEvent.KEYCODE_HELP -> showKeysHelp(this)
            KeyEvent.KEYCODE_GUIDE, KeyEvent.KEYCODE_G, KeyEvent.KEYCODE_PROG_BLUE -> openGuide()
            KeyEvent.KEYCODE_CAPTIONS, KeyEvent.KEYCODE_U -> flash(Tracks.cycleSpu(this, if (soundOnPip) pip else mp) ?: getString(R.string.trk_none))
            KeyEvent.KEYCODE_MEDIA_AUDIO_TRACK, KeyEvent.KEYCODE_V -> nextAudio()
            KeyEvent.KEYCODE_L, KeyEvent.KEYCODE_PROG_YELLOW -> langMenu()
            KeyEvent.KEYCODE_MEDIA_RECORD, KeyEvent.KEYCODE_R, KeyEvent.KEYCODE_PROG_RED -> recMenu()
            KeyEvent.KEYCODE_P, KeyEvent.KEYCODE_PROG_GREEN -> pipMenu()
            KeyEvent.KEYCODE_J -> toggleSide()
            KeyEvent.KEYCODE_M -> btnMute.performClick()
            KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_SETTINGS -> startActivity(Intent(this, SettingsActivity::class.java))
            KeyEvent.KEYCODE_E -> startActivity(Intent(this, RecordingsActivity::class.java))
            KeyEvent.KEYCODE_F, KeyEvent.KEYCODE_H -> toggleUi()
            KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE -> togglePause()
            KeyEvent.KEYCODE_MEDIA_PAUSE -> if (tsOn && tsPauseAt == 0L) togglePause() else showHud()
            KeyEvent.KEYCODE_MEDIA_PLAY -> if (tsPauseAt > 0 || !playing) togglePause() else showHud()
            KeyEvent.KEYCODE_D -> tsLive()
            KeyEvent.KEYCODE_I, KeyEvent.KEYCODE_INFO -> showHud(true)
            else -> {
                if (uiVisible) {
                    if (k == KeyEvent.KEYCODE_BACK || k == KeyEvent.KEYCODE_ESCAPE) { hideUi(); return true }
                    return false
                }
                when (k) {
                    KeyEvent.KEYCODE_DPAD_UP -> zap(1)
                    KeyEvent.KEYCODE_DPAD_DOWN -> zap(-1)
                    KeyEvent.KEYCODE_BUTTON_A -> if (e.repeatCount == 0) togglePause()
                    KeyEvent.KEYCODE_DPAD_LEFT -> showUi(true)
                    KeyEvent.KEYCODE_DPAD_RIGHT -> if (pip != null) setSound(!soundOnPip) else showHud()
                    KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_MENU -> showUi(false)
                    else -> return false
                }
            }
        }
        return true
    }

    // ------------------------------------------------------------------ liste des chaînes

    private inner class VH(v: View) : RecyclerView.ViewHolder(v) {
        val name: TextView = v.findViewById(R.id.name)
        val thumb: ImageView = v.findViewById(R.id.thumb)
        val badge: TextView = v.findViewById(R.id.badge)
        val prog: TextView = v.findViewById(R.id.prog)
        val progress: ProgressBar = v.findViewById(R.id.progress)
    }

    private inner class ChannelAdapter : RecyclerView.Adapter<VH>() {
        private var current = -1
        fun setCurrent(i: Int) {
            val old = current
            current = i
            if (old >= 0) notifyItemChanged(old)
            notifyItemChanged(i)
        }
        override fun getItemCount() = channels.size
        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): VH {
            val v = LayoutInflater.from(parent.context).inflate(R.layout.item_channel, parent, false)
            return VH(v)
        }
        override fun onBindViewHolder(vh: VH, pos: Int) {
            val ch = channels[pos]
            val rec = RecordService.isRecording(ch.url)
            vh.name.text = (if (rec) "● " else "") + ch.label
            vh.name.setTextColor(if (pos == current) ContextCompat.getColor(this@MainActivity, R.color.accent_light) else 0xFFFFFFFF.toInt())
            val onPip = pip != null && ch.url == pipCh?.url
            if (onPip || (pip != null && ch.url == curCh?.url)) {
                vh.badge.text = (if (onPip == soundOnPip) "♪ " else "") + if (onPip) "PIP" else "TV"
                vh.badge.background.mutate().setTint(if (onPip) 0xFFEB8214.toInt() else 0xFF006ECD.toInt())
                vh.badge.visibility = View.VISIBLE
            } else vh.badge.visibility = View.GONE
            val p = if (prefs.showGuide) Guide.at(ch) else null
            if (p != null) {
                vh.prog.text = "${hm(p.start)}  ${p.title}"
                vh.prog.visibility = View.VISIBLE
                vh.progress.visibility = View.VISIBLE
                vh.progress.progress = ((nowEpoch() - p.start) * 1000 / (p.end - p.start)).toInt()
            } else {
                vh.prog.visibility = View.GONE
                vh.progress.visibility = View.GONE
            }
            // Miniature : image de l'émission en cours, à défaut le logo de la chaîne
            val g = if (prefs.showGuide && prefs.thumbs) Guide.forChannel(ch) else null
            vh.thumb.visibility = if (prefs.showGuide && prefs.thumbs && Guide.loadedAt > 0) View.VISIBLE else View.GONE
            vh.thumb.setImageBitmap(g?.let { (p?.image ?: "").ifEmpty { it.logo } }?.takeIf { it.isNotEmpty() }?.let { u ->
                Logos.get(this@MainActivity, u, true) { adapter.notifyItemRangeChanged(0, channels.size, "thumb") }
            })
            vh.itemView.setOnClickListener {
                if (pos != cur || !playing) play(pos)
                bumpUi()
            }
            vh.itemView.setOnLongClickListener {
                AlertDialog.Builder(this@MainActivity).setTitle(ch.label)
                    .setItems(arrayOf(getString(R.string.ctx_play), getString(R.string.ctx_pip), getString(R.string.ctx_rec),
                        getString(R.string.ch_rename), getString(R.string.ch_hide), getString(R.string.ch_up), getString(R.string.ch_down))) { _, w ->
                        when (w) {
                            0 -> play(pos)
                            1 -> startPip(ch)
                            2 -> { play(pos); recMenu() }
                            3 -> renameChannel(ch)
                            4 -> { ChEdit.hide(this@MainActivity, ch.url, true); reapplyEdits() }
                            5, 6 -> ChEdit.move(all, channels, ch, if (w == 5) -1 else 1)?.let {
                                ChEdit.setOrder(this@MainActivity, it); reapplyEdits(); showUi(true)
                            }
                        }
                    }.show()
                true
            }
        }
    }

    companion object {
        const val EXTRA_PLAY = "play_url"
    }
}
