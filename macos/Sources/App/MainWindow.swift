import AppKit

/** Fenêtre principale : intercepte les touches simples (zapping, volume…) avant la liste. */
final class KeyWindow: NSWindow {
    var keyHandler: ((NSEvent) -> Bool)?
    var mouseMovedHandler: (() -> Void)?

    // Bordure fine : une fenêtre sans barre de titre doit pouvoir rester active
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { true }

    override func sendEvent(_ event: NSEvent) {
        if event.type == .keyDown, !(firstResponder is NSText), let h = keyHandler, h(event) { return }
        if event.type == .mouseMoved { mouseMovedHandler?() }
        super.sendEvent(event)
    }
}

/** Zone vidéo : l'image principale en plein, l'encart (PIP) dans un coin. */
final class VideoContainer: NSView {
    var onLayout: (() -> Void)?

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.backgroundColor = NSColor.black.cgColor
    }

    required init?(coder: NSCoder) { fatalError() }

    override func layout() {
        super.layout()
        onLayout?()
    }
}

/** Barre « ◀ chaîne ▾ ▶ » de l'encart, montrée au passage de la souris.   (↔ PipBarProc de src/pip.h) */
final class PipBar: NSView {
    var onStep: ((Int) -> Void)?
    var onList: (() -> Void)?
    private let prev = NSButton(), name = NSButton(), next = NSButton()

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.backgroundColor = NSColor(red: 16 / 255, green: 17 / 255, blue: 22 / 255, alpha: 0.88).cgColor
        for (b, a) in [(prev, #selector(prevClicked)), (name, #selector(nameClicked)), (next, #selector(nextClicked))] {
            b.isBordered = false
            b.refusesFirstResponder = true                 // le clavier reste au zapping
            b.lineBreakMode = .byTruncatingTail
            b.target = self
            b.action = a
            addSubview(b)
        }
        label(prev, "◀")
        label(next, "▶")
        name.toolTip = L("pip_change")
    }

    required init?(coder: NSCoder) { fatalError() }

    private func label(_ b: NSButton, _ t: String) {
        let p = NSMutableParagraphStyle()
        p.alignment = .center
        p.lineBreakMode = .byTruncatingTail
        b.attributedTitle = NSAttributedString(string: t, attributes: [.foregroundColor: NSColor.white, .font: NSFont.systemFont(ofSize: 12), .paragraphStyle: p])
    }

    func setName(_ t: String) { label(name, t + " ▾") }

    override func layout() {
        super.layout()
        let a: CGFloat = 34, w = bounds.width, h = bounds.height
        prev.frame = NSRect(x: 0, y: 0, width: a, height: h)
        name.frame = NSRect(x: a, y: 0, width: max(0, w - 2 * a), height: h)
        next.frame = NSRect(x: w - a, y: 0, width: a, height: h)
    }

    override func mouseDown(with event: NSEvent) {}        // entre les boutons : ne pas transmettre à l'image

    @objc private func prevClicked() { onStep?(-1) }
    @objc private func nextClicked() { onStep?(1) }
    @objc private func nameClicked() { onList?() }
}

/** Fine barre d'avancement de l'émission en cours (sous chaque chaîne de la liste). */
final class ProgressLine: NSView {
    var fraction: Double = 0 { didSet { needsDisplay = true } }
    override func draw(_ dirtyRect: NSRect) {
        NSColor.separatorColor.setFill()
        bounds.fill()
        NSColor.controlAccentColor.setFill()
        NSRect(x: 0, y: 0, width: bounds.width * CGFloat(fraction), height: bounds.height).fill()
    }
}

/** Case de la liste : nom de la chaîne + programme en cours, avancement, badge TV / PIP (♪ = a le son). */
final class ChannelCell: NSTableCellView {
    let title = UI.label("", size: 13, bold: true)
    let sub = UI.label("", size: 11)
    let badge = UI.label("", size: 10, bold: true)
    let progress = ProgressLine(frame: .zero)
    /** Image de l'émission en cours. */
    let thumb = NSImageView()
    private var left: NSLayoutConstraint!

    func showThumb(_ on: Bool) {
        thumb.isHidden = !on
        left.constant = on ? 6 + Logos.miniBox.width + 7 : 6
    }

    override init(frame: NSRect) {
        super.init(frame: frame)
        thumb.translatesAutoresizingMaskIntoConstraints = false
        thumb.imageScaling = .scaleProportionallyDown
        thumb.wantsLayer = true
        thumb.layer?.backgroundColor = NSColor.gray.withAlphaComponent(0.18).cgColor
        addSubview(thumb)
        sub.textColor = .secondaryLabelColor
        title.lineBreakMode = .byTruncatingTail
        sub.lineBreakMode = .byTruncatingTail
        badge.textColor = .white
        badge.alignment = .center
        badge.wantsLayer = true
        badge.layer?.cornerRadius = 4
        badge.drawsBackground = false
        progress.translatesAutoresizingMaskIntoConstraints = false
        addSubview(title)
        addSubview(sub)
        addSubview(badge)
        addSubview(progress)
        left = title.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 6)
        NSLayoutConstraint.activate([
            left,
            thumb.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 6),
            thumb.centerYAnchor.constraint(equalTo: centerYAnchor),
            thumb.widthAnchor.constraint(equalToConstant: Logos.miniBox.width),
            thumb.heightAnchor.constraint(equalToConstant: Logos.miniBox.height),
            title.trailingAnchor.constraint(lessThanOrEqualTo: badge.leadingAnchor, constant: -4),
            title.topAnchor.constraint(equalTo: topAnchor, constant: 3),
            badge.trailingAnchor.constraint(equalTo: trailingAnchor, constant: -6),
            badge.centerYAnchor.constraint(equalTo: title.centerYAnchor),
            sub.leadingAnchor.constraint(equalTo: title.leadingAnchor),
            sub.trailingAnchor.constraint(lessThanOrEqualTo: trailingAnchor, constant: -4),
            sub.topAnchor.constraint(equalTo: title.bottomAnchor, constant: 1),
            progress.leadingAnchor.constraint(equalTo: title.leadingAnchor),
            progress.trailingAnchor.constraint(equalTo: trailingAnchor, constant: -6),
            progress.bottomAnchor.constraint(equalTo: bottomAnchor, constant: -2),
            progress.heightAnchor.constraint(equalToConstant: 2),
        ])
        badge.setContentCompressionResistancePriority(.required, for: .horizontal)
        title.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        sub.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
    }

    required init?(coder: NSCoder) { fatalError() }
}

/**
 * Lecture : liste des chaînes, zapping (boutons, clavier, numéros), volume, plein écran,
 * reprise de la dernière chaîne, PIP (encart + fenêtre flottante), bandeau de mise à jour,
 * indicateur d'enregistrement.                              (↔ src/vlcmaster.c, src/pip.h)
 */
final class MainWindowController: NSWindowController, NSWindowDelegate, NSTableViewDataSource,
                                  NSTableViewDelegate, NSMenuDelegate {
    /** Chaînes affichées (filtre de groupe, liens web masqués) ; allChannels = toute la playlist. */
    private(set) var channels: [Channel] = []
    private(set) var allChannels: [Channel] = []
    private var groupKeys: [String] = []
    private var curGroup = ""
    /** Guide annoncé par la playlist (#EXTM3U url-tvg / x-tvg-url). */
    private var plTvg = ""
    private(set) var guide = GuideData()
    private var guideLoading = false

    let main = TVPlayer()
    private(set) var pip: TVPlayer?
    private(set) var current: Channel?
    private(set) var pipChannel: Channel?
    private var previousURL = ""               // chaîne regardée avant celle-ci (Retour arrière)
    private(set) var uiHidden = false          // liste et barre masquées (touche H)
    private var barOver = false                // barre sortie de la mise en page, par-dessus l'image
    private var barCons: [NSLayoutConstraint] = []
    private var barPeek = false                // barre masquée, montrée au passage de la souris
    // Barre trop large pour la fenêtre : boutons réduits à leur icône
    private var barTitles: [(btn: NSButton, full: String, icon: String)] = []
    private var compact = false
    private var barFull: CGFloat = 0, barSmall: CGFloat = 0
    private var volWidth: NSLayoutConstraint!
    private var soundOnPip = false
    private var pipCorner = Prefs.pipCorner
    private let pipBar = PipBar(frame: .zero)
    private var pipDragging = false
    private var volume = Prefs.volume
    private var muted = Prefs.muted
    private var digits = ""
    /** Choix d'une chaîne aux flèches, ouvert par OK : la liste est affichée le temps du choix. */
    private var nav = false
    private var navTimer: Timer?
    private var navShowedList = false
    private var floatPanel: NSPanel?
    private var fullScreen = false
    private var ac4Timer: Timer?
    private var autoDiscoverTried = false
    private var afterLoadOSD: String?
    private var ac4URL = ""
    private var pipAc4Timer: Timer?
    // Pause en différé (↔ src/timeshift.h)
    let timeshift = Timeshift()
    private var tsOn = false                   // l'image principale lit via le différé
    private var tsClock = TimeshiftClock()
    private let tsBadge = NSButton(title: "", target: nil, action: nil)

    // vues
    private let root = NSStackView()
    private let middle = NSStackView()
    private let listBox = NSStackView()
    private let groupPopup = NSPopUpButton(frame: .zero, pullsDown: false)
    private let plPopup = NSPopUpButton(frame: .zero, pullsDown: false)
    private let listScroll = NSScrollView()
    private let table = NSTableView()
    private let video = VideoContainer(frame: .zero)
    private var imgRatio: CGFloat = 16.0 / 9      // proportions de l'image affichée
    /** Proportions de la zone des images : deux 16:9 l'une à côté de l'autre, sinon celles de l'image. */
    private var fitRatio: CGFloat { sideOn ? 32.0 / 9 : imgRatio }
    private var fitWidth: CGFloat = 0             // largeur de l'image choisie à la souris (0 : pas encore connue)
    private var fitSideX = false, fitSideY = false, onCornerCursor = false
    private let osd = UI.label("", size: 15)
    private let recBadge = UI.label("", size: 13, bold: true)
    private let bar = NSStackView()
    private let banner = NSStackView()
    private let bannerText = UI.label("", size: 13, bold: true)
    private var bannerURL = ""
    private var bannerVersion = ""
    private let volSlider = NSSlider(value: 100, minValue: 0, maxValue: 200, target: nil, action: nil)
    private var muteBtn: NSButton!
    private var recBtn: NSButton!
    private var pipBtn: NSButton!
    private var langBtn: NSButton!
    private var sizeBtn: NSButton!
    private var sleepBtn: NSButton!
    /** Arrêt auto.   (↔ sleep.h) */
    private lazy var sleep = SleepTimer(self)
    private var topBtn: NSButton!
    private var bannerPage = ""

    init() {
        let w = KeyWindow(contentRect: NSRect(x: 0, y: 0, width: 1180, height: 700),
                          styleMask: [.titled, .closable, .miniaturizable, .resizable],
                          backing: .buffered, defer: false)
        w.title = "HomeRun Player"
        w.minSize = NSSize(width: 640, height: 400)
        w.collectionBehavior = [.fullScreenPrimary]
        w.acceptsMouseMovedEvents = true
        super.init(window: w)
        w.delegate = self
        w.keyHandler = { [weak self] e in self?.handleKey(e) ?? false }
        w.mouseMovedHandler = { [weak self] in self?.mouseMoved() }
        buildUI()
        setupPlayers()
        Recorder.shared.onChange.append { [weak self] in self?.updateRecBadge() }
        Recorder.shared.onStarted.append { [weak self] url in self?.recStarted(url) }
        Recorder.shared.onConvEnded.append { [weak self] url in self?.recConvEnded(url) }
        Recorder.shared.onEvent = { [weak self] msg in self?.showOSD(msg, seconds: 8) }
        Timer.scheduledTimer(timeInterval: 60, target: self, selector: #selector(minuteTick), userInfo: nil, repeats: true)
        // Nouvelle version : vérifiée au démarrage (AppDelegate) puis toutes les 12 h   (↔ TMR_UPDCHECK)
        Timer.scheduledTimer(withTimeInterval: 12 * 3600, repeats: true) { [weak self] _ in
            if Prefs.checkUpdates { self?.checkUpdates() }
        }
        if !w.setFrameUsingName("MainWindow") { w.center() }
        w.setFrameAutosaveName("MainWindow")
        applyTopmost()
        applyThin()
        if let cv = w.contentView { SplashView.show(in: cv) }   // animation de lancement (2 s, fondu)
    }

    required init?(coder: NSCoder) { fatalError() }

    // MARK: interface

    private func buildUI() {
        guard let cv = window?.contentView else { return }
        root.orientation = .vertical
        root.spacing = 0
        root.alignment = .leading
        root.distribution = .fill
        root.translatesAutoresizingMaskIntoConstraints = false
        cv.addSubview(root)
        NSLayoutConstraint.activate([
            root.leadingAnchor.constraint(equalTo: cv.leadingAnchor),
            root.trailingAnchor.constraint(equalTo: cv.trailingAnchor),
            root.topAnchor.constraint(equalTo: cv.topAnchor),
            root.bottomAnchor.constraint(equalTo: cv.bottomAnchor),
        ])

        // Bandeau de mise à jour
        banner.orientation = .horizontal
        banner.spacing = 10
        banner.edgeInsets = NSEdgeInsets(top: 6, left: 12, bottom: 6, right: 12)
        banner.wantsLayer = true
        banner.layer?.backgroundColor = NSColor.systemYellow.withAlphaComponent(0.85).cgColor
        bannerText.textColor = .black
        banner.addArrangedSubview(bannerText)
        banner.addArrangedSubview(NSView())
        banner.addArrangedSubview(UI.button(L("update_download"), self, #selector(bannerDownload)))
        banner.addArrangedSubview(UI.button(L("update_notes"), self, #selector(bannerNotes)))
        banner.addArrangedSubview(UI.button(L("update_ignore"), self, #selector(bannerIgnore)))
        banner.isHidden = true

        // Liste des chaînes
        let col = NSTableColumn(identifier: NSUserInterfaceItemIdentifier("ch"))
        col.title = L("channels")
        table.addTableColumn(col)
        table.headerView = nil
        table.rowHeight = 38
        table.dataSource = self
        table.delegate = self
        table.target = self
        table.action = #selector(tableClicked)
        table.doubleAction = #selector(tableClicked)
        let tm = NSMenu()
        tm.delegate = self
        table.menu = tm
        listScroll.documentView = table
        listScroll.hasVerticalScroller = true
        listScroll.translatesAutoresizingMaskIntoConstraints = false
        // Menu des groupes (playlists IPTV) au-dessus de la liste
        groupPopup.target = self
        groupPopup.action = #selector(groupChosen)
        groupPopup.isHidden = true
        groupPopup.translatesAutoresizingMaskIntoConstraints = false
        listBox.orientation = .vertical
        listBox.spacing = 4
        listBox.alignment = .leading
        // Playlists mémorisées (dès qu'il y en a deux)
        plPopup.target = self
        plPopup.action = #selector(playlistChosen)
        plPopup.translatesAutoresizingMaskIntoConstraints = false
        listBox.addArrangedSubview(plPopup)
        listBox.addArrangedSubview(groupPopup)
        listBox.addArrangedSubview(listScroll)
        listBox.translatesAutoresizingMaskIntoConstraints = false
        listBox.widthAnchor.constraint(equalToConstant: 270).isActive = true
        groupPopup.widthAnchor.constraint(equalTo: listBox.widthAnchor).isActive = true
        plPopup.widthAnchor.constraint(equalTo: listBox.widthAnchor).isActive = true
        fillPlaylistPopup()
        listScroll.widthAnchor.constraint(equalTo: listBox.widthAnchor).isActive = true
        listScroll.setContentHuggingPriority(.defaultLow, for: .vertical)

        // Vidéo
        video.translatesAutoresizingMaskIntoConstraints = false
        video.onLayout = { [weak self] in
            self?.layoutVideo()
            DispatchQueue.main.async { self?.updateCompact() }
        }
        video.addSubview(main.view)
        osd.textColor = .white
        osd.maximumNumberOfLines = 6
        osd.wantsLayer = true
        osd.drawsBackground = true
        osd.backgroundColor = NSColor.black.withAlphaComponent(0.65)
        osd.isHidden = true
        recBadge.textColor = .systemRed
        recBadge.isHidden = true
        // Compteur du différé (clic = retour au direct)
        tsBadge.isBordered = false
        tsBadge.wantsLayer = true
        tsBadge.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.7).cgColor
        tsBadge.layer?.cornerRadius = 11
        tsBadge.contentTintColor = .white
        tsBadge.font = .systemFont(ofSize: 13, weight: .semibold)
        tsBadge.target = self
        tsBadge.action = #selector(backToLive)
        tsBadge.isHidden = true
        tsBadge.translatesAutoresizingMaskIntoConstraints = false

        middle.orientation = .horizontal
        middle.spacing = 0
        middle.distribution = .fill
        middle.alignment = .height
        middle.addArrangedSubview(listBox)
        middle.addArrangedSubview(video)
        video.setContentHuggingPriority(.defaultLow, for: .horizontal)
        listBox.isHidden = !Prefs.showList

        // Barre de commandes
        bar.orientation = .horizontal
        bar.spacing = 6
        bar.edgeInsets = NSEdgeInsets(top: 6, left: 8, bottom: 6, right: 8)
        func add(_ t: String, _ a: Selector, _ tip: String? = nil) -> NSButton {
            let b = UI.button(t, self, a)
            let words = t.split(separator: " ", maxSplits: 1).map(String.init)
            let name = words.count > 1 ? words[1] : t
            b.toolTip = tip.map { $0.contains("(") ? $0 : "\(name) (\($0))" }
            bar.addArrangedSubview(b)
            // Icône seule : le premier mot s'il en est une (« ⚙ Paramètres » → « ⚙ »)
            let icons: [Selector: String] = [#selector(openGuide): "☷", #selector(openRecordings): "▤"]
            barTitles.append((b, t, icons[a] ?? (words.count > 1 ? words[0] : t)))
            return b
        }
        _ = add(L("btn_list"), #selector(toggleList), L("menu_list") + " (C)")
        _ = add("◀", #selector(prevChannel), L("menu_prev") + " (↑)")
        _ = add("▶", #selector(nextChannel), L("menu_next") + " (↓)")
        muteBtn = add("🔊", #selector(toggleMute), L("menu_mute") + " (M)")
        volSlider.target = self
        volSlider.action = #selector(volumeChanged)
        volSlider.translatesAutoresizingMaskIntoConstraints = false
        volWidth = volSlider.widthAnchor.constraint(equalToConstant: 110)
        volWidth.isActive = true
        bar.addArrangedSubview(volSlider)
        _ = add(L("btn_guide"), #selector(openGuide), "G")
        langBtn = add(L("btn_lang"), #selector(showLangMenu), "L · V · U")
        recBtn = add(L("btn_rec"), #selector(recordClicked), "R")
        pipBtn = add(L("btn_pip"), #selector(pipClicked), "P")
        _ = add(L("btn_side"), #selector(toggleSide), "J")
        _ = add(L("btn_recs"), #selector(openRecordings), "E")
        sleepBtn = add("☾ " + L("sleep_title"), #selector(sleepClicked), L("sleep_tip") + " (☾)")
        _ = add(L("btn_full"), #selector(toggleFullScreen), "F")
        sizeBtn = add(L("btn_size"), #selector(sizeClicked), L("size_menu") + " (Z · ⌥ = " + L("size_list") + ")")
        topBtn = add(L("btn_top_off"), #selector(toggleTopmost), "A")
        updateSizeButton()
        _ = add(L("btn_settings"), #selector(openSettings), "S")
        bar.setClippingResistancePriority(.defaultLow, for: .horizontal)   // la fenêtre peut devenir plus étroite que la barre
        setCompact(true)
        barSmall = bar.fittingSize.width
        setCompact(false)
        barFull = bar.fittingSize.width

        for v in [banner, middle, bar] as [NSView] {
            root.addArrangedSubview(v)
            v.translatesAutoresizingMaskIntoConstraints = false
            let c = [v.leadingAnchor.constraint(equalTo: root.leadingAnchor), v.trailingAnchor.constraint(equalTo: root.trailingAnchor)]
            NSLayoutConstraint.activate(c)
            if v === bar { barCons = c }
        }
        middle.setContentHuggingPriority(.defaultLow, for: .vertical)
        bar.setContentHuggingPriority(.required, for: .vertical)
        banner.setContentHuggingPriority(.required, for: .vertical)

        video.addSubview(osd)
        video.addSubview(recBadge)
        video.addSubview(tsBadge)
        video.addSubview(sleep.box)
        NSLayoutConstraint.activate([
            sleep.box.centerXAnchor.constraint(equalTo: video.centerXAnchor),
            sleep.box.bottomAnchor.constraint(equalTo: video.bottomAnchor, constant: -70),
            osd.leadingAnchor.constraint(equalTo: video.leadingAnchor, constant: 20),
            osd.topAnchor.constraint(equalTo: video.topAnchor, constant: 20),
            osd.trailingAnchor.constraint(lessThanOrEqualTo: video.trailingAnchor, constant: -20),
            recBadge.trailingAnchor.constraint(equalTo: video.trailingAnchor, constant: -16),
            recBadge.topAnchor.constraint(equalTo: video.topAnchor, constant: 16),
            tsBadge.trailingAnchor.constraint(equalTo: video.trailingAnchor, constant: -16),
            tsBadge.topAnchor.constraint(equalTo: video.topAnchor, constant: 40),
            tsBadge.heightAnchor.constraint(equalToConstant: 22),
        ])
        volSlider.integerValue = volume
        updateMuteButton()
    }

    private func setupPlayers() {
        main.view.onCorner = { [weak self] e in self?.dragCorner(e) ?? false }
        Timer.scheduledTimer(timeInterval: 1, target: self, selector: #selector(fitTick), userInfo: nil, repeats: true)
        main.view.onClick = { [weak self] e in
            self?.setSound(pip: false)
            // Bordure fine : glisser l'image déplace la fenêtre
            if let w = self?.window, !w.styleMask.contains(.titled), !(self?.fullScreen ?? true) { w.performDrag(with: e) }
        }
        main.view.onDoubleClick = { [weak self] in self?.toggleFullScreen() }
        main.view.onRightClick = { [weak self] e in
            guard let self = self else { return }
            NSMenu.popUpContextMenu(self.videoMenu(), with: e, for: self.main.view)
        }
        main.view.onWheel = { [weak self] d in self?.changeVolume(5 * d) }
        timeshift.cleanOld()
        Timer.scheduledTimer(timeInterval: 0.5, target: self, selector: #selector(tsTick), userInfo: nil, repeats: true)
        // Relais AC-4 : la cause donnée par ffmpeg, à la place du seul « Flux interrompu »
        main.onRetry = { [weak self] n in
            if let why = Ac4Manager.shared.failText {
                Ac4Manager.shared.log.write("nouvelle tentative \(n) — \(why)")
                self?.showOSD(why + "\n" + L("retrying", n), seconds: 30)
            } else {
                self?.showOSD(L("retrying", n))
            }
        }
        main.onFailed = { [weak self] in
            guard let self = self else { return }
            if let why = Ac4Manager.shared.failText {
                Ac4Manager.shared.log.write("abandon après 5 essais — \(why)")
                self.showOSD(why, seconds: 60)
            } else {
                self.showOSD(L("cannot_play", self.current?.name ?? ""), seconds: 30)
            }
        }
        main.onVLCEvent = { s in
            if Ac4Manager.shared.active { Ac4Manager.shared.log.write("VLCKit : " + s) }
        }
        // Relais AC-4 : langue changée dans le menu, l'image est relue avec cette piste
        Tracks.relayOf = { [weak self] p in
            let a = Ac4Manager.shared
            guard let self = self else { return nil }
            return p === self.main ? (a.active ? a.relay : nil) : p === self.pip && a.pipActive ? a.pipRelay : nil
        }
        Tracks.relayRestart = { [weak self] p in
            guard let self = self else { return }
            if p === self.main { if let ch = self.current { self.playMain(ch.url) } }
            else if let ch = self.pipChannel { self.playPip(ch) }
        }
        main.onDead = { [weak self] in self?.showOSD(L("dead_iptv"), seconds: 30) }
        main.onTracksChanged = { [weak self] in
            guard let self = self, !self.soundOnPip else { return }
            Tracks.applyPrefs(self.main)
        }
        applyVolumes()
    }

    private func layoutVideo() {
        defer { placePipBar() }
        let b = video.bounds
        let low: CGFloat = barOver && !bar.isHidden ? bar.fittingSize.height : 0
        if sideOn, let p = pip {                                               // côte à côte : deux 16:9 au milieu de la zone
            let e: CGFloat = 3                                                 // liseré de l'image qui a le son
            let half = floor(b.width / 2)
            var w = half, h = (w - 2 * e) * 9 / 16 + 2 * e
            if h > b.height { h = b.height; w = (h - 2 * e) * 16 / 9 + 2 * e }
            let y = floor((b.height - h) / 2)
            main.view.frame = NSRect(x: half - w, y: y, width: w, height: h)
            p.view.frame = NSRect(x: half, y: y, width: w, height: h)
            return
        }
        if main.view.superview === video { main.view.frame = b }
        guard let p = pip, !pipDragging else { return }                         // tenu par la souris : placé quand on le lâche
        let w = max(120, b.width * CGFloat(Prefs.pipSize) / 100), h = w * 9 / 16, m: CGFloat = 16
        var r = NSRect(x: b.maxX - w - m, y: m + low, width: w, height: h)    // bas droite
        switch pipCorner {
        case 1: r.origin.x = m                                                 // bas gauche
        case 2: r.origin = NSPoint(x: m, y: b.maxY - h - m)                    // haut gauche
        case 3: r.origin.y = b.maxY - h - m                                    // haut droite
        default: break
        }
        p.view.frame = r
    }

    // MARK: playlist et guide

    func loadPlaylist() {
        showOSD(L("loading_playlist"), seconds: 30)
        let url = Prefs.playlistURL
        Task {
            do {
                let res = try await Playlist.loadFull(url)
                guard url == Prefs.playlistURL else { return }   // autre playlist choisie entre-temps
                self.plTvg = res.tvg
                let all = res.channels
                self.setPlaylist(all, url: url)
                let l = self.channels
                if l.isEmpty {
                    self.showOSD(L("playlist_empty"), seconds: 30)
                    return
                }
                if let m = self.afterLoadOSD { self.showOSD(m, seconds: 6) } else { self.hideOSD() }
                self.afterLoadOSD = nil
                if self.current == nil || !l.contains(where: { $0.url == self.current?.url }) {
                    let last = Prefs.lastChannel
                    let found = Prefs.resume ? l.first(where: { $0.url == last || $0.label == last }) : nil
                    let ch = found ?? l.first(where: { !$0.drm }) ?? l[0]
                    if Prefs.autoplay {
                        self.play(ch)
                        self.resumePip()
                    } else if let i = l.firstIndex(where: { $0.url == ch.url }) {   // sélectionnée, pas lancée
                        self.table.selectRowIndexes(IndexSet(integer: i), byExtendingSelection: false)
                        self.table.scrollRowToVisible(i)
                    }
                } else {
                    self.selectCurrentRow()
                }
                if Prefs.showGuide { self.loadGuide(force: true) }
            } catch {
                // Adresse jamais saisie et tuner par défaut muet : détection automatique, une fois
                if !self.autoDiscoverTried && Prefs.rawPlaylistURL.trimmingCharacters(in: .whitespaces).isEmpty {
                    self.autoDiscoverTried = true
                    let msg = L("playlist_error", Net.describe(error))
                    Task {
                        let r = await Discover.find()
                        if r.count == 1 { self.adoptTuner(r[0]) } else { self.showOSD(msg, seconds: 60) }
                    }
                    return
                }
                self.showOSD(L("playlist_error", Net.describe(error)), seconds: 60)
            }
        }
    }

    /** Tuner détecté : sa lineup devient la playlist, rechargée tout de suite (avec le guide). */
    // MARK: groupes (playlists IPTV)

    /** Nouvelle playlist : groupes, groupe mémorisé (ou celui du pays au premier chargement), liste visible. */
    private func setPlaylist(_ list: [Channel], url: String) {
        let all = Prefs.channelPrefs.apply(list)      // noms, masquage et ordre choisis
        allChannels = all
        groupKeys = ChannelGroups.groups(all, showWeb: Prefs.showWeb)
        curGroup = ChannelGroups.resolve(saved: Prefs.group(for: url), groups: groupKeys, channels: all,
                                         showWeb: Prefs.showWeb)
        if !guide.channels.isEmpty {
            guide.link(all)
            updateGuideInfo()
        }
        rebuildVisible()
    }

    private func rebuildVisible() {
        channels = ChannelGroups.visible(allChannels, group: curGroup, groups: groupKeys, showWeb: Prefs.showWeb)
        if channels.isEmpty && !allChannels.isEmpty && !groupKeys.isEmpty {   // groupe vide : toutes
            curGroup = ChannelGroups.all
            channels = ChannelGroups.visible(allChannels, group: curGroup, groups: groupKeys, showWeb: Prefs.showWeb)
        }
        fillGroupPopup()
        table.reloadData()
        selectCurrentRow()
        AppDelegate.shared?.channelsChanged()
    }

    /**
     * Chaînes renommées, masquées ou déplacées (fenêtre Chaînes, clic droit) : enregistré (les réglages
     * des chaînes des autres playlists sont gardés), groupes, liste, titre et guide refaits.
     */
    func channelsEdited(_ v: [Channel]) {
        var p = Prefs.channelPrefs
        p.save(v)
        Prefs.channelPrefs = p
        allChannels = v
        if let c = current, let n = v.first(where: { $0.url == c.url }) { current = n }
        groupKeys = ChannelGroups.groups(v, showWeb: Prefs.showWeb)
        curGroup = ChannelGroups.resolve(saved: curGroup, groups: groupKeys, channels: v, showWeb: Prefs.showWeb)
        rebuildVisible()
        updateTitle()
    }

    /** « Toutes les chaînes (2190) », « France (33) »…, caché s'il n'y a pas de groupes.  (↔ FillGroupCombo) */
    private func fillGroupPopup() {
        groupPopup.removeAllItems()
        groupPopup.isHidden = groupKeys.isEmpty
        guard !groupKeys.isEmpty else { return }
        let n = ChannelGroups.counts(allChannels, showWeb: Prefs.showWeb)
        groupPopup.addItem(withTitle: L("grp_all", n.all))
        groupPopup.lastItem?.representedObject = ChannelGroups.all
        for g in groupKeys {
            let name = g == ChannelGroups.none ? L("grp_none") : g
            groupPopup.addItem(withTitle: "\(name) (\(n.by[g] ?? 0))")
            groupPopup.lastItem?.representedObject = g
        }
        let sel = groupKeys.contains(curGroup) ? curGroup : ChannelGroups.all
        if let i = groupPopup.itemArray.firstIndex(where: { ($0.representedObject as? String) == sel }) {
            groupPopup.selectItem(at: i)
        }
    }

    @objc private func groupChosen() {
        guard let g = groupPopup.selectedItem?.representedObject as? String else { return }
        curGroup = g
        Prefs.setGroup(g, for: Prefs.playlistURL)
        rebuildVisible()
        table.scrollRowToVisible(0)
        selectCurrentRow()
    }

    @objc private func toggleShowWeb() {
        Prefs.showWeb.toggle()
        groupKeys = ChannelGroups.groups(allChannels, showWeb: Prefs.showWeb)
        curGroup = ChannelGroups.resolve(saved: curGroup, groups: groupKeys, channels: allChannels,
                                         showWeb: Prefs.showWeb)
        rebuildVisible()
    }

    // MARK: playlists mémorisées

    /** Menu des playlists au-dessus de la liste (affiché dès qu'il y en a deux).  (↔ PlFillCombo) */
    func fillPlaylistPopup() {
        let v = Prefs.slots
        let used = PlaylistSlot.used(v)
        plPopup.removeAllItems()
        for i in used {
            plPopup.addItem(withTitle: PlaylistSlot.title(v[i], fallback: L("pl_n", i + 1)))
            plPopup.lastItem?.tag = i
        }
        plPopup.selectItem(withTag: Prefs.plCur)
        plPopup.isHidden = used.count < 2
    }

    @objc private func playlistChosen() {
        switchPlaylist(plPopup.selectedTag())
        AppDelegate.shared.refreshPlaylistMenu()
    }

    /** Passe à la playlist i (0…4) : sa liste, son guide, sa dernière chaîne.  (↔ PlSwitch) */
    func switchPlaylist(_ i: Int) {
        guard i >= 0, i < PlaylistSlot.count, PlaylistSlot.used(Prefs.slots).contains(i) else { return }
        fillPlaylistPopup()
        guard i != Prefs.plCur else { return }
        Prefs.plCur = i
        fillPlaylistPopup()
        playlistReset()
        loadPlaylist()
    }

    /** Oublie la liste et le guide de l'ancienne playlist (la dernière chaîne de la nouvelle sera reprise). */
    private func playlistReset() {
        current = nil
        previousURL = ""
        plTvg = ""
        allChannels = []
        groupKeys = []
        curGroup = ""
        guide = GuideData()
        guideInfo = ""
        guideError = nil
        rebuildVisible()
    }

    func adoptTuner(_ t: FoundTuner) {
        Prefs.playlistURL = t.playlistURL
        guide = GuideData()
        afterLoadOSD = L("disc_found", t.displayName, t.ip)
        loadPlaylist()
    }

    /** Source du guide de la playlist en cours (« X:… » XMLTV, « H:… » SiliconDust, "" aucune). */
    var guideSource: String {
        GuideSource.key(xmltv: Prefs.xmltvURL, announced: plTvg, playlistURL: Prefs.playlistURL)
    }

    /**
     * Charge (ou recharge) le guide : XMLTV choisi ou annoncé par la playlist, sinon service SiliconDust.
     * Une autre source remplace l'ancien guide.  (↔ GuideLoad, OnGuide, GuideMap)
     */
    func loadGuide(force: Bool = false, then: (() -> Void)? = nil) {
        let src = guideSource
        if src != guide.source {
            guide = GuideData()
            guide.source = src
            guideInfo = ""
        }
        if guideLoading || (!force && !guide.stale) { then?(); return }
        if src.isEmpty {
            guideError = L("guide_need_xmltv")
            then?()
            return
        }
        guideLoading = true
        Task {
            defer { self.guideLoading = false }
            do {
                var g: GuideData
                if src.hasPrefix("X:") {
                    g = try await Xmltv.load(String(src.dropFirst(2)))
                } else {
                    g = try await Guide.load(base: String(src.dropFirst(2)))
                }
                guard src == self.guideSource else { then?(); return }   // playlist changée pendant le chargement
                g.source = src
                g.link(self.allChannels)
                self.guide = g
                self.guideError = nil
                self.updateGuideInfo()
                self.table.reloadData()
                self.selectCurrentRow()
                self.updateTitle()
            } catch let e as GuideError {
                switch e {
                case .noTuner(let b): self.guideError = L("guide_err_no_tuner", b)
                case .service(let m): self.guideError = L("guide_err_service", m)
                case .empty: self.guideError = L("guide_err_empty")
                }
            } catch let e as XmltvError {
                self.guideError = L("guide_unavailable", Self.xmltvMessage(e))
            } catch {
                self.guideError = L("guide_unavailable", Net.describe(error))
            }
            then?()
        }
    }

    static func xmltvMessage(_ e: XmltvError) -> String {
        switch e {
        case .damaged: return L("xmltv_damaged")
        case .empty: return L("xmltv_empty")
        case .method: return L("xmltv_method")
        case .tooBig: return L("xmltv_big")
        case .notXmltv: return L("xmltv_not")
        case .noProgrammes: return L("xmltv_noprog")
        }
    }

    /** XMLTV : « Guide XMLTV : 42 chaînes de la liste reliées, jusqu'à vendredi 04/12 20:30 ». */
    private func updateGuideInfo() {
        guard guide.xml, !guide.channels.isEmpty else { guideInfo = ""; return }
        let d = Date(timeIntervalSince1970: TimeInterval(guide.maxEnd))
        let f = DateFormatter()
        f.locale = Locale(identifier: L10n.lang)
        f.dateFormat = "EEEE"
        let when = f.string(from: d) + " " + TimeFormat.dayMonth(d) + " " + hm(guide.maxEnd)
        guideInfo = L("guide_xml_linked", guide.links.count, when)
    }

    /** Nombre de chaînes reliées au guide XMLTV (affiché dans Paramètres et la fenêtre Guide). */
    private(set) var guideInfo = ""

    /** Dernière erreur du guide (affichée par la fenêtre Guide). */
    var guideError: String?

    var guideData: GuideData { guide }

    @objc private func minuteTick() {
        table.reloadData()
        selectCurrentRow()
        updateTitle()
        if Prefs.showGuide && guide.stale { loadGuide() }
    }

    func checkFirmware() {
        let base = Prefs.tunerBaseURL
        Task {
            if let i = try? await Tuner.info(base: base), !i.upgradeAvailable.isEmpty {
                self.showOSD(L("firmware_available", i.upgradeAvailable), seconds: 8)
            }
        }
    }

    // MARK: lecture

    /** Chaîne chiffrée choisie : message, sans toucher à ce qui est regardé. */
    func drmRefuse(_ ch: Channel) -> Bool {
        guard ch.drm else { return false }
        showOSD(L("drm_locked"), seconds: 5)
        selectCurrentRow()
        return true
    }

    func play(_ ch: Channel) {
        if drmRefuse(ch) { return }
        if let c = current, c.url != ch.url { previousURL = c.url }
        current = ch
        main.rebuildIfNeeded()
        playMain(ch.url)
        Prefs.lastChannel = ch.url
        MediaKeys.shared.update(title: ch.label, playing: true)
        selectCurrentRow()
        updateTitle()
        updateRecBadge()
        if pip != nil { pipListChanged() }
        showChannelOSD(ch)
    }

    /** Retour arrière : la chaîne regardée juste avant.   (↔ PlayLast) */
    @objc func playLast() {
        if let ch = allChannels.first(where: { $0.url == previousURL }) { play(ch) } else { showOSD(L("no_last_channel")) }
    }

    /** X, ⌘. : arrête la lecture et libère le tuner ; Espace ou un clic sur la chaîne la relance. */
    @objc func stopPlayback() {
        guard let ch = current, !stopped else { return }
        ac4Timer?.invalidate()
        main.stop()
        timeshift.stop()
        Ac4Manager.shared.stop()
        tsOn = false
        updateTsBadge()
        MediaKeys.shared.update(title: ch.label, playing: false)
        showOSD(L("km_act_stop"), seconds: 3)
    }

    /** Aucun flux en cours dans l'image principale (arrêt demandé, ou chaîne abandonnée). */
    private var stopped: Bool { main.url == nil }

    /** Image principale : flux direct, ou relais ffmpeg pour une chaîne AC-4 ; détection 4 s plus tard. */
    private func playMain(_ url: String) {
        // Chaîne en cours d'enregistrement au son converti : l'image lit ce fichier (déjà en AC-3), pas de relais
        var u = url
        if Recorder.shared.convTap(for: url) { Ac4Manager.shared.stop() }
        else { u = Ac4Manager.shared.playURL(for: url, name: current?.name ?? "") }
        // Pause en différé : chaînes du tuner, hors relais AC-4 ; chaîne en cours d'enregistrement : son
        // fichier, sans second tuner (même sans l'option)
        tsClock.reset()
        let tap = Recorder.shared.tap(for: url)
        if (Prefs.timeshift || tap != nil) && u == url && url.contains(":5004/auto/"),
           let t = timeshift.url(for: url, rec: tap) {
            u = t
            tsOn = true
        } else {
            timeshift.stop()
            tsOn = false
        }
        updateTsBadge()
        main.play(u)
        ac4Timer?.invalidate()
        ac4URL = url
        ac4Timer = Timer.scheduledTimer(timeInterval: 4, target: self, selector: #selector(ac4Check),
                                        userInfo: nil, repeats: false)
    }

    /** Enregistrement de la chaîne regardée : l'image passe sur le fichier de l'enregistrement, ce qui
        libère son tuner.  Avec le relais AC-4, seulement si l'enregistrement est converti (sinon muet). */
    private func recStarted(_ url: String) {
        guard let ch = current, ch.url == url, main.isPlaying,
              !Ac4Manager.shared.active || Recorder.shared.convTap(for: url) else { return }
        playMain(ch.url)
    }

    /** Fin d'un enregistrement converti de la chaîne regardée : le tuner seul serait muet, le relais reprend. */
    private func recConvEnded(_ url: String) {
        guard let ch = current, ch.url == url, main.isPlaying, Ac4Manager.shared.wants(url) else { return }
        playMain(ch.url)
    }

    /** Image sans aucune piste son lisible par VLC : chaîne notée AC-4, relue par ffmpeg si possible. */
    @objc private func ac4Check() {
        ac4Timer = nil
        let a = Ac4Manager.shared
        guard !a.active, let ch = current, ch.url == ac4URL, main.isPlaying else { return }
        let t = main.trackCodecs()
        let need = Ac4.needsRelay(videoTracks: t.video, audioCodecs: t.audio)
        Ac4Manager.shared.log.write("pistes de « \(ch.name) » : \(main.trackSummary()) → "
            + (t.video == 0 ? "pas d'image, rien à faire" : need ? "AUCUN son lisible : chaîne notée AC-4" : "son lisible par VLC"))
        guard need else { return }
        a.remember(ch.url)
        if a.wants(ch.url) {
            showOSD(L("ac4_converting"))
            play(ch)
        } else {
            showOSD(L("ac4_unplayable"), seconds: 8)
        }
    }

    /** Option AC-4 changée (Paramètres, téléchargement) : la chaîne en cours change de mode si besoin. */
    func ac4SettingsChanged() {
        if soundOnPip, let pc = pipChannel, Ac4Manager.shared.wants(pc.url) != Ac4Manager.shared.pipActive { playPip(pc) }
        guard let ch = current, !stopped, Ac4Manager.shared.wants(ch.url) != Ac4Manager.shared.active else { return }
        play(ch)
    }

    private func showChannelOSD(_ ch: Channel, force: Bool = false) {
        var s = ch.label
        if let p = guide.at(ch) {
            s += "\n\(p.title)  \(hm(p.start)) – \(hm(p.end))"
            if let n = guide.next(ch) { s += "\n" + L("next_prog", hm(n.start), n.title) }
        } else if !force {
            s = L("opening", ch.label)
        }
        if force {   // touche I : heure, résolution, volume
            var st = hm(nowEpoch())
            if !main.resolution.isEmpty { st += "  ·  " + main.resolution }
            st += "  ·  " + (muted ? L("muted") : L("volume_pct", volume))
            s += "\n" + st
            showOSD(s, seconds: TimeInterval(max(4, Prefs.hudSeconds)))
        } else {
            showHUD(s)
        }
    }

    /** Incrustation d'information (zapping, volume) : durée réglable, 0 = aucune. */
    private func showHUD(_ s: String) {
        if Prefs.hudSeconds > 0 { showOSD(s, seconds: TimeInterval(Prefs.hudSeconds)) }
    }

    @objc func showInfo() {
        if let ch = current { showChannelOSD(ch, force: true) }
    }

    /** Format de l'heure changé : heures de la liste et du titre. */
    func refreshTimes() {
        table.reloadData()
        selectCurrentRow()
        updateTitle()
    }

    private func updateTitle() {
        guard let ch = current else { window?.title = "HomeRun Player"; return }
        var t = "HomeRun Player — \(ch.label)"
        if let p = guide.at(ch) { t += " — \(p.title) (\(hm(p.start)) – \(hm(p.end)))" }
        window?.title = t
    }

    private func selectCurrentRow() {
        guard !nav, let c = current, let i = channels.firstIndex(where: { $0.url == c.url }) else { return }
        table.selectRowIndexes(IndexSet(integer: i), byExtendingSelection: false)
        table.scrollRowToVisible(i)
    }

    private func zap(_ d: Int) {
        guard !channels.isEmpty else { return }
        let i = current.flatMap { c in channels.firstIndex { $0.url == c.url } } ?? -1
        let n = channels.count
        var k = ((i + d) % n + n) % n
        for _ in 0..<n where channels[k].drm { k = ((k + d) % n + n) % n }
        play(channels[k])
    }

    @objc func nextChannel() { zap(1) }
    @objc func prevChannel() { zap(-1) }

    @objc private func tableClicked() {
        let r = table.clickedRow >= 0 ? table.clickedRow : table.selectedRow
        guard r >= 0, r < channels.count, channels[r].url != current?.url || stopped else { return }
        play(channels[r])
    }

    private func zapToNumber(_ n: String) {
        let find = { (l: [Channel]) in l.first(where: { $0.num == n }) ?? l.first(where: { $0.num.hasPrefix(n + ".") }) }
        if let ch = find(channels) ?? find(allChannels.filter { !$0.hidden }) {
            play(ch)
        } else {
            showOSD(L("no_channel_num", n))
        }
    }

    @objc private func digitsTimeout() {
        let d = digits
        digits = ""
        if !d.isEmpty { zapToNumber(d) }
    }

    // MARK: pause, pause en différé

    /** Espace : pause / lecture ; avec le différé, l'émission reprend là où elle s'était arrêtée. */
    @objc func togglePause() {
        guard let cur = current else { return }
        if stopped { play(cur); return }
        MediaKeys.shared.update(title: cur.label, playing: !main.isPlaying)
        if tsOn {
            if tsClock.paused { tsClock.resume() } else { tsClock.pause() }
            updateTsBadge()
        }
        main.togglePause()
    }

    /** D, clic sur le compteur, clic droit › Retour au direct. */
    @objc func backToLive() {
        guard let ch = current, tsOn, tsClock.active() else { return }
        play(ch)
        showOSD(L("ts_live"))
    }

    /** Compteur (toutes les 500 ms) ; différé maximal atteint : la lecture reprend. */
    @objc private func tsTick() {
        guard tsOn else { if !tsBadge.isHidden { tsBadge.isHidden = true }; return }
        if tsClock.mustResume() {
            tsClock.resume()
            if !main.isPlaying { main.togglePause() }
            showOSD(L("ts_max"), seconds: 6)
        }
        updateTsBadge()
    }

    private func updateTsBadge() {
        guard tsOn, tsClock.active() else { tsBadge.isHidden = true; return }
        let t = TimeshiftClock.format(tsClock.delay())
        tsBadge.title = "  " + (tsClock.paused ? L("ts_paused", t) : L("ts_delay", t)) + "  "
        tsBadge.toolTip = L("ts_live") + " (D)"
        tsBadge.isHidden = false
    }

    /** Option changée dans les Paramètres : la chaîne en cours repart avec ou sans le différé. */
    func timeshiftSettingChanged() {
        guard let ch = current, !stopped, tsOn != (Prefs.timeshift && ch.isTuner) else { return }
        play(ch)
    }

    /** Clic droit sur l'image : tout ce que fait la barre de commandes, qui peut être masquée. */
    private func videoMenu() -> NSMenu {
        let m = NSMenu()
        let live = ClosureMenuItem(L("ts_live") + "  (D)", enabled: tsOn && tsClock.active()) { [weak self] in
            self?.backToLive()
        }
        m.autoenablesItems = false
        // Pas de barre de commandes (réglage « Masquée » ou interface masquée) : le menu contient toutes ses fonctions ;
        // sinon, le menu court.
        let all = Prefs.barMode == 2 || uiHidden
        if all {
            let chg = NSMenuItem(title: L("pip_change"), action: nil, keyEquivalent: "")
            chg.submenu = channelsMenu(checked: current) { [weak self] ch in self?.play(ch) }
            chg.isEnabled = !channels.isEmpty
            m.addItem(chg)
            m.addItem(ClosureMenuItem(L("menu_prev") + "  (↑)") { [weak self] in self?.prevChannel() })
            m.addItem(ClosureMenuItem(L("menu_next") + "  (↓)") { [weak self] in self?.nextChannel() })
            m.addItem(.separator())
            m.addItem(ClosureMenuItem(L("km_act_pause"), enabled: current != nil) { [weak self] in self?.togglePause() })
        }
        m.addItem(live)
        m.addItem(ClosureMenuItem(L("km_act_stop") + "  (X)", enabled: !stopped) { [weak self] in self?.stopPlayback() })
        m.addItem(ClosureMenuItem(L("km_act_last") + "  (⌫)", enabled: !previousURL.isEmpty) { [weak self] in self?.playLast() })
        if all {
            m.addItem(ClosureMenuItem(L("menu_mute") + "  (M)", checked: muted) { [weak self] in self?.toggleMute() })
            let vol = NSMenuItem(title: L("volume_pct", volume), action: nil, keyEquivalent: "")
            let vm = NSMenu()
            for v in stride(from: 200, through: 0, by: -25) {
                vm.addItem(ClosureMenuItem("\(v) %", checked: volume == v) { [weak self] in
                    guard let self = self else { return }
                    self.changeVolume(v - self.volume)
                })
            }
            vol.submenu = vm
            m.addItem(vol)
        }
        m.addItem(.separator())
        if all {
            m.addItem(ClosureMenuItem(L("btn_guide") + "  (G)") { [weak self] in self?.openGuide() })
            let rec = NSMenuItem(title: L("km_act_record"), action: nil, keyEquivalent: "")
            if let c = current { rec.submenu = recordMenu(for: c) } else { rec.isEnabled = false }
            m.addItem(rec)
            m.addItem(ClosureMenuItem(L("btn_recs") + "  (E)") { [weak self] in self?.openRecordings() })
        }
        let slp = NSMenuItem(title: sleep.menuTitle, action: nil, keyEquivalent: "")
        slp.submenu = sleep.menu()
        slp.state = sleep.end > 0 ? .on : .off
        m.addItem(slp)
        let lang = NSMenuItem(title: L("lang_title"), action: nil, keyEquivalent: "")
        lang.submenu = Tracks.menu(soundPlayer) { [weak self] name in self?.showOSD(name) }
        m.addItem(lang)
        // Format d'image et désentrelacement (aussi dans ⚙ Paramètres)
        let asp = NSMenuItem(title: L("set_aspect"), action: nil, keyEquivalent: "")
        let am = NSMenu()
        for (k, a) in ["", "16:9", "4:3", "16:10", "21:9", "235:100"].enumerated() {
            let t = k == 0 ? L("aspect_default_0") : (a == "235:100" ? "2.35:1" : a)
            am.addItem(ClosureMenuItem(t, checked: Prefs.aspect == a) { [weak self] in
                Prefs.aspect = a
                self?.main.applyAspect()
                self?.pip?.applyAspect()
            })
        }
        asp.submenu = am
        m.addItem(asp)
        let dei = NSMenuItem(title: L("set_deint"), action: nil, keyEquivalent: "")
        let dm = NSMenu()
        for (k, v) in ["off", "yadif", "yadif2x", "bob", "linear", "blend"].enumerated() {
            dm.addItem(ClosureMenuItem(L("deint_labels_\(k)"), checked: Prefs.deinterlace == v) { [weak self] in
                Prefs.deinterlace = v
                self?.main.rebuildIfNeeded()
                self?.pip?.rebuildIfNeeded()
            })
        }
        dei.submenu = dm
        m.addItem(dei)
        m.addItem(.separator())
        if all {
            let pm = NSMenuItem(title: L("pip_title"), action: nil, keyEquivalent: "")
            pm.submenu = pipMenu()
            m.addItem(pm)
        } else {
            m.addItem(ClosureMenuItem(L("btn_pip")) { [weak self] in self?.pipClicked() })
        }
        m.addItem(ClosureMenuItem(L("side_on") + "  (J)", checked: sideOn) { [weak self] in self?.toggleSide() })
        m.addItem(ClosureMenuItem(L("btn_full")) { [weak self] in self?.toggleFullScreen() })
        let szi = NSMenuItem(title: L("size_menu"), action: nil, keyEquivalent: "")
        szi.submenu = sizeMenu()
        m.addItem(szi)
        m.addItem(ClosureMenuItem(L("thin_border") + "  (B)", checked: Prefs.thinBorder) { [weak self] in self?.toggleThin() })
        m.addItem(ClosureMenuItem(L("menu_list") + "  (C)") { [weak self] in self?.toggleList() })
        m.addItem(ClosureMenuItem(L("btn_settings") + "  (S)") { [weak self] in self?.openSettings() })
        m.addItem(ClosureMenuItem(L("top_on") + "  (A)", checked: Prefs.topmost) { [weak self] in self?.toggleTopmost() })
        m.addItem(ClosureMenuItem(L("menu_hide_ui") + "  (H)", checked: uiHidden) { [weak self] in self?.toggleInterface() })
        m.addItem(.separator())
        m.addItem(ClosureMenuItem(L("keys_title") + "  (F1)") { [weak self] in self?.showKeys() })
        m.addItem(ClosureMenuItem(L("about_title")) { AppDelegate.shared.menuAbout() })
        return m
    }

    // MARK: volume

    private func applyVolumes() {
        let v = muted ? 0 : volume
        main.setVolume(soundOnPip ? 0 : v)
        pip?.setVolume(soundOnPip ? v : 0)
        pip?.view.layer?.borderColor = (soundOnPip ? NSColor.systemOrange : NSColor.white.withAlphaComponent(0.7)).cgColor
        pip?.view.layer?.borderWidth = soundOnPip ? 3 : 1
        main.view.layer?.borderColor = (soundOnPip ? NSColor.white.withAlphaComponent(0.7) : NSColor.systemOrange).cgColor
        main.view.layer?.borderWidth = sideOn ? (soundOnPip ? 1 : 3) : 0
    }

    /** Badges TV / PIP de la liste à refaire (PIP ouvert, fermé, son déplacé, chaîne changée). */
    private func pipListChanged() {
        table.reloadData()
        selectCurrentRow()
    }

    private func updateMuteButton() {
        muteBtn?.title = muted ? "🔇" : "🔊"
    }

    @objc private func volumeChanged() {
        volume = volSlider.integerValue
        muted = false
        Prefs.volume = volume
        Prefs.muted = false
        updateMuteButton()
        applyVolumes()
    }

    func changeVolume(_ d: Int) {
        volume = max(0, min(200, volume + d))
        muted = false
        volSlider.integerValue = volume
        Prefs.volume = volume
        Prefs.muted = false
        updateMuteButton()
        applyVolumes()
        showHUD(L("volume_pct", volume))
    }

    @objc func toggleMute() {
        muted.toggle()
        Prefs.muted = muted
        updateMuteButton()
        applyVolumes()
        showHUD(muted ? L("muted") : L("unmuted"))
    }

    // MARK: OSD

    func showOSD(_ text: String, seconds: TimeInterval = 4) {
        osd.stringValue = " " + text.replacingOccurrences(of: "\n", with: " \n ") + " "
        osd.isHidden = false
        NSObject.cancelPreviousPerformRequests(withTarget: self, selector: #selector(hideOSD), object: nil)
        perform(#selector(hideOSD), with: nil, afterDelay: seconds)
    }

    @objc private func hideOSD() { osd.isHidden = true }

    private func updateRecBadge() {
        let n = Recorder.shared.active.count
        let here = current.map { Recorder.shared.isRecording($0.url) } ?? false
        recBadge.stringValue = here ? L("rec_indicator") : (n > 0 ? "● \(n)" : "")
        recBadge.isHidden = n == 0
        recBtn?.contentTintColor = here ? .systemRed : nil
    }

    // MARK: liste (NSTableView)

    func numberOfRows(in tableView: NSTableView) -> Int { channels.count }

    /** Image de l'émission en cours, à défaut le logo de la chaîne. */
    private func setThumb(_ c: ChannelCell, _ ch: Channel) {
        let on = Prefs.thumbs && Prefs.showGuide && !guide.channels.isEmpty
        c.showThumb(on)
        guard on else { c.thumb.image = nil; return }
        let img = guide.at(ch)?.image ?? "", u = img.isEmpty ? (guide.guideCh(ch)?.logo ?? "") : img
        c.thumb.image = u.isEmpty ? nil : Logos.shared.get(u, mini: true, ready: { [weak self] in self?.refreshThumbs() })
    }

    /** Une miniature est arrivée : les lignes visibles sont complétées, et demandent les suivantes. */
    private func refreshThumbs() {
        table.enumerateAvailableRowViews { [weak self] _, row in
            guard let self = self, row >= 0, row < self.channels.count,
                  let c = self.table.view(atColumn: 0, row: row, makeIfNecessary: false) as? ChannelCell else { return }
            self.setThumb(c, self.channels[row])
        }
    }

    func tableView(_ tableView: NSTableView, viewFor tableColumn: NSTableColumn?, row: Int) -> NSView? {
        let id = NSUserInterfaceItemIdentifier("cell")
        let c = (tableView.makeView(withIdentifier: id, owner: nil) as? ChannelCell) ?? {
            let n = ChannelCell(frame: .zero)
            n.identifier = id
            return n
        }()
        let ch = channels[row]
        let rec = Recorder.shared.isRecording(ch.url) ? "● " : ""
        c.title.stringValue = rec + ch.label
        if Prefs.showGuide, let p = guide.at(ch) {
            c.sub.stringValue = "\(hm(p.start))  \(p.title)"
            c.progress.fraction = progFraction(start: p.start, end: p.end, now: nowEpoch())
            c.progress.isHidden = false
        } else {
            c.sub.stringValue = ""
            c.progress.isHidden = true
        }
        setThumb(c, ch)
        // PIP actif : « TV » (image principale) et « PIP » ; ♪ = celle qui a le son   (↔ badges de src/vlcmaster.c)
        var b = "", col = NSColor.clear
        if pip != nil, let pc = pipChannel, ch.url == pc.url {
            b = "PIP"; col = .systemOrange
        } else if pip != nil, ch.url == current?.url {
            b = L("badge_tv"); col = .systemBlue
        }
        if !b.isEmpty && (ch.url == pipChannel?.url) == soundOnPip { b = "♪ " + b }
        c.badge.stringValue = b.isEmpty ? "" : " \(b) "
        c.badge.layer?.backgroundColor = col.cgColor
        c.badge.isHidden = b.isEmpty
        return c
    }

    func menuNeedsUpdate(_ menu: NSMenu) {
        menu.removeAllItems()
        let r = table.clickedRow
        if r >= 0, r < channels.count {
            let ch = channels[r]
            menu.addItem(ClosureMenuItem(L("ctx_play")) { [weak self] in self?.play(ch) })
            menu.addItem(ClosureMenuItem(L("ctx_pip")) { [weak self] in self?.openPip(ch) })
            menu.addItem(ClosureMenuItem(L("ctx_rec")) { [weak self] in
                guard let self = self else { return }
                self.recordMenu(for: ch).popUp(positioning: nil, at: NSEvent.mouseLocation, in: nil)
            })
            menu.addItem(.separator())
            menu.addItem(ClosureMenuItem(L("ch_menu_rename")) { AppDelegate.shared.showChannels(select: ch.url, rename: true) })
            menu.addItem(ClosureMenuItem(L("ch_menu_hide")) { [weak self] in
                guard let self = self else { return }
                var v = self.allChannels
                if let i = v.firstIndex(where: { $0.url == ch.url }) { v[i].hidden = true }
                self.channelsEdited(v)
            })
        }
        // Liens YouTube / Dailymotion / Twitch : option proposée seulement si la playlist en a
        if allChannels.contains(where: { $0.isWebLink }) {
            if !menu.items.isEmpty { menu.addItem(.separator()) }
            menu.addItem(ClosureMenuItem(L("ctx_show_web"), checked: Prefs.showWeb) { [weak self] in
                self?.toggleShowWeb()
            })
        }
    }

    @objc func toggleList() {
        if uiHidden { toggleInterface(); return }          // tout revient
        listBox.isHidden.toggle()
        if !fullScreen { Prefs.showList = !listBox.isHidden }
        fitApply()
    }

    // MARK: enregistrement

    /** Menu des durées d'enregistrement d'une chaîne (ou arrêt si elle est déjà enregistrée). */
    func recordMenu(for ch: Channel) -> NSMenu {
        let m = NSMenu(title: L("rec_title", ch.name))
        if let r = Recorder.shared.active.first(where: { $0.url == ch.url }) {
            m.addItem(ClosureMenuItem(L("rec_stop_one", ch.name)) { Recorder.shared.stop(r) })
            return m
        }
        let now = nowEpoch()
        if let p = guide.at(ch) {
            let end = p.end + Prefs.recPost
            m.addItem(ClosureMenuItem(L("rec_until_end", p.title, hm(end))) { [weak self] in
                self?.startRecording(ch, title: p.title, endAt: end)
            })
        }
        for min in [30, 60, 120, 180] {
            m.addItem(ClosureMenuItem(L("rec_for", Naming.duration(min * 60))) { [weak self] in
                self?.startRecording(ch, title: self?.guide.at(ch)?.title, endAt: now + min * 60)
            })
        }
        m.addItem(ClosureMenuItem(L("rec_unlimited")) { [weak self] in
            self?.startRecording(ch, title: self?.guide.at(ch)?.title, endAt: 0)
        })
        return m
    }

    func startRecording(_ ch: Channel, title: String?, endAt: Int) {
        if drmRefuse(ch) { return }
        let r = Recorder.shared.start(channel: ch, title: title, endAt: endAt)
        var s = endAt > 0 ? L("rec_started_until", ch.name, hm(endAt)) : L("rec_started", ch.name)
        if r.ac4 { s += " · " + L("rec_ac4_conv") }
        showOSD(s)
        table.reloadData()
        selectCurrentRow()
    }

    /** Menu d'un bouton de la barre : sur le bouton, ou à l'endroit de la souris quand la barre est masquée. */
    private func popMenu(_ m: NSMenu, at b: NSButton) {
        if b.window != nil && !b.isHiddenOrHasHiddenAncestor {
            m.popUp(positioning: nil, at: NSPoint(x: 0, y: b.bounds.height + 4), in: b)
        } else {
            m.popUp(positioning: nil, at: NSEvent.mouseLocation, in: nil)
        }
    }

    @objc func recordClicked() {
        guard let ch = current else { return }
        if let r = Recorder.shared.active.first(where: { $0.url == ch.url }) {
            if UI.alert(L("rec_stop_confirm"), r.chName, buttons: [L("rec_stop"), L("cancel")]) == 0 {
                Recorder.shared.stop(r)
            }
            return
        }
        popMenu(recordMenu(for: ch), at: recBtn)
    }

    // MARK: arrêt auto

    @objc private func sleepClicked() { popMenu(sleep.menu(), at: sleepBtn) }

    var isPlaying: Bool { !stopped }

    /** Fin de l'émission en cours de l'image principale, nil si elle est inconnue. */
    func programEnd() -> Int? { current.flatMap { guide.at($0)?.end } }

    func updateSleepButton() {
        guard let k = barTitles.firstIndex(where: { $0.btn === sleepBtn }) else { return }
        barTitles[k].full = sleep.buttonTitle(compact: false)
        barTitles[k].icon = sleep.buttonTitle(compact: true)
        barTitles[k].btn.title = compact ? barTitles[k].icon : barTitles[k].full
    }

    // MARK: langues

    var soundPlayer: TVPlayer { soundOnPip ? (pip ?? main) : main }

    @objc func showLangMenu() {
        let m = Tracks.menu(soundPlayer) { [weak self] name in self?.showOSD(name) }
        popMenu(m, at: langBtn)
    }

    @objc func cycleAudio() {
        showOSD(Tracks.cycleAudio(soundPlayer) ?? L("trk_none"))
    }

    @objc func cycleSpu() {
        showOSD(Tracks.cycleSpu(soundPlayer) ?? L("trk_none"))
    }

    // MARK: PIP

    func openPip(_ ch: Channel) {
        if drmRefuse(ch) { return }
        if pip == nil {
            let p = TVPlayer()
            p.view.onClick = { [weak self] e in self?.pressPip(e) }
            p.view.onDoubleClick = { [weak self] in self?.swapPip() }
            p.view.onCorner = { [weak self] e in self?.dragCorner(e) == true }   // encart posé sur un coin ou un bord : aussi
            p.view.onRightClick = { [weak self] e in
                guard let self = self else { return }
                NSMenu.popUpContextMenu(self.pipMenu(), with: e, for: p.view)
            }
            p.onRetry = { [weak self] n in self?.showOSD(L("pip_title") + " — " + L("retrying", n)) }
            p.onFailed = { [weak self] in
                self?.showOSD(Ac4Manager.shared.pipFailText ?? L("cannot_play", self?.pipChannel?.name ?? ""), seconds: 10)
            }
            p.onTracksChanged = { [weak self, weak p] in
                guard let self = self, let p = p, self.soundOnPip else { return }
                Tracks.applyPrefs(p)
            }
            p.view.wantsLayer = true
            p.view.layer?.borderColor = NSColor.white.withAlphaComponent(0.7).cgColor
            p.view.layer?.borderWidth = 1
            video.addSubview(p.view, positioned: .below, relativeTo: osd)
            pipBar.isHidden = true
            pipBar.onStep = { [weak self] d in self?.pipBarWake(); self?.zapPip(d) }
            pipBar.onList = { [weak self] in
                guard let self = self else { return }
                let m = self.channelsMenu { [weak self] ch in self?.openPip(ch) }
                m.popUp(positioning: m.items.first { $0.state == .on }, at: NSPoint(x: 34, y: self.pipBar.bounds.height), in: self.pipBar)
            }
            video.addSubview(pipBar, positioned: .above, relativeTo: p.view)
            pip = p
        }
        pipChannel = ch
        pipBar.setName(ch.label)
        Prefs.pipOn = true
        Prefs.pipLast = ch.url
        pip?.rebuildIfNeeded()
        playPip(ch)
        applyVolumes()
        layoutVideo()
        if sideOn { fitApply() }
        pipListChanged()
    }

    /** Encart : flux direct, ou relais ffmpeg si on l'écoute et que son son est en AC-4 ; détection 4 s plus tard. */
    private func playPip(_ ch: Channel) {
        let a = Ac4Manager.shared
        var u = ch.url
        if soundOnPip { u = a.pipURL(for: ch.url, name: ch.name) } else { a.stopPip() }
        pip?.play(u)
        pipAc4Timer?.invalidate()
        pipAc4Timer = Timer.scheduledTimer(timeInterval: 4, target: self, selector: #selector(pipAc4Check),
                                           userInfo: nil, repeats: false)
    }

    /** Encart quelques secondes après son image, et quand on lui donne le son : AC-4 → relu par ffmpeg.
        Pas écouté : rien à convertir. */
    @objc private func pipAc4Check() {
        pipAc4Timer?.invalidate()
        pipAc4Timer = nil
        let a = Ac4Manager.shared
        guard !a.pipActive, let p = pip, let ch = pipChannel, p.isPlaying else { return }
        if !a.isKnown(ch.url) {
            let t = p.trackCodecs()
            guard Ac4.needsRelay(videoTracks: t.video, audioCodecs: t.audio) else { return }
            a.log.write("pistes de « \(ch.name) » (encart) : \(p.trackSummary()) → AUCUN son lisible : chaîne notée AC-4")
            a.remember(ch.url)
        }
        guard soundOnPip else { return }
        if a.wants(ch.url) {
            showOSD(L("ac4_converting"))
            playPip(ch)
        } else {
            showOSD(L("ac4_unplayable"), seconds: 8)
        }
    }

    /** Deux images de même taille côte à côte (pas quand l'image principale est dans sa fenêtre flottante). */
    private var sideOn: Bool { pip != nil && Prefs.pipSide && floatPanel == nil }

    /** J : côte à côte, ou retour à l'encart.  PIP fermé : l'ouvre ainsi, sur sa dernière chaîne ou la suivante.   (↔ SideToggle) */
    @objc func toggleSide() {
        if pip == nil {
            guard !channels.isEmpty else { return }
            let i = channels.firstIndex { $0.url == current?.url } ?? -1
            let last = channels.first { $0.url == Prefs.pipLast && $0.url != current?.url && !$0.drm }
            let n = channels.count
            guard let ch = last ?? (1...n).map({ channels[(i + $0) % n] }).first(where: { !$0.drm }) else { return }
            Prefs.pipSide = true
            openPip(ch)
            return
        }
        Prefs.pipSide.toggle()
        applyVolumes()
        layoutVideo()
        fitApply()
        showOSD(Prefs.pipSide ? L("side_on") : L("pip_title"))
    }

    /** Encart resté ouvert la dernière fois : rouvert sur sa chaîne.   (↔ PipResume) */
    private func resumePip() {
        guard pip == nil, Prefs.pipOn, let ch = channels.first(where: { $0.url == Prefs.pipLast }), ch.url != current?.url else { return }
        openPip(ch)
    }

    /** forget : fermé par l'utilisateur, il ne sera pas rouvert au démarrage. */
    func closePip(forget: Bool = true) {
        if forget { Prefs.pipOn = false }
        pipAc4Timer?.invalidate()
        pipAc4Timer = nil
        pip?.close()
        Ac4Manager.shared.stopPip()
        pip?.view.removeFromSuperview()
        pipBar.removeFromSuperview()
        pip = nil
        pipChannel = nil
        soundOnPip = false
        applyVolumes()
        layoutVideo()
        if forget, Prefs.pipSide { fitApply() }
        pipListChanged()
    }

    func setSound(pip toPip: Bool) {
        guard toPip != soundOnPip, toPip == false || pip != nil else { return }
        soundOnPip = toPip
        applyVolumes()
        pipListChanged()
        showOSD(sideOn ? L(toPip ? "side_sound_right" : "side_sound_left") : toPip ? L("pip_sound_pip") : L("pip_sound_main"))
        if toPip { pipAc4Check() }
    }

    /** Inverse les chaînes de l'image principale et de l'encart. */
    func swapPip() {
        guard pip != nil, let pc = pipChannel, let mc = current else { return }
        soundOnPip = false
        pipChannel = mc
        playPip(mc)
        pipBar.setName(mc.label)
        Prefs.pipLast = mc.url
        previousURL = mc.url
        current = pc
        playMain(pc.url)
        Prefs.lastChannel = pc.url
        applyVolumes()
        pipListChanged()
        updateTitle()
        updateRecBadge()
    }

    /** Chaîne précédente ou suivante dans l'encart, sans toucher au son ; celle de l'image principale est sautée.   (↔ PipZap) */
    private func zapPip(_ d: Int) {
        guard pip != nil, !channels.isEmpty else { return }
        let n = channels.count
        var i = channels.firstIndex { $0.url == pipChannel?.url } ?? (d > 0 ? -1 : 0)
        for _ in 0..<n {
            i = (i + d + n) % n
            if channels[i].url != current?.url && !channels[i].drm { break }
        }
        if channels[i].url != pipChannel?.url { openPip(channels[i]) }
    }

    /** Barre de l'encart en bas de son image. */
    private func placePipBar() {
        guard let p = pip, pipBar.superview != nil else { return }
        let f = p.view.frame, e: CGFloat = soundOnPip ? 3 : 1
        pipBar.frame = NSRect(x: f.minX + e, y: f.minY + e, width: max(0, f.width - 2 * e), height: 26)
        if pipDragging { pipBar.isHidden = true }
    }

    /** Montre la barre, cachée 2,5 s après le dernier mouvement. */
    private func pipBarWake() {
        guard pip != nil, !pipDragging else { return }
        placePipBar()
        pipBar.isHidden = false
        NSObject.cancelPreviousPerformRequests(withTarget: self, selector: #selector(pipBarOff), object: nil)
        perform(#selector(pipBarOff), with: nil, afterDelay: 2.5)
    }

    @objc private func pipBarOff() { pipBar.isHidden = true }

    /** Clic sur l'encart : le son.  Tiré, il suit la souris et se cale dans le coin le plus proche.   (↔ PipDrag, PipDrop) */
    private func pressPip(_ e: NSEvent) {
        guard let w = window, e.window === w, let p = pip, !sideOn else { setSound(pip: true); return }
        let from = NSEvent.mouseLocation, org = p.view.frame.origin
        while let ev = w.nextEvent(matching: [.leftMouseDragged, .leftMouseUp]), ev.type != .leftMouseUp {
            let m = NSEvent.mouseLocation, dx = m.x - from.x, dy = m.y - from.y
            if !pipDragging, abs(dx) < 4, abs(dy) < 4 { continue }
            guard pip === p else { break }                                     // encart fermé entre-temps
            pipDragging = true
            pipBar.isHidden = true
            NSCursor.closedHand.set()
            let b = video.bounds, s = p.view.frame.size
            p.view.setFrameOrigin(NSPoint(x: min(max(org.x + dx, 0), max(0, b.width - s.width)),
                                          y: min(max(org.y + dy, 0), max(0, b.height - s.height))))
        }
        guard pipDragging else { setSound(pip: true); return }
        pipDragging = false
        NSCursor.arrow.set()
        let f = p.view.frame, b = video.bounds
        let right = f.midX > b.midX, top = f.midY > b.midY
        pipCorner = top ? (right ? 3 : 2) : (right ? 0 : 1)                     // mêmes numéros que layoutVideo
        Prefs.pipCorner = pipCorner
        layoutVideo()
    }

    private func channelsMenu(checked: Channel? = nil, _ pick: @escaping (Channel) -> Void) -> NSMenu {
        let m = NSMenu()
        for ch in channels {
            m.addItem(ClosureMenuItem(ch.label, checked: ch.url == (checked ?? pipChannel)?.url) { pick(ch) })
        }
        return m
    }

    private func pipMenu() -> NSMenu {
        let m = NSMenu(title: L("pip_title"))
        if pip == nil {
            let h = NSMenuItem(title: L("pip_choose"), action: nil, keyEquivalent: "")
            h.isEnabled = false
            m.autoenablesItems = false
            m.addItem(h)
            for ch in channels {
                m.addItem(ClosureMenuItem("   " + ch.label) { [weak self] in self?.openPip(ch) })
            }
        } else {
            m.addItem(ClosureMenuItem(sideOn ? L(soundOnPip ? "side_sound_left" : "side_sound_right") : soundOnPip ? L("pip_sound_to_main") : L("pip_sound_to_pip")) { [weak self] in
                guard let self = self else { return }
                self.setSound(pip: !self.soundOnPip)
            })
            m.addItem(.separator())
            let change = NSMenuItem(title: L("pip_change"), action: nil, keyEquivalent: "")
            change.submenu = channelsMenu { [weak self] ch in self?.openPip(ch) }
            m.addItem(change)
            m.addItem(ClosureMenuItem(L("pip_swap")) { [weak self] in self?.swapPip() })
            m.addItem(ClosureMenuItem(L("side_on") + "  (J)", checked: Prefs.pipSide) { [weak self] in self?.toggleSide() })
            if !Prefs.pipSide { m.addItem(ClosureMenuItem(L("pip_move")) { [weak self] in
                guard let self = self else { return }
                self.pipCorner = (self.pipCorner + 1) % 4
                Prefs.pipCorner = self.pipCorner
                self.layoutVideo()
            }) }
            let sz = NSMenuItem(title: L("pip_size_menu"), action: nil, keyEquivalent: "")
            let sm = NSMenu()
            for v in stride(from: 15, through: 50, by: 5) {
                sm.addItem(ClosureMenuItem("\(v) %", checked: Prefs.pipSize == v) { [weak self] in
                    Prefs.pipSize = v
                    self?.layoutVideo()
                })
            }
            sz.submenu = sm
            if !Prefs.pipSide { m.addItem(sz) }
            m.addItem(ClosureMenuItem(L("pip_close")) { [weak self] in self?.closePip() })
        }
        m.addItem(.separator())
        m.addItem(ClosureMenuItem(floatPanel == nil ? L("pip_float") : L("pip_float_back")) { [weak self] in
            self?.toggleFloating()
        })
        return m
    }

    @objc func pipClicked() {
        popMenu(pipMenu(), at: pipBtn)
    }

    /**
     * « PIP système » : VLCKit 3 ne gère pas le PIP de macOS (AVKit) ; l'image principale
     * passe dans une petite fenêtre flottante, au-dessus des autres applis et des espaces.
     */
    @objc func toggleFloating() {
        if let p = floatPanel {
            p.close()   // windowWillClose remet l'image en place
            return
        }
        let p = NSPanel(contentRect: NSRect(x: 0, y: 0, width: 480, height: 270),
                        styleMask: [.titled, .closable, .resizable, .utilityWindow, .nonactivatingPanel],
                        backing: .buffered, defer: false)
        p.title = current?.label ?? "HomeRun Player"
        p.level = .floating
        p.isFloatingPanel = true
        p.hidesOnDeactivate = false
        p.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]
        p.isReleasedWhenClosed = false
        p.delegate = self
        p.contentAspectRatio = NSSize(width: 16, height: 9)
        if let scr = NSScreen.main?.visibleFrame {
            p.setFrameOrigin(NSPoint(x: scr.maxX - 500, y: scr.minY + 20))
        }
        main.view.removeFromSuperview()
        main.view.frame = p.contentView?.bounds ?? .zero
        main.view.autoresizingMask = [.width, .height]
        p.contentView?.addSubview(main.view)
        floatPanel = p
        applyVolumes()
        layoutVideo()
        p.orderFrontRegardless()
    }

    /** Fermer la fenêtre principale quitte l'appli (avec confirmation si enregistrements). */
    func windowShouldClose(_ sender: NSWindow) -> Bool {
        if sender === window {
            NSApp.terminate(nil)
            return false
        }
        return true
    }

    func windowWillClose(_ notification: Notification) {
        guard let p = notification.object as? NSPanel, p === floatPanel else { return }
        main.view.removeFromSuperview()
        main.view.autoresizingMask = []
        video.addSubview(main.view, positioned: .below, relativeTo: nil)
        floatPanel = nil
        applyVolumes()
        layoutVideo()
    }

    // MARK: plein écran

    @objc func toggleFullScreen() {
        if !fullScreen, let w = window, !w.styleMask.contains(.titled) { setTitled(true) }   // bordure fine suspendue
        window?.toggleFullScreen(nil)
    }

    func windowWillEnterFullScreen(_ notification: Notification) {
        fullScreen = true
        navClose()
        listBox.isHidden = true
        barPeek = false
        updateBar()
    }

    func windowDidExitFullScreen(_ notification: Notification) {
        fullScreen = false
        navClose()
        listBox.isHidden = uiHidden || !Prefs.showList
        barPeek = false
        updateBar()
        applyThin()
        fitApply()
    }

    // MARK: interface masquée, barre de commandes

    /** La barre se masque seule en plein écran, interface masquée (H) et, si l'option est active, en bordure fine. */
    private var barAuto: Bool {
        uiHidden || (Prefs.barMode != 1 && (Prefs.barMode == 2 || fullScreen || (Prefs.thinBorder && Prefs.thinBar)))
    }

    /** Barre fixe : sous l'image.  Barre qui se masque : par-dessus l'image, qui garde sa taille et sa place. */
    private func updateBar() {
        if barAuto != barOver, let cv = window?.contentView {
            barOver = barAuto
            NSLayoutConstraint.deactivate(barCons)
            bar.removeFromSuperview()
            let to: NSView = barOver ? cv : root
            if barOver { cv.addSubview(bar, positioned: .above, relativeTo: root) } else { root.addArrangedSubview(bar) }
            barCons = [bar.leadingAnchor.constraint(equalTo: to.leadingAnchor), bar.trailingAnchor.constraint(equalTo: to.trailingAnchor)]
            if barOver { barCons.append(bar.bottomAnchor.constraint(equalTo: cv.bottomAnchor)) }
            NSLayoutConstraint.activate(barCons)
            bar.wantsLayer = true
        }
        bar.effectiveAppearance.performAsCurrentDrawingAppearance {
            bar.layer?.backgroundColor = barOver ? NSColor.windowBackgroundColor.cgColor : nil
        }
        bar.isHidden = barAuto && !barPeek
        layoutVideo()                              // encart au-dessus de la barre passagère
    }

    /** H : liste et barre masquées, ou de retour. */
    @objc func toggleInterface() {
        uiHidden.toggle()
        navClose()
        barPeek = false
        updateBar()
        if !fullScreen { listBox.isHidden = uiHidden || !Prefs.showList }
        fitApply()
    }

    /** F1, ⌘? : liste des raccourcis. */
    @objc func showKeys() {
        let a = NSAlert()
        a.messageText = L("keys_title")
        let t = UI.label(L("keys_help"), size: 12)
        t.maximumNumberOfLines = 0
        t.translatesAutoresizingMaskIntoConstraints = true
        t.setFrameSize(t.fittingSize)
        a.accessoryView = t
        a.addButton(withTitle: L("ok"))
        a.runModal()
    }

    private func barTitle(_ b: NSButton, _ t: String) {
        guard let i = barTitles.firstIndex(where: { $0.btn === b }) else { b.title = t; return }
        barTitles[i].full = t
        b.title = compact ? barTitles[i].icon : t
        if !compact { barFull = bar.fittingSize.width }
    }

    private func setCompact(_ on: Bool) {
        compact = on
        for x in barTitles { x.btn.title = on ? x.icon : x.full }
        volWidth.constant = on ? 70 : 110
    }

    /** Fenêtre trop étroite pour les libellés : icônes seules (les noms restent dans les infobulles). */
    private func updateCompact() {
        let w = root.bounds.width
        guard w > 1, barFull > 0, (w < barFull) != compact else { return }
        setCompact(!compact)
        if !compact { barFull = bar.fittingSize.width }
    }

    // MARK: premier plan, bordure fine, tailles prédéfinies   (↔ SetTopmost, SetThin, ApplySizePreset)

    private func applyTopmost() {
        window?.level = Prefs.topmost ? .floating : .normal
        if let b = topBtn {
            if let i = barTitles.firstIndex(where: { $0.btn === b }) { barTitles[i].icon = Prefs.topmost ? "▲" : "▽" }
            barTitle(b, Prefs.topmost ? L("btn_top_on") : L("btn_top_off"))
        }
        topBtn?.state = Prefs.topmost ? .on : .off
    }

    @objc func toggleTopmost() {
        Prefs.topmost.toggle()
        applyTopmost()
        showOSD(Prefs.topmost ? L("top_on") : L("top_off"), seconds: 3)
    }

    /** Fenêtre sans barre de titre (liseré de 2 px) ou normale ; l'image garde sa taille. */
    private func setTitled(_ on: Bool) {
        guard let w = window, w.styleMask.contains(.titled) != on else { return }
        let cr = w.contentRect(forFrameRect: w.frame)
        w.styleMask = on ? [.titled, .closable, .miniaturizable, .resizable] : [.borderless, .miniaturizable, .resizable]
        w.setFrame(w.frameRect(forContentRect: cr), display: true)
        w.contentView?.wantsLayer = true
        w.contentView?.layer?.borderWidth = on ? 0 : 2
        w.contentView?.layer?.borderColor = NSColor.gray.cgColor
        w.hasShadow = true
        if w.isVisible { w.makeKeyAndOrderFront(nil) }
    }

    private func applyThin() {
        if !fullScreen { setTitled(!Prefs.thinBorder) }
        barPeek = false
        updateBar()
    }

    @objc func toggleThin() {
        Prefs.thinBorder.toggle()
        if fullScreen { return }   // appliquée en sortant du plein écran
        applyThin()
        fitApply()
        if Prefs.thinBorder { showOSD(L("thin_on"), seconds: 4) }
    }

    private func updateSizeButton() {
        let ps = SizePresets.parse(Prefs.sizes)
        let i = Prefs.sizeIndex
        if let b = sizeBtn { barTitle(b, i >= 0 && i < ps.count ? "▣ " + ps[i].label : L("btn_size")) }
    }

    /** Taille suivante (clic, touche Z) ; ⌥-clic : la liste. */
    @objc func sizeClicked() {
        if let e = NSApp.currentEvent, e.modifierFlags.contains(.option) || e.type == .rightMouseUp {
            popMenu(sizeMenu(), at: sizeBtn)
        } else {
            nextSize()
        }
    }

    @objc func nextSize() {
        let n = SizePresets.parse(Prefs.sizes).count
        applySize(n == 0 ? 0 : (Prefs.sizeIndex + 1) % n)
    }

    func sizeMenu() -> NSMenu {
        let m = NSMenu()
        let ps = SizePresets.parse(Prefs.sizes)
        for (i, p) in ps.enumerated() {
            m.addItem(ClosureMenuItem("\(p.label)   \(p.width)×\(p.height)", checked: Prefs.sizeIndex == i) { [weak self] in
                self?.applySize(i)
            })
        }
        if ps.isEmpty { m.addItem(ClosureMenuItem(L("size_none")) { [weak self] in self?.openSettings() }) }
        return m
    }

    /** L'image (zone vidéo) prend exactement la taille choisie, en pixels de l'écran, dans la limite de l'écran. */
    func applySize(_ idx: Int) {
        let ps = SizePresets.parse(Prefs.sizes)
        guard !ps.isEmpty, let w = window else { showOSD(L("size_none"), seconds: 4); return }
        let i = idx >= 0 && idx < ps.count ? idx : 0
        if fullScreen {
            toggleFullScreen()
            DispatchQueue.main.asyncAfter(deadline: .now() + 1.2) { [weak self] in self?.applySize(i) }
            return
        }
        if w.isZoomed { w.zoom(nil) }
        barPeekEnd()
        let p = ps[i]
        let scale = w.backingScaleFactor
        let want = NSSize(width: CGFloat(p.width) / scale, height: CGFloat(p.height) / scale)
        let cr = w.contentRect(forFrameRect: w.frame)
        let vs = video.bounds.size
        var f = w.frameRect(forContentRect: NSRect(x: 0, y: 0, width: cr.width + want.width - vs.width,
                                                    height: cr.height + want.height - vs.height))
        var clipped = false
        if let sc = (w.screen ?? NSScreen.main)?.visibleFrame {
            if f.width > sc.width { f.size.width = sc.width; clipped = true }
            if f.height > sc.height { f.size.height = sc.height; clipped = true }
            f.origin = NSPoint(x: w.frame.midX - f.width / 2, y: w.frame.midY - f.height / 2)
            f.origin.x = min(max(f.minX, sc.minX), sc.maxX - f.width)
            f.origin.y = min(max(f.minY, sc.minY), sc.maxY - f.height)
        }
        w.setFrame(f, display: true, animate: false)
        Prefs.sizeIndex = i
        Prefs.fitWindow = false
        updateSizeButton()
        showOSD(clipped ? L("size_clipped", p.width, p.height) : L("size_osd", p.width, p.height), seconds: 3)
    }

    // MARK: fenêtre aux proportions de l'image   (↔ fitwin.h)

    /** Coin ou bord de l'image (ou de la zone vidéo) : x -1 gauche, 1 droite, 0 aucun ; y -1 bas, 1 haut, 0 aucun. */
    private struct Corner { let x: Int, y: Int }

    /** Coin ou bord de l'image sous le point (coordonnées de la fenêtre), nil ailleurs ou si la fenêtre n'est pas libre. */
    private func corner(at p: NSPoint) -> Corner? {
        guard !fullScreen, floatPanel == nil, let w = window, !w.isZoomed else { return nil }
        let q = video.convert(p, from: nil), b = video.bounds, g: CGFloat = 18, e: CGFloat = 7
        guard b.insetBy(dx: -2, dy: -2).contains(q) else { return nil }
        let iw = min(b.width, b.height * fitRatio), ih = min(b.height, b.width / fitRatio)
        let rs = [NSRect(x: b.midX - iw / 2, y: b.midY - ih / 2, width: iw, height: ih), b]
        for r in rs {
            let l = abs(q.x - r.minX) <= g, rr = abs(q.x - r.maxX) <= g
            let bot = abs(q.y - r.minY) <= g, top = abs(q.y - r.maxY) <= g
            if l || rr, bot || top { return Corner(x: rr ? 1 : -1, y: top ? 1 : -1) }
        }
        for r in rs {                                            // bords de l'image : un seul côté
            let inX = q.x > r.minX && q.x < r.maxX, inY = q.y > r.minY && q.y < r.maxY
            if inY, abs(q.x - r.minX) <= e { return Corner(x: -1, y: 0) }
            if inY, abs(q.x - r.maxX) <= e { return Corner(x: 1, y: 0) }
            if inX, abs(q.y - r.maxY) <= e { return Corner(x: 0, y: 1) }
            if inX, abs(q.y - r.minY) <= e { return Corner(x: 0, y: -1) }
        }
        return nil
    }

    /** Taille de la fenêtre pour une image large de v, dans les limites de l'écran et de la barre de commandes. */
    private func fitSize(_ v: CGFloat) -> NSSize {
        guard let w = window else { return .zero }
        let vs = video.bounds.size, f = w.frame.size, c = w.contentRect(forFrameRect: w.frame).size
        let ex = f.width - vs.width, ey = f.height - vs.height
        let need = w.contentView?.fittingSize.height ?? 0
        let needW = max(bar.isHidden ? 0 : barSmall, banner.isHidden ? 0 : banner.fittingSize.width)   // au plus étroit : barre en icônes
        let minW = max(w.minSize.width, needW + f.width - c.width), minH = max(w.minSize.height, need + f.height - c.height)
        var x = v
        if let sc = (w.screen ?? NSScreen.main)?.visibleFrame { x = min(x, sc.width - ex, (sc.height - ey) * fitRatio) }
        x = max(x, minW - ex, (minH - ey) * fitRatio).rounded()
        return NSSize(width: x + ex, height: (x / fitRatio).rounded() + ey)
    }

    /** Tirer un coin ou un bord de l'image redimensionne la fenêtre, le côté opposé restant en place. */
    private func dragCorner(_ e: NSEvent) -> Bool {
        guard let w = window, e.window === w, let c = corner(at: e.locationInWindow) else { return false }
        barPeekEnd()
        let from = NSEvent.mouseLocation, f0 = w.frame, v0 = video.bounds.size
        var moved = false
        while let ev = w.nextEvent(matching: [.leftMouseDragged, .leftMouseUp]), ev.type != .leftMouseUp {
            let m = NSEvent.mouseLocation
            let dx = (m.x - from.x) * CGFloat(c.x), dy = (m.y - from.y) * CGFloat(c.y)
            if !moved, abs(dx) < 3, abs(dy) < 3 { continue }
            moved = true
            let byW = v0.width + dx, byH = (v0.height + dy) * fitRatio
            let s = fitSize(c.y == 0 ? byW : c.x == 0 ? byH : max(byW, byH))
            w.setFrame(NSRect(x: c.x < 0 ? f0.maxX - s.width : c.x > 0 ? f0.minX : f0.midX - s.width / 2,
                              y: c.y > 0 ? f0.minY : f0.maxY - s.height,      // bord gauche/droit seul : le haut reste en place
                              width: s.width, height: s.height), display: true)
            w.layoutIfNeeded()
        }
        if moved { fitDone() }
        return true
    }

    /** Fin d'un redimensionnement à la souris : taille libre, ajustée à l'image. */
    private func fitDone() {
        let vs = video.bounds.size
        Prefs.fitWindow = abs(vs.width / fitRatio - vs.height) <= 2
        fitWidth = vs.width
        Prefs.sizeIndex = -1
        updateSizeButton()
    }

    /** Format de l'image, liste, cadre ou bandeau changés : la fenêtre ajustée le reste, l'image gardant sa largeur. */
    private func fitApply() {
        guard Prefs.fitWindow, !barPeek, !fullScreen, floatPanel == nil, let w = window, !w.isZoomed, !w.isMiniaturized, !w.inLiveResize else { return }
        w.layoutIfNeeded()
        if fitWidth <= 0 { fitWidth = video.bounds.width }
        let s = fitSize(fitWidth)
        var f = NSRect(x: w.frame.minX, y: w.frame.maxY - s.height, width: s.width, height: s.height)
        if let sc = (w.screen ?? NSScreen.main)?.visibleFrame, f.minY < sc.minY { f.origin.y = sc.minY }
        if f != w.frame { w.setFrame(f, display: true) }
    }

    /** Chaque seconde : les proportions de l'image ont-elles changé (autre chaîne, format choisi) ? */
    @objc private func fitTick() {
        guard let r = main.imageRatio, abs(r - imgRatio) > 0.004 else { return }
        imgRatio = r
        fitApply()
    }

    func windowWillStartLiveResize(_ notification: Notification) {
        guard let w = window, notification.object as? NSWindow === w else { return }
        barPeekEnd()
        let m = NSEvent.mouseLocation, f = w.frame, g: CGFloat = 12
        fitSideX = abs(m.x - f.minX) <= g || abs(m.x - f.maxX) <= g
        fitSideY = abs(m.y - f.minY) <= g || abs(m.y - f.maxY) <= g
    }

    /** Bords et coins de la fenêtre : les proportions de l'image sont gardées. */
    func windowWillResize(_ sender: NSWindow, to frameSize: NSSize) -> NSSize {
        guard sender === window, sender.inLiveResize, !fullScreen, floatPanel == nil else { return frameSize }
        let vs = video.bounds.size, f = sender.frame.size
        let byW = frameSize.width - (f.width - vs.width), byH = (frameSize.height - (f.height - vs.height)) * fitRatio
        return fitSize(fitSideX && !fitSideY ? byW : fitSideY && !fitSideX ? byH : max(byW, byH))
    }

    func windowDidEndLiveResize(_ notification: Notification) {
        guard let w = window, notification.object as? NSWindow === w, !fullScreen, floatPanel == nil else { return }
        fitDone()
    }

    /** Curseur de redimensionnement sur les coins et les bords de l'image. */
    private func cornerCursor() {
        guard let w = window else { return }
        if let c = corner(at: w.mouseLocationOutsideOfEventStream) {
            onCornerCursor = true
            if #available(macOS 15.0, *) {
                let pos: NSCursor.FrameResizePosition
                switch (c.x, c.y) {
                case (-1, 1): pos = .topLeft
                case (1, 1): pos = .topRight
                case (-1, -1): pos = .bottomLeft
                case (1, -1): pos = .bottomRight
                case (-1, _): pos = .left
                case (1, _): pos = .right
                case (_, 1): pos = .top
                default: pos = .bottom
                }
                NSCursor.frameResize(position: pos, directions: .all).set()
            } else if c.y == 0 {
                NSCursor.resizeLeftRight.set()
            } else if c.x == 0 {
                NSCursor.resizeUpDown.set()
            } else {
                // flèches diagonales du système (macOS 14 et avant : pas d'accès public)
                let sel = NSSelectorFromString(c.x == c.y ? "_windowResizeNorthEastSouthWestCursor" : "_windowResizeNorthWestSouthEastCursor")
                if NSCursor.responds(to: sel), let cur = NSCursor.perform(sel)?.takeUnretainedValue() as? NSCursor { cur.set() }
                else { NSCursor.crosshair.set() }
            }
        } else if onCornerCursor {
            onCornerCursor = false
            NSCursor.arrow.set()
        }
    }

    private func mouseMoved() {
        cornerCursor()
        if let p = pip, let w = window, p.view.frame.contains(video.convert(w.mouseLocationOutsideOfEventStream, from: nil)) { pipBarWake() }
        guard barAuto, let w = window else { return }
        // Seulement près du bas de la fenêtre : la fenêtre active reçoit aussi les mouvements faits sur un autre écran
        let m = w.mouseLocationOutsideOfEventStream
        guard Prefs.barMode != 2, let cv = w.contentView, cv.bounds.contains(cv.convert(m, from: nil)), m.y <= 70 else { return }
        if !barPeek { barPeek = true; updateBar() }
        NSObject.cancelPreviousPerformRequests(withTarget: self, selector: #selector(autoHideBar), object: nil)
        perform(#selector(autoHideBar), with: nil, afterDelay: 3)
    }

    @objc private func autoHideBar() {
        guard barPeek else { return }
        if let w = window, w.isVisible, bar.bounds.contains(bar.convert(w.mouseLocationOutsideOfEventStream, from: nil)) {   // souris dessus : elle reste
            perform(#selector(autoHideBar), with: nil, afterDelay: 1)
            return
        }
        barPeekEnd()
        fitApply()
    }

    private func barPeekEnd() {
        guard barPeek else { return }
        barPeek = false
        updateBar()
        window?.layoutIfNeeded()
    }

    // MARK: bandeau de mise à jour

    func checkUpdates(manual: Bool = false) {
        Task {
            do {
                let i = try await Updater.check(current: Prefs.appVersion)
                if i.newer, let dmg = i.dmgURL, manual || i.version != Prefs.skippedVersion {
                    self.bannerURL = dmg
                    self.bannerVersion = i.version
                    self.bannerPage = i.page
                    self.bannerText.stringValue = L("update_banner_mac", i.version)
                    self.banner.isHidden = false
                    self.fitApply()
                } else if manual {
                    UI.alert(L("update_none", Prefs.appVersion, i.version))
                }
            } catch {
                if manual { UI.alert(L("update_failed", Net.describe(error))) }
            }
        }
    }

    @objc private func bannerDownload() {
        if let u = URL(string: bannerURL) { NSWorkspace.shared.open(u) }
        banner.isHidden = true
        fitApply()
    }

    @objc private func bannerNotes() {
        if let u = URL(string: bannerPage.isEmpty ? Updater.page : bannerPage) { NSWorkspace.shared.open(u) }
    }

    @objc private func bannerIgnore() {
        Prefs.skippedVersion = bannerVersion
        banner.isHidden = true
        fitApply()
    }

    // MARK: fenêtres

    @objc func openGuide() { AppDelegate.shared.showGuide() }
    @objc func openRecordings() { AppDelegate.shared.showRecordings() }
    @objc func openSettings() { AppDelegate.shared.showSettings() }

    /** Après Paramètres : recrée les lecteurs si besoin, recharge la playlist si l'adresse a changé. */
    func settingsChanged(playlistChanged: Bool) {
        main.rebuildIfNeeded()
        ac4SettingsChanged()
        pip?.rebuildIfNeeded()
        main.applyAspect()
        pip?.applyAspect()
        main.applyAudioDelay()
        pip?.applyAudioDelay()
        applyTopmost()
        updateSizeButton()
        barPeek = false
        updateBar()
        fitApply()
        pipCorner = Prefs.pipCorner
        layoutVideo()
        table.reloadData()
        selectCurrentRow()
        fillPlaylistPopup()
        if playlistChanged {
            playlistReset()
            loadPlaylist()
        } else if Prefs.showGuide && guide.channels.isEmpty {
            loadGuide(force: true)
        }
    }

    // MARK: télécommande, manette

    private func navOpen() {
        guard !channels.isEmpty else { return }
        nav = true
        if listBox.isHidden { listBox.isHidden = false; navShowedList = true }
        navSelect(current.flatMap { c in channels.firstIndex { $0.url == c.url } } ?? 0)
    }

    @objc private func navClose() {
        guard nav else { return }
        nav = false
        navTimer?.invalidate()
        navTimer = nil
        if navShowedList { listBox.isHidden = true; navShowedList = false }
        selectCurrentRow()
    }

    private func navSelect(_ i: Int) {
        table.selectRowIndexes(IndexSet(integer: i), byExtendingSelection: false)
        table.scrollRowToVisible(i)
        navTimer?.invalidate()
        navTimer = Timer.scheduledTimer(timeInterval: 12, target: self, selector: #selector(navClose), userInfo: nil, repeats: false)
    }

    /** Touches pendant le choix : ↑/↓ une chaîne (la liste boucle), ←/→ et Page 8 chaînes, OK regarde, Échap annule. */
    private func navKey(_ code: UInt16) -> Bool {
        guard !channels.isEmpty else { navClose(); return false }
        let n = channels.count, s = max(table.selectedRow, 0)
        switch code {
        case 126: navSelect((s + n - 1) % n)
        case 125: navSelect((s + 1) % n)
        case 123, 116: navSelect(max(s - 8, 0))
        case 124, 121: navSelect(min(s + 8, n - 1))
        case 36, 76:
            navClose()
            if s < n, channels[s].url != current?.url || !main.isPlaying { play(channels[s]) }
        case 53, 51: navClose()
        default: return false
        }
        return true
    }

    /** Touches multimédias Lecture et Pause (stop aussi). */
    @objc func mediaPlay() { if !main.isPlaying { togglePause() } }
    @objc func mediaPause() { if main.isPlaying { togglePause() } }

    /** Manette : enregistrement immédiat jusqu'à la fin de l'émission (sinon sans limite), ou arrêt. */
    private func padRecord() {
        guard let ch = current else { return }
        if Recorder.shared.active.contains(where: { $0.url == ch.url }) { recordClicked(); return }
        let p = guide.at(ch)
        startRecording(ch, title: p?.title, endAt: p.map { $0.end + Prefs.recPost } ?? 0)
    }

    private func padPip() {
        if pip != nil { closePip(); return }
        guard let c = current, let i = channels.firstIndex(where: { $0.url == c.url }), channels.count > 1 else { return }
        openPip(channels[(i + 1) % channels.count])
    }

    /** Action choisie par l'utilisateur pour une touche ou un bouton. */
    func run(_ a: KeyAction, repeated: Bool) {
        if repeated && !a.repeats { return }
        if a == .ok || a == .back, sleep.key(ok: a == .ok) { return }
        if nav {                                                 // choix d'une chaîne dans la liste
            switch a {
            case .ok: _ = navKey(36); return
            case .chup, .volup: _ = navKey(126); return
            case .chdown, .voldown: _ = navKey(125); return
            case .back: navClose(); return
            default: break
            }
        }
        switch a {
        case .none: break
        case .ok: if digits.isEmpty { navOpen() } else { digitsTimeout() }
        case .chup: zap(1)
        case .chdown: zap(-1)
        case .last: playLast()
        case .volup: changeVolume(5)
        case .voldown: changeVolume(-5)
        case .mute: toggleMute()
        case .pause: togglePause()
        case .stop: stopPlayback()
        case .live: backToLive()
        case .guide: openGuide()
        case .recs: openRecordings()
        case .record: padRecord()
        case .info: showInfo()
        case .pip: padPip()
        case .swap: if pip != nil { swapPip() }
        case .audio: cycleAudio()
        case .subs: cycleSpu()
        case .full: toggleFullScreen()
        case .back: if fullScreen { toggleFullScreen() }
        case .list: toggleList()
        case .settings: openSettings()
        case .size: nextSize()
        case .side: toggleSide()
        }
    }

    func pad(_ b: PadButton, repeated: Bool) {
        if !repeated, b == .a || b == .b, sleep.key(ok: b == .a) { return }
        if nav {
            if b == .menu { navClose(); return }
            if let k = b.key, navKey(k.code) { return }
        }
        if let a = KeyMap.user[b.id] { run(a, repeated: repeated); return }   // rôle choisi dans les Paramètres
        if repeated && b != .up && b != .down { return }          // bouton maintenu : le volume, pas le zapping
        switch b {
        case .up: changeVolume(5)
        case .down: changeVolume(-5)
        case .left, .lb: zap(-1)
        case .right, .rb: zap(1)
        case .a: togglePause()
        case .b: if fullScreen { toggleFullScreen() }
        case .x: padRecord()
        case .y: openGuide()
        case .lt: padPip()
        case .rt: cycleAudio()
        case .menu: navOpen()
        case .options: showInfo()
        case .l3: toggleMute()
        case .r3: toggleFullScreen()
        }
    }

    // MARK: clavier

    /** Touches simples (sans ⌘) ; renvoie true si la touche est traitée. */
    private func handleKey(_ e: NSEvent) -> Bool {
        let mods = e.modifierFlags.intersection([.command, .control, .option])
        if !mods.isEmpty { return false }
        if [36, 76, 53].contains(e.keyCode), sleep.key(ok: e.keyCode != 53) { return true }
        if nav, digits.isEmpty, navKey(e.keyCode) { return true }
        let kid = KeyMap.id(e)
        if let a = KeyMap.user[kid], !KeyMap.isDigit(kid), digits.isEmpty || e.keyCode != 36 { run(a, repeated: e.isARepeat); return true }
        switch e.keyCode {
        case 126, 116: zap(-1); return true          // ↑, Page préc.
        case 125, 121: zap(1); return true           // ↓, Page suiv.
        case 123: changeVolume(-5); return true      // ←
        case 124: changeVolume(5); return true       // →
        case 51: playLast(); return true             // Retour arrière
        case 122: showKeys(); return true            // F1
        case 48:                                     // Tab : le son à l'autre image
            guard pip != nil else { return false }
            setSound(pip: !soundOnPip)
            return true
        case 53:                                     // Échap
            if fullScreen { toggleFullScreen(); return true }
            return false
        case 36, 76:                                 // Entrée
            if digits.isEmpty { navOpen() } else { navClose(); digitsTimeout() }
            return true
        default: break
        }
        guard let c = e.charactersIgnoringModifiers?.lowercased(), c.count == 1 else { return false }
        if let ch = c.first, ch.isNumber {
            digits += c
            NSObject.cancelPreviousPerformRequests(withTarget: self, selector: #selector(digitsTimeout), object: nil)
            perform(#selector(digitsTimeout), with: nil, afterDelay: 1.5)
            showOSD(digits + "_", seconds: 2)
            return true
        }
        switch c {
        case "+", "=": changeVolume(5)
        case "-": changeVolume(-5)
        case "m": toggleMute()
        case " ": togglePause()
        case "x": stopPlayback()
        case "h": toggleInterface()
        case "d": backToLive()
        case "i": showInfo()
        case "f": toggleFullScreen()
        case "a": toggleTopmost()
        case "b": toggleThin()
        case "z": nextSize()
        case "c": toggleList()
        case "g": openGuide()
        case "l": showLangMenu()
        case "v": cycleAudio()
        case "u": cycleSpu()
        case "r": recordClicked()
        case "e": openRecordings()
        case "p": pipClicked()
        case "j": toggleSide()
        case "w": if pip != nil { swapPip() }
        case "t": AppDelegate.shared.showTuner()
        case "s": openSettings()
        default: return false
        }
        return true
    }
}
