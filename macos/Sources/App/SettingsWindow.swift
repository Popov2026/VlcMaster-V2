import AppKit

/** Contenu de la fenêtre défilante, du haut vers le bas. */
private final class FlippedView: NSView {
    override var isFlipped: Bool { true }
}

/** Paramètres (lecture, guide et enregistrement, interface, HDHomeRun et mises à jour). */
final class SettingsWindowController: NSWindowController, NSWindowDelegate, NSTabViewDelegate {
    let keys = KeyMapPage()
    private let tabs = NSTabView()
    private let url = NSTextField(string: "")
    private let plSel = NSPopUpButton()
    private let plName = NSTextField(string: "")
    private let xmltv = NSTextField(string: "")
    private let guideInfo = UI.label("", size: 11)
    /** Les 5 playlists en cours de modification, et celle affichée. */
    private var edit: [PlaylistSlot] = []
    private var shown = 0
    private let resume = NSButton(checkboxWithTitle: L("set_resume"), target: nil, action: nil)
    private let cache = NSPopUpButton()
    private let hw = NSButton(checkboxWithTitle: L("set_hw"), target: nil, action: nil)
    private let deint = NSPopUpButton()
    private let aspect = NSPopUpButton()
    private let showGuide = NSButton(checkboxWithTitle: L("set_guide"), target: nil, action: nil)
    private let recPre = NSTextField(string: "60")   // marges d'enregistrement en secondes (↔ sched.h)
    private let margin = NSTextField(string: "600")
    private let recDir = UI.label("", size: 12)
    private let lang = NSPopUpButton()
    private let timeFmt = NSPopUpButton()
    private let updChk = NSButton(checkboxWithTitle: L("set_updchk"), target: nil, action: nil)
    private let discInfo = UI.label("", size: 11)
    private var discBtn: NSButton!
    private let hud = NSPopUpButton()
    private let hudValues = [0, 2, 4, 6, 10]
    private let delay = NSTextField(string: "0")
    private let topChk = NSButton(checkboxWithTitle: L("top_on"), target: nil, action: nil)
    private let autoplayChk = NSButton(checkboxWithTitle: L("set_autoplay"), target: nil, action: nil)
    private let thinChk = NSButton(checkboxWithTitle: L("thin_border") + " (B)", target: nil, action: nil)
    private let thumbsChk = NSButton(checkboxWithTitle: L("set_thumbs"), target: nil, action: nil)
    private let thinBarChk = NSButton(checkboxWithTitle: L("set_thin_bar"), target: nil, action: nil)
    private let barMode = NSPopUpButton()
    private let pipPos = NSPopUpButton()
    private let pipSize = NSPopUpButton()
    private let pipSizeValues = Array(stride(from: 15, through: 50, by: 5))
    private let sizes = NSTextField(string: "")
    private let tsChk = NSButton(checkboxWithTitle: L("set_ts"), target: nil, action: nil)
    private let ac4Chk = NSButton(checkboxWithTitle: L("set_ac4"), target: nil, action: nil)
    private let ac4Info = UI.label("", size: 11)
    private var ac4Btn: NSButton!

    private let cacheValues = [300, 1000, 2000, 3000, 5000]
    private let deintValues = ["off", "yadif", "yadif2x", "bob", "linear", "blend"]
    private let aspectValues = ["", "16:9", "4:3", "16:10", "21:9", "235:100"]
    private let langValues = ["", "fr", "en", "es", "de", "it", "pt"]
    private var chosenDir: URL?

    init() {
        let w = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 672, height: 800),
                         styleMask: [.titled, .closable, .resizable], backing: .buffered, defer: false)
        w.minSize = NSSize(width: 672, height: 420)
        w.title = L("settings")
        w.isReleasedWhenClosed = false
        super.init(window: w)
        w.delegate = self
        build()
        w.center()
        NotificationCenter.default.addObserver(self, selector: #selector(ac4Refresh),
                                               name: Ac4Manager.changed, object: nil)
    }

    required init?(coder: NSCoder) { fatalError() }

    private func section(_ t: String) -> NSTextField {
        let l = UI.label(t, size: 13, bold: true)
        return l
    }

    private func row(_ title: String, _ v: NSView) -> NSStackView {
        let l = UI.label(title)
        l.alignment = .right
        l.widthAnchor.constraint(equalToConstant: 230).isActive = true
        let s = NSStackView(views: [l, v])
        s.spacing = 8
        return s
    }

    private func help(_ t: String) -> NSTextField {
        let l = UI.label(t, size: 11)
        l.textColor = .secondaryLabelColor
        l.maximumNumberOfLines = 0
        l.preferredMaxLayoutWidth = 560
        return l
    }

    private func build() {
        guard let cv = window?.contentView else { return }
        url.placeholderString = Prefs.defaultURL
        url.translatesAutoresizingMaskIntoConstraints = false
        url.widthAnchor.constraint(equalToConstant: 320).isActive = true
        plSel.target = self
        plSel.action = #selector(slotChosen)
        plName.translatesAutoresizingMaskIntoConstraints = false
        plName.widthAnchor.constraint(equalToConstant: 200).isActive = true
        xmltv.placeholderString = "https://… .xml / .xml.gz / .zip"
        xmltv.translatesAutoresizingMaskIntoConstraints = false
        xmltv.widthAnchor.constraint(equalToConstant: 240).isActive = true
        let xmlRow = NSStackView(views: [xmltv, UI.button(L("set_choose"), self, #selector(chooseXmltv))])
        xmlRow.spacing = 8
        guideInfo.textColor = .secondaryLabelColor
        guideInfo.lineBreakMode = .byTruncatingTail
        cache.addItems(withTitles: ["300 ms", "1 s", "2 s", "3 s", "5 s"])
        deint.addItems(withTitles: (0..<6).map { L("deint_labels_\($0)") })
        aspect.addItems(withTitles: [L("aspect_default_0"), "16:9", "4:3", "16:10", "21:9", "2.35:1"])
        let pad = NumberFormatter()
        pad.minimum = 0
        pad.maximum = NSNumber(value: Prefs.recPadMax)
        pad.allowsFloats = false
        for f in [recPre, margin] {
            f.formatter = pad
            f.translatesAutoresizingMaskIntoConstraints = false
            f.widthAnchor.constraint(equalToConstant: 80).isActive = true
        }
        lang.addItems(withTitles: [L("lang_system_0"), "Français", "English", "Español", "Deutsch", "Italiano", "Português"])
        barMode.addItems(withTitles: [L("bar_auto"), L("bar_always"), L("bar_never")])
        timeFmt.addItems(withTitles: [L("timefmt_system"), L("timefmt_24"), L("timefmt_12")])
        hud.addItems(withTitles: hudValues.map { "\($0) s" })
        let num = NumberFormatter()
        num.minimum = -10000
        num.maximum = 10000
        num.allowsFloats = false
        delay.formatter = num
        delay.translatesAutoresizingMaskIntoConstraints = false
        delay.widthAnchor.constraint(equalToConstant: 80).isActive = true
        pipPos.addItems(withTitles: (0..<4).map { L("pip_corner_\($0)") })
        pipSize.addItems(withTitles: pipSizeValues.map { "\($0) %" })
        sizes.placeholderString = SizePresets.defaultText
        sizes.translatesAutoresizingMaskIntoConstraints = false
        sizes.widthAnchor.constraint(equalToConstant: 260).isActive = true
        recDir.lineBreakMode = .byTruncatingMiddle
        recDir.widthAnchor.constraint(equalToConstant: 230).isActive = true
        let dirRow = NSStackView(views: [recDir, UI.button(L("set_choose"), self, #selector(chooseDir))])
        dirRow.spacing = 8
        ac4Chk.target = self
        ac4Chk.action = #selector(ac4Toggled)
        ac4Info.textColor = .secondaryLabelColor
        ac4Info.maximumNumberOfLines = 0
        ac4Info.preferredMaxLayoutWidth = 560
        ac4Btn = UI.button(L("ac4_download"), self, #selector(ac4Download))

        let views: [NSView] = [
            section(L("set_cat_play")),
            row(L("set_pl"), NSStackView(views: [plSel, UI.label(L("set_pl_name")), plName])),
            row(L("set_playlist"), url),
            help(L("set_playlist_help")),
            discRow(),
            row(L("set_xmltv"), xmlRow),
            NSStackView(views: [UI.button(L("ch_title") + "…", self, #selector(openChannels)), help(L("ch_help_mac"))]),
            help(L("set_xmltv_help")),
            resume,
            row(L("set_cache"), cache),
            hw,
            help(L("set_hw_help")),
            row(L("set_deint"), deint),
            row(L("set_aspect"), aspect),
            row(L("set_delay"), NSStackView(views: [delay, help(L("set_delay_help"))])),
            tsChk,
            help(L("set_ts_help")),
            section(L("set_cat_guide")),
            NSStackView(views: [showGuide, guideInfo]),
            help(L("set_guide_help")),
            row(L("set_rec_pre"), recPre),
            row(L("set_margin"), margin),
            row(L("set_rec_dir"), dirRow),
            section(L("set_cat_ui")),
            row(L("set_lang"), lang),
            help(L("set_lang_restart")),
            row(L("set_timefmt"), timeFmt),
            row(L("set_hud"), hud),
            NSStackView(views: [autoplayChk, topChk]),
            row(L("set_pip_pos"), NSStackView(views: [pipPos, UI.label(L("set_pip_size")), pipSize])),
            row(L("set_sizes"), NSStackView(views: [sizes, thinChk])),
            row(L("set_bar"), barMode),
            thinBarChk,
            thumbsChk,
            section(L("set_cat_ac4")),
            ac4Chk,
            ac4Info,
            NSStackView(views: [ac4Btn, UI.button(L("ac4_logs"), self, #selector(ac4Logs)),
                                UI.button(L("log_send"), self, #selector(ac4Send))]),
            section(L("set_cat_tuner")),
            NSStackView(views: [UI.button(L("set_tuner_btn"), self, #selector(openTuner)), help(L("set_tuner_help"))]),
            NSStackView(views: [updChk, UI.button(L("set_updnow"), self, #selector(checkNow))]),
            UI.button(L("about_title"), self, #selector(about)),
        ]
        let st = NSStackView(views: views)
        st.orientation = .vertical
        st.alignment = .leading
        st.spacing = 8
        st.edgeInsets = NSEdgeInsets(top: 16, left: 20, bottom: 16, right: 20)
        st.translatesAutoresizingMaskIntoConstraints = false
        // Réglages dans une vue défilante (petits écrans) ; Annuler / Appliquer toujours visibles
        let doc = FlippedView()
        doc.translatesAutoresizingMaskIntoConstraints = false
        doc.addSubview(st)
        let sv = NSScrollView()
        sv.translatesAutoresizingMaskIntoConstraints = false
        sv.hasVerticalScroller = true
        sv.drawsBackground = false
        sv.documentView = doc
        let buttons = NSStackView(views: [NSView(), UI.button(L("cancel"), self, #selector(cancel)),
                                          UI.button(L("set_apply"), self, #selector(apply))])
        buttons.edgeInsets = NSEdgeInsets(top: 8, left: 20, bottom: 12, right: 20)
        buttons.translatesAutoresizingMaskIntoConstraints = false
        // Deux onglets : les réglages (avec Annuler / Appliquer), la manette et la télécommande (appliqué tout de suite)
        let gen = NSView()
        gen.addSubview(sv)
        gen.addSubview(buttons)
        NSLayoutConstraint.activate([
            sv.leadingAnchor.constraint(equalTo: gen.leadingAnchor),
            sv.trailingAnchor.constraint(equalTo: gen.trailingAnchor),
            sv.topAnchor.constraint(equalTo: gen.topAnchor),
            sv.bottomAnchor.constraint(equalTo: buttons.topAnchor),
            buttons.leadingAnchor.constraint(equalTo: gen.leadingAnchor),
            buttons.trailingAnchor.constraint(equalTo: gen.trailingAnchor),
            buttons.bottomAnchor.constraint(equalTo: gen.bottomAnchor),
            doc.leadingAnchor.constraint(equalTo: sv.contentView.leadingAnchor),
            doc.topAnchor.constraint(equalTo: sv.contentView.topAnchor),
            doc.widthAnchor.constraint(equalTo: sv.contentView.widthAnchor),
            st.leadingAnchor.constraint(equalTo: doc.leadingAnchor),
            st.trailingAnchor.constraint(equalTo: doc.trailingAnchor),
            st.topAnchor.constraint(equalTo: doc.topAnchor),
            st.bottomAnchor.constraint(equalTo: doc.bottomAnchor),
        ])
        for (t, v) in [(L("settings"), gen), (L("km_tab"), keys.view)] {
            let it = NSTabViewItem(identifier: t)
            it.label = t
            it.view = v
            tabs.addTabViewItem(it)
        }
        tabs.delegate = self
        tabs.translatesAutoresizingMaskIntoConstraints = false
        cv.addSubview(tabs)
        NSLayoutConstraint.activate([
            tabs.leadingAnchor.constraint(equalTo: cv.leadingAnchor, constant: 8),
            tabs.trailingAnchor.constraint(equalTo: cv.trailingAnchor, constant: -8),
            tabs.topAnchor.constraint(equalTo: cv.topAnchor, constant: 8),
            tabs.bottomAnchor.constraint(equalTo: cv.bottomAnchor, constant: -8),
        ])
    }

    func tabView(_ tabView: NSTabView, didSelect item: NSTabViewItem?) {
        if item?.view === keys.view { keys.shown() } else { keys.hidden() }
    }

    func windowWillClose(_ notification: Notification) {
        keys.hidden()
        tabs.selectTabViewItem(at: 0)
    }

    func showAndLoad() {
        edit = Prefs.slots
        shown = Prefs.plCur
        fillSlots()
        loadSlot()
        guideInfo.stringValue = AppDelegate.shared.mainWC.guideInfo
        resume.state = Prefs.resume ? .on : .off
        cache.selectItem(at: cacheValues.firstIndex(of: Prefs.caching) ?? 1)
        hw.state = Prefs.hwDecoding ? .on : .off
        deint.selectItem(at: deintValues.firstIndex(of: Prefs.deinterlace) ?? 1)
        aspect.selectItem(at: aspectValues.firstIndex(of: Prefs.aspect) ?? 0)
        showGuide.state = Prefs.showGuide ? .on : .off
        recPre.integerValue = Prefs.recPre
        margin.integerValue = Prefs.recPost
        chosenDir = nil
        recDir.stringValue = Prefs.recDir.path
        lang.selectItem(at: langValues.firstIndex(of: Prefs.uiLang) ?? 0)
        timeFmt.selectItem(at: Prefs.timeFormat)
        updChk.state = Prefs.checkUpdates ? .on : .off
        tsChk.state = Prefs.timeshift ? .on : .off
        hud.selectItem(at: hudValues.firstIndex(of: Prefs.hudSeconds) ?? 2)
        delay.integerValue = Prefs.audioDelay
        topChk.state = Prefs.topmost ? .on : .off
        autoplayChk.state = Prefs.autoplay ? .on : .off
        thinChk.state = Prefs.thinBorder ? .on : .off
        barMode.selectItem(at: Prefs.barMode)
        thinBarChk.state = Prefs.thinBar ? .on : .off
        thumbsChk.state = Prefs.thumbs ? .on : .off
        pipPos.selectItem(at: Prefs.pipCorner)
        pipSize.selectItem(at: pipSizeValues.firstIndex(of: Prefs.pipSize) ?? 3)
        sizes.stringValue = Prefs.sizes
        ac4Refresh()
        showWindow(nil)
        window?.makeKeyAndOrderFront(nil)
    }

    // MARK: playlists mémorisées

    private func fillSlots() {
        plSel.removeAllItems()
        for i in 0..<PlaylistSlot.count {
            let t = edit[i].url.trimmingCharacters(in: .whitespaces).isEmpty && i > 0
                ? "\(i + 1). " + L("pl_empty")
                : "\(i + 1). " + PlaylistSlot.title(edit[i], fallback: L("pl_n", i + 1))
            plSel.addItem(withTitle: t)
        }
        plSel.selectItem(at: shown)
    }

    private func loadSlot() {
        plName.stringValue = edit[shown].name
        url.stringValue = edit[shown].url
        xmltv.stringValue = edit[shown].xmltv
    }

    private func saveSlot() {
        edit[shown].name = plName.stringValue.trimmingCharacters(in: .whitespaces)
        edit[shown].url = url.stringValue.trimmingCharacters(in: .whitespaces)
        edit[shown].xmltv = xmltv.stringValue.trimmingCharacters(in: .whitespaces)
    }

    @objc private func slotChosen() {
        saveSlot()
        shown = max(0, plSel.indexOfSelectedItem)
        fillSlots()
        loadSlot()
    }

    @objc private func chooseXmltv() {
        let p = NSOpenPanel()
        p.message = L("xmltv_choose")
        p.canChooseFiles = true
        p.canChooseDirectories = false
        p.allowedFileTypes = ["xml", "gz", "zip"]
        if p.runModal() == .OK, let u = p.url { xmltv.stringValue = u.path }
    }

    @objc private func chooseDir() {
        let p = NSOpenPanel()
        p.canChooseDirectories = true
        p.canChooseFiles = false
        p.canCreateDirectories = true
        p.directoryURL = chosenDir ?? Prefs.recDir
        if p.runModal() == .OK, let u = p.url {
            chosenDir = u
            recDir.stringValue = u.path
        }
    }

    // MARK: son ATSC 3.0 (AC-4)

    @objc private func ac4Refresh() {
        let a = Ac4Manager.shared
        ac4Chk.state = Prefs.ac4 && a.installed ? .on : .off
        ac4Btn.isEnabled = !a.busy
        ac4Btn.title = a.installed ? L("ac4_redownload") : L("ac4_download")
        ac4Info.stringValue = a.busy ? L("ac4_downloading") : (a.installed ? L("ac4_info_installed") : L("ac4_info_missing"))
    }

    /** Cocher sans ffmpeg installé lance le téléchargement (l'option s'active à la fin). */
    @objc private func ac4Toggled() {
        if ac4Chk.state == .on && !Ac4Manager.shared.installed {
            Ac4Manager.shared.download()
        }
    }

    @objc private func ac4Download() { Ac4Manager.shared.download() }

    /** Ouvre $TMPDIR/HomeRunPlayer-ac4.log et HomeRunPlayer-ffmpeg.log. */
    @objc private func ac4Logs() {
        if !Ac4Manager.shared.openLogs() { UI.alert(L("ac4_no_logs")) }
    }

    /** Journaux réunis dans un fichier, e-mail tout prêt au développeur. */
    @objc private func ac4Send() {
        if !Ac4Manager.shared.sendLogs() { UI.alert(L("ac4_no_logs")) }
    }

    // MARK: détection du HDHomeRun

    private func discRow() -> NSStackView {
        discBtn = UI.button(L("set_detect"), self, #selector(detect))
        discInfo.textColor = .secondaryLabelColor
        discInfo.lineBreakMode = .byTruncatingTail
        let s = NSStackView(views: [discBtn, discInfo])
        s.spacing = 8
        return s
    }

    /** Cherche les HDHomeRun du réseau : 1 = adopté, plusieurs = choix, aucun = message. */
    @objc private func detect() {
        discBtn.isEnabled = false
        discInfo.stringValue = L("disc_searching")
        Task {
            let r = await Discover.find()
            self.discBtn.isEnabled = true
            self.discInfo.stringValue = ""
            if r.isEmpty {
                UI.alert(L("disc_none_title"), L("disc_none"))
            } else if r.count == 1 {
                self.use(r[0])
            } else {
                let m = NSMenu()
                for t in r {
                    let title = "\(t.displayName)  —  \(t.ip)" + (t.model.isEmpty ? "" : "  ·  \(t.model)")
                    m.addItem(ClosureMenuItem(title) { [weak self] in self?.use(t) })
                }
                m.popUp(positioning: nil, at: NSPoint(x: 0, y: self.discBtn.bounds.height + 4), in: self.discBtn)
            }
        }
    }

    private func use(_ t: FoundTuner) {
        url.stringValue = t.playlistURL
        discInfo.stringValue = L("disc_found", t.displayName, t.ip)
        AppDelegate.shared.mainWC.adoptTuner(t)
    }

    @objc private func openChannels() { AppDelegate.shared.showChannels() }

    @objc private func openTuner() { AppDelegate.shared.showTuner() }

    @objc private func about() { AppDelegate.shared.menuAbout() }
    @objc private func checkNow() { AppDelegate.shared.mainWC.checkUpdates(manual: true) }

    @objc private func cancel() { window?.close() }

    @objc private func apply() {
        saveSlot()
        let oldURL = Prefs.playlistURL, oldCur = Prefs.plCur, oldXml = Prefs.xmltvURL
        // Une playlist vide ne peut pas être choisie : on reste sur l'actuelle
        if shown > 0 && edit[shown].url.isEmpty { shown = oldCur }
        Prefs.slots = edit
        Prefs.plCur = shown
        Prefs.resume = resume.state == .on
        Prefs.caching = cacheValues[max(0, cache.indexOfSelectedItem)]
        Prefs.hwDecoding = hw.state == .on
        Prefs.deinterlace = deintValues[max(0, deint.indexOfSelectedItem)]
        Prefs.aspect = aspectValues[max(0, aspect.indexOfSelectedItem)]
        Prefs.showGuide = showGuide.state == .on
        Prefs.recPre = min(max(recPre.integerValue, 0), Prefs.recPadMax)
        Prefs.recPost = min(max(margin.integerValue, 0), Prefs.recPadMax)
        if let d = chosenDir { Prefs.recDir = d }
        Prefs.uiLang = langValues[max(0, lang.indexOfSelectedItem)]
        let tf = max(0, timeFmt.indexOfSelectedItem)
        if tf != Prefs.timeFormat {
            Prefs.timeFormat = tf
            AppDelegate.shared.timeFormatChanged()
        }
        Prefs.checkUpdates = updChk.state == .on
        Prefs.timeshift = tsChk.state == .on
        Prefs.hudSeconds = hudValues[max(0, hud.indexOfSelectedItem)]
        Prefs.audioDelay = delay.integerValue
        Prefs.topmost = topChk.state == .on
        Prefs.autoplay = autoplayChk.state == .on
        Prefs.pipCorner = max(0, pipPos.indexOfSelectedItem)
        Prefs.pipSize = pipSizeValues[max(0, pipSize.indexOfSelectedItem)]
        let sz = sizes.stringValue.trimmingCharacters(in: .whitespaces)
        if sz != Prefs.sizes {
            Prefs.sizes = sz.isEmpty ? SizePresets.defaultText : sz
            Prefs.sizeIndex = -1
        }
        let bar = max(0, barMode.indexOfSelectedItem)
        let thinWanted = thinChk.state == .on || (bar == 2 && Prefs.barMode != 2)   // barre remplacée par le clic droit : sans bordure
        Prefs.barMode = bar
        Prefs.thinBar = thinBarChk.state == .on
        Prefs.thumbs = thumbsChk.state == .on
        if Ac4Manager.shared.installed { Prefs.ac4 = ac4Chk.state == .on }
        let mw = AppDelegate.shared.mainWC!
        let plChanged = oldURL != Prefs.playlistURL || oldCur != Prefs.plCur
        mw.settingsChanged(playlistChanged: plChanged)
        if thinWanted != Prefs.thinBorder { mw.toggleThin() }
        if !plChanged { mw.timeshiftSettingChanged() }
        if !plChanged && oldXml != Prefs.xmltvURL && Prefs.showGuide { mw.loadGuide(force: true) }
        AppDelegate.shared.refreshPlaylistMenu()
        window?.close()
    }
}
