package fr.popov.homerun

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.text.InputType
import androidx.appcompat.app.AppCompatActivity
import androidx.appcompat.app.AppCompatDelegate
import androidx.core.os.LocaleListCompat
import androidx.lifecycle.lifecycleScope
import androidx.preference.EditTextPreference
import androidx.preference.ListPreference
import androidx.preference.Preference
import androidx.preference.PreferenceFragmentCompat
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** Paramètres (lecture, guide, enregistrement, interface, tuner, mises à jour). */
class SettingsActivity : AppCompatActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        title = getString(R.string.settings)
        if (savedInstanceState == null)
            supportFragmentManager.beginTransaction().replace(android.R.id.content, Frag()).commit()
    }

    class Frag : PreferenceFragmentCompat() {
        override fun onCreatePreferences(savedInstanceState: Bundle?, rootKey: String?) {
            Prefs.get(requireContext()).seedRecPads()
            setPreferencesFromResource(R.xml.settings, rootKey)
            val ctx = requireContext()
            // marges d'enregistrement (s) : chiffres seulement, 0 à 30 min
            for (k in arrayOf("rec_pre_s", "rec_post_s")) findPreference<EditTextPreference>(k)?.apply {
                setOnBindEditTextListener { it.inputType = InputType.TYPE_CLASS_NUMBER; it.setSelection(it.text.length) }
                setOnPreferenceChangeListener { _, v -> (v as String).toIntOrNull()?.let { it in 0..REC_PADMAX } == true }
            }

            setupPlaylists()
            // chaînes masquées : tout afficher
            findPreference<Preference>("ch_showall")?.apply {
                val n = ChEdit.load(ctx).hidden.size
                summary = getString(R.string.ch_hidden_n, n)
                isEnabled = n > 0
                setOnPreferenceClickListener {
                    ChEdit.showAll(ctx)
                    Prefs.get(ctx).sp.edit().putLong("ch_edit_at", System.currentTimeMillis()).apply()
                    summary = getString(R.string.ch_hidden_n, 0); isEnabled = false; true
                }
            }

            // Détection du HDHomeRun du réseau local (UDP 65001, Discover.kt)
            findPreference<Preference>("detect")?.setOnPreferenceClickListener { p -> detect(p); true }

            // Langue de l'interface : sélecteur par appli (AppCompat).
            findPreference<ListPreference>("ui_lang")?.apply {
                val tags = AppCompatDelegate.getApplicationLocales().toLanguageTags()
                value = tags.substringBefore('-').ifEmpty { "" }
                setOnPreferenceChangeListener { _, v ->
                    val t = v as String
                    AppCompatDelegate.setApplicationLocales(
                        if (t.isEmpty()) LocaleListCompat.getEmptyLocaleList() else LocaleListCompat.forLanguageTags(t)
                    )
                    true
                }
            }
            // Son AC-4 : ffmpeg inclus dans l'APK (absent d'une compilation locale)
            val hasFfmpeg = Ac4.binary(ctx) != null
            findPreference<Preference>("ac4")?.apply {
                isEnabled = hasFfmpeg
                if (!hasFfmpeg) summary = getString(R.string.set_ac4_nobin)
            }
            // AC-4 direct : grisé si la sortie audio ne l'accepte pas
            findPreference<Preference>("ac4_direct")?.apply {
                isEnabled = Codecs.directAc4()
                summary = getString(if (isEnabled) R.string.set_ac4_direct_help else R.string.set_ac4_direct_none)
                setOnPreferenceChangeListener { _, _ -> Ac4.directRetry(); true }
            }
            // Décodeur AC-4 de l'appareil : nom affiché, ou grisé s'il n'y en a pas
            findPreference<Preference>("ac4_hw")?.apply {
                val name = Codecs.ac4
                isEnabled = name != null
                summary = if (name != null) getString(R.string.set_ac4_hw_found, name) else getString(R.string.set_ac4_hw_none)
                setOnPreferenceChangeListener { _, _ -> Ac4.hwRetry(); true }
            }
            findPreference<Preference>("about")?.setOnPreferenceClickListener { showAbout(); true }
            findPreference<Preference>("ac4_license")?.apply {
                isVisible = Ac4.notice(ctx, "SOURCE.txt") != null
                setOnPreferenceClickListener { showNotice("SOURCE.txt", true); true }
            }
            findPreference<Preference>("ac4_logs")?.setOnPreferenceClickListener { showAc4Logs(); true }
            findPreference<Preference>("remote")?.setOnPreferenceClickListener {
                startActivity(Intent(ctx, RemoteActivity::class.java)); true
            }
            findPreference<Preference>("tuner")?.setOnPreferenceClickListener {
                startActivity(Intent(ctx, TunerActivity::class.java)); true
            }
            findPreference<Preference>("recordings")?.apply {
                setOnPreferenceClickListener { startActivity(Intent(ctx, RecordingsActivity::class.java)); true }
            }
            findPreference<Preference>("rec_dir")?.apply {
                summary = RecordService.dir(ctx).absolutePath
                setOnPreferenceClickListener { chooseRecDir(this); true }
            }
            findPreference<Preference>("keys")?.setOnPreferenceClickListener { showKeysHelp(ctx); true }
            findPreference<Preference>("update_now")?.apply {
                summary = getString(R.string.version_current, BuildConfig.VERSION_NAME)
                setOnPreferenceClickListener { checkNow(this); true }
            }
        }

        // ---- 5 playlists mémorisées : choix, nom, adresse et guide XMLTV de chacune (↔ onglet Source de Windows)

        private fun setupPlaylists() {
            val prefs = Prefs.get(requireContext())
            findPreference<ListPreference>("pl_sel")?.setOnPreferenceChangeListener { _, v ->
                prefs.plCur = (v as String).toInt(); syncPlaylists(); true
            }
            findPreference<EditTextPreference>("pl_name")?.setOnPreferenceChangeListener { _, v ->
                prefs.setPlName(prefs.plCur, v as String); syncPlaylists(); true
            }
            findPreference<EditTextPreference>("playlist_url")?.setOnPreferenceChangeListener { _, v ->
                prefs.setPlUrl(prefs.plCur, v as String); syncPlaylists(); true
            }
            findPreference<EditTextPreference>("pl_epg")?.setOnPreferenceChangeListener { _, v ->
                prefs.setPlEpg(prefs.plCur, v as String); syncPlaylists(); true
            }
            findPreference<Preference>("pl_epg_file")?.setOnPreferenceClickListener {
                runCatching {
                    pickEpg.launch(arrayOf("text/xml", "application/xml", "application/gzip", "application/x-gzip",
                        "application/zip", "application/octet-stream"))
                }
                true
            }
            findPreference<Preference>("playlist_file")?.setOnPreferenceClickListener {
                runCatching { pickM3u.launch(arrayOf("*/*")) }      // le type des .m3u varie selon l'appareil
                true
            }
            syncPlaylists()
        }

        /** Playlist lue dans un fichier de l'appareil : accès gardé après redémarrage. */
        private val pickM3u = registerForActivityResult(androidx.activity.result.contract.ActivityResultContracts.OpenDocument()) { uri ->
            val ctx = context ?: return@registerForActivityResult
            if (uri == null) return@registerForActivityResult
            runCatching { ctx.contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION) }
            val prefs = Prefs.get(ctx)
            prefs.setPlUrl(prefs.plCur, uri.toString())
            syncPlaylists()
        }

        /** Emplacements possibles des enregistrements, avec la place libre. */
        private fun chooseRecDir(p: Preference) {
            val ctx = requireContext()
            val l = RecordService.places(ctx)
            val names = l.mapIndexed { i, d ->
                val vol = generateSequence(d) { it.parentFile }.first { it.exists() || it.parentFile == null }
                val kind = when {
                    i == 0 -> getString(R.string.rec_place_app)
                    d.absolutePath.contains("/Android/data/") -> getString(R.string.rec_place_removable)
                    else -> getString(R.string.rec_place_movies)
                }
                kind + "\n" + getString(R.string.rec_place_free, android.text.format.Formatter.formatShortFileSize(ctx, vol.usableSpace))
            }
            androidx.appcompat.app.AlertDialog.Builder(ctx).setTitle(R.string.set_rec_dir)
                .setSingleChoiceItems(names.toTypedArray(), l.indexOf(RecordService.dir(ctx))) { dlg, w ->
                    Prefs.get(ctx).recDir = if (w == 0) "" else l[w].absolutePath
                    p.summary = RecordService.dir(ctx).absolutePath
                    dlg.dismiss()
                }
                .setNegativeButton(android.R.string.cancel, null).show()
        }

        /** Fichier XMLTV choisi (.xml, .xml.gz, .zip) : accès gardé après redémarrage. */
        private val pickEpg = registerForActivityResult(androidx.activity.result.contract.ActivityResultContracts.OpenDocument()) { uri ->
            val ctx = context ?: return@registerForActivityResult
            if (uri == null) return@registerForActivityResult
            runCatching { ctx.contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION) }
            val prefs = Prefs.get(ctx)
            prefs.setPlEpg(prefs.plCur, uri.toString())
            syncPlaylists()
        }

        /** Affiche les valeurs de la playlist active. */
        private fun syncPlaylists() {
            val ctx = context ?: return
            val prefs = Prefs.get(ctx)
            val i = prefs.plCur
            val empty = getString(R.string.pl_empty)
            findPreference<ListPreference>("pl_sel")?.apply {
                entries = Array(Prefs.NPL) { prefs.plLabel(it, empty) }
                entryValues = Array(Prefs.NPL) { it.toString() }
                value = i.toString()
                summary = prefs.plLabel(i, empty)
            }
            findPreference<EditTextPreference>("pl_name")?.apply { text = prefs.plName(i); summary = prefs.plName(i).ifEmpty { "—" } }
            findPreference<EditTextPreference>("playlist_url")?.apply {
                text = prefs.plUrl(i)
                summary = prefs.plUrl(i).let { if (Prefs.isFile(it)) Prefs.fileName(it) else it }.ifEmpty { empty }
            }
            findPreference<EditTextPreference>("pl_epg")?.apply {
                text = prefs.plEpg(i)
                summary = prefs.plEpg(i).let { e ->
                    if (e.startsWith("content://")) android.net.Uri.decode(e).substringAfterLast('/').substringAfterLast(':') else e
                }.ifEmpty { getString(R.string.set_pl_epg_auto) }
            }
        }

        /**
         * Journaux du relais AC-4 (Ac4.kt) : affichés (fin des fichiers) et à partager en texte (e-mail, messagerie),
         * ce qui marche aussi depuis une TV ou un téléphone sans gestionnaire de fichiers.
         */
        private fun showAc4Logs() {
            val ctx = requireContext()
            val files = listOf(Ac4.appLogFile(ctx), Ac4.ffLogFile(ctx)).filter { it.isFile && it.length() > 0 }
            if (files.isEmpty()) {
                androidx.appcompat.app.AlertDialog.Builder(ctx).setTitle(R.string.set_ac4_logs)
                    .setMessage(R.string.ac4_no_log).setPositiveButton(android.R.string.ok, null).show()
                return
            }
            // fin de chaque journal (l'écran et le partage ont leurs limites : 120 Ko pour l'appli, 60 pour ffmpeg)
            val text = files.joinToString("\n\n") { f ->
                val n = minOf(f.length(), if (f == files[0]) 120_000L else 60_000L)
                val b = java.io.RandomAccessFile(f, "r").use { r -> r.seek(f.length() - n); ByteArray(n.toInt()).also { r.readFully(it) } }
                "##### ${f.absolutePath} (${f.length() / 1024} Ko)${if (n < f.length()) " — fin" else ""}\n" + String(b, Charsets.UTF_8)
            }
            val tv = android.widget.TextView(ctx).apply {
                this.text = text
                typeface = android.graphics.Typeface.MONOSPACE
                textSize = 11f
                setTextIsSelectable(true)
                val pad = (12 * resources.displayMetrics.density).toInt()
                setPadding(pad, pad, pad, pad)
            }
            val sv = android.widget.ScrollView(ctx).apply { addView(tv) }
            androidx.appcompat.app.AlertDialog.Builder(ctx).setTitle(R.string.set_ac4_logs)
                .setView(sv)
                .setPositiveButton(R.string.log_send) { _, _ -> sendLogs() }
                .setNeutralButton(R.string.ac4_share) { _, _ ->
                    val i = Intent(Intent.ACTION_SEND).setType("text/plain")
                        .putExtra(Intent.EXTRA_SUBJECT, "HomeRun Player — " + getString(R.string.set_ac4_logs).trimEnd('…'))
                        .putExtra(Intent.EXTRA_TEXT, text)
                    runCatching { startActivity(Intent.createChooser(i, getString(R.string.ac4_share))) }
                }
                .setNegativeButton(android.R.string.cancel, null)
                .show()
            sv.post { sv.fullScroll(android.view.View.FOCUS_DOWN) }
        }

        private var logSrv: LogServer? = null
        private var logDlg: androidx.appcompat.app.AlertDialog? = null

        /** E-mail au développeur, journal joint ; sans messagerie, adresse locale où prendre le journal. */
        private fun sendLogs() {
            val ctx = requireContext()
            val out = java.io.File(ctx.cacheDir, "logs/" + LogSend.FILE)
            viewLifecycleOwner.lifecycleScope.launch {
                val ok = withContext(Dispatchers.IO) {
                    runCatching { LogSend.build(out, LogSend.about(ctx), listOf(Ac4.appLogFile(ctx), Ac4.ffLogFile(ctx))) }.getOrDefault(false)
                }
                if (!ok) { message(getString(R.string.ac4_no_log)); return@launch }
                val apps = LogSend.mailApps(ctx)
                fun mail(i: Int) = runCatching { startActivity(LogSend.mailIntent(ctx, out, apps[i].first)) }.isSuccess
                if (apps.size == 1 && mail(0)) return@launch
                if (apps.size > 1) {
                    androidx.appcompat.app.AlertDialog.Builder(ctx).setTitle(R.string.log_send)
                        .setItems(apps.map { it.second }.toTypedArray()) { _, i -> mail(i) }
                        .setNegativeButton(android.R.string.cancel, null).show()
                    return@launch
                }
                val srv = withContext(Dispatchers.IO) {
                    LogSend.lanAddress()?.let { a ->
                        runCatching {
                            LogServer(out, LogServer.page(getString(R.string.log_page_1), getString(R.string.log_page_2, LogSend.MAIL),
                                LogSend.subject(ctx), getString(R.string.log_send_body) + "\n\n\n" + LogSend.about(ctx)), a)
                        }.getOrNull()
                    }
                }
                if (srv == null) { message(getString(R.string.log_send_nonet)); return@launch }
                logSrv?.close(); logSrv = srv
                logDlg = message(getString(R.string.log_send_web, srv.url, LogSend.MAIL)).apply {
                    window?.addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    setOnDismissListener { srv.close() }
                }
            }
        }

        private fun message(t: String) = androidx.appcompat.app.AlertDialog.Builder(requireContext())
            .setTitle(R.string.log_send).setMessage(t).setPositiveButton(android.R.string.ok, null).show()

        override fun onDestroyView() {
            logDlg?.dismiss(); logDlg = null
            logSrv?.close(); logSrv = null
            super.onDestroyView()
        }

        /** Texte de assets/ffmpeg-ac4/ (SOURCE.txt, puis LICENSE.txt). */
        private fun showNotice(name: String, withLicense: Boolean) {
            val ctx = requireContext()
            val tv = android.widget.TextView(ctx).apply {
                text = Ac4.notice(ctx, name) ?: ""
                setTextIsSelectable(true)
                val pad = (16 * resources.displayMetrics.density).toInt()
                setPadding(pad, pad, pad, pad)
            }
            val b = androidx.appcompat.app.AlertDialog.Builder(ctx).setTitle(R.string.set_ac4_license)
                .setView(android.widget.ScrollView(ctx).apply { addView(tv) })
                .setPositiveButton(android.R.string.ok, null)
            if (withLicense) b.setNeutralButton(R.string.ac4_show_license) { _, _ -> showNotice("LICENSE.txt", false) }
            b.show()
        }

        /** Version, page du projet et contact ; adresses en clair : un boîtier TV n'a souvent pas de navigateur. */
        private fun showAbout() {
            val ctx = requireContext()
            val dlg = androidx.appcompat.app.AlertDialog.Builder(ctx)
                .setTitle("HomeRun Player " + BuildConfig.VERSION_NAME)
                .setMessage(getString(R.string.about_text, Updater.ISSUES, Updater.SITE))
                .setPositiveButton(android.R.string.ok, null)
            val i = Intent(Intent.ACTION_VIEW, Uri.parse(Updater.ISSUES))
            dlg.setNeutralButton(R.string.about_contact) { _, _ ->
                runCatching { startActivity(i) }.onFailure {
                    android.widget.Toast.makeText(ctx, Updater.ISSUES, android.widget.Toast.LENGTH_LONG).show()
                }
            }
            val log = Updater.changelog(getString(R.string.lang_code))
            dlg.setNegativeButton(R.string.about_changes) { _, _ ->
                runCatching { startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(log))) }.onFailure {
                    android.widget.Toast.makeText(ctx, log, android.widget.Toast.LENGTH_LONG).show()
                }
            }
            dlg.show()
        }

        private fun detect(p: Preference) {
            p.isEnabled = false
            p.summary = getString(R.string.disc_searching)
            lifecycleScope.launch {
                val found = withContext(Dispatchers.IO) { Discover.find() }
                val ctx = context ?: return@launch
                p.isEnabled = true
                p.summary = ctx.getString(R.string.disc_detect_help)
                DiscoverUi.show(ctx, found) { t ->
                    p.summary = DiscoverUi.adopt(ctx, t)
                    findPreference<EditTextPreference>("playlist_url")?.text = t.playlist
                    syncPlaylists()
                }
            }
        }

        private fun checkNow(p: Preference) {
            p.summary = getString(R.string.update_checking)
            lifecycleScope.launch {
                val r = withContext(Dispatchers.IO) { runCatching { Updater.check() } }
                val ctx = context ?: return@launch
                r.onSuccess { i ->
                    if (i.newer) {
                        p.summary = getString(R.string.update_banner, i.version)
                        p.setOnPreferenceClickListener {
                            startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(i.apkUrl ?: Updater.PAGE))); true
                        }
                    } else p.summary = ctx.getString(R.string.update_none, BuildConfig.VERSION_NAME, i.version)
                }.onFailure { e -> p.summary = ctx.getString(R.string.update_failed, e.message ?: "") }
            }
        }
    }
}
