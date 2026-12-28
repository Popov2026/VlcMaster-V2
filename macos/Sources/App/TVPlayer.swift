import AppKit
import VLCKit

/** Vue noire qui reçoit l'image de VLC (drawable) ; transmet les clics à son lecteur. */
final class VideoView: NSView {
    /** Clic : vrai si pris par un coin de l'image (redimensionnement de la fenêtre). */
    var onCorner: ((NSEvent) -> Bool)?
    var onClick: ((NSEvent) -> Void)?
    var onDoubleClick: (() -> Void)?
    var onRightClick: ((NSEvent) -> Void)?
    /** Molette : +1 vers le haut, -1 vers le bas (crans regroupés pour les pavés tactiles). */
    var onWheel: ((Int) -> Void)?
    private var wheelAcc: CGFloat = 0

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.backgroundColor = NSColor.black.cgColor
    }

    required init?(coder: NSCoder) { fatalError() }

    override func mouseDown(with event: NSEvent) {
        if onCorner?(event) == true { return }
        if event.clickCount == 2 { onDoubleClick?() } else { onClick?(event) }
    }

    override func rightMouseDown(with event: NSEvent) {
        if let r = onRightClick { r(event) } else { super.rightMouseDown(with: event) }
    }

    override func scrollWheel(with e: NSEvent) {
        guard let w = onWheel else { super.scrollWheel(with: e); return }
        wheelAcc += e.hasPreciseScrollingDeltas ? e.scrollingDeltaY / 20 : e.scrollingDeltaY
        while abs(wheelAcc) >= 1 {
            w(wheelAcc > 0 ? 1 : -1)
            wheelAcc -= wheelAcc > 0 ? 1 : -1
        }
    }

    override var acceptsFirstResponder: Bool { false }
}

/**
 * Un lecteur VLCKit et sa vue.  Gère la reprise automatique quand le flux coupe :
 * un minuteur surveille l'état et relance la lecture (5 essais, puis message).
 */
@MainActor
final class TVPlayer: NSObject {
    let view = VideoView(frame: NSRect(x: 0, y: 0, width: 640, height: 360))
    private(set) var mp: VLCMediaPlayer
    private(set) var url: String?
    private(set) var key = Prefs.playbackKey
    /** Direct (chaîne TV) : reprise auto ; fichier : pas de reprise. */
    var live = true

    var onRetry: ((Int) -> Void)?
    var onFailed: (() -> Void)?
    /** Chaîne IPTV qui n'a jamais rien montré : pas de nouvel essai (flux arrêté, réservé à un autre pays…). */
    var onDead: (() -> Void)?
    /** Pistes audio / sous-titres apparues (pour réappliquer les choix mémorisés). */
    var onTracksChanged: (() -> Void)?
    var onPlaying: (() -> Void)?

    /** Événements de VLCKit (« Opening », « Playing », « Error »…), pour le journal AC-4. */
    var onVLCEvent: ((String) -> Void)?
    private var timer: Timer?
    private(set) var retries = 0
    private var playingSince: Date?
    /** Le flux a montré une image (ou joue depuis 5 s) depuis play(). */
    private var everShown = false
    private var startedAt = Date()
    private var lastTrackCount = -1
    private var lostSound = 0
    private var volume = 100

    static func options() -> [String] {
        var o = [Prefs.ac4 ? "--stats" : "--no-stats",      // compteurs : sons perdus, pour le journal
                 "--http-reconnect", "--audio-time-stretch", "--no-video-title-show"]
        let deint = Prefs.deinterlace
        if deint != "off" {
            o += ["--deinterlace=1", "--deinterlace-mode=\(deint)"]
        } else {
            o += ["--deinterlace=0"]
        }
        if !Prefs.hwDecoding { o += ["--avcodec-hw=none", "--codec=avcodec,all"] }
        return o
    }

    override init() {
        mp = VLCMediaPlayer(options: TVPlayer.options())
        super.init()
        mp.drawable = view
        observe()
        timer = Timer.scheduledTimer(timeInterval: 1, target: self, selector: #selector(tick), userInfo: nil, repeats: true)
    }

    /** Changements d'état du lecteur VLCKit (notification « VLCMediaPlayerStateChanged »). */
    private func observe() {
        NotificationCenter.default.removeObserver(self, name: NSNotification.Name("VLCMediaPlayerStateChanged"), object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(vlcStateChanged(_:)),
                                               name: NSNotification.Name("VLCMediaPlayerStateChanged"), object: mp)
    }

    @objc private func vlcStateChanged(_ n: Notification) {
        guard let cb = onVLCEvent else { return }
        let st = mp.state
        if st == .buffering { return }
        cb((VLCMediaPlayerStateToString(st) ?? "?") + " (essai \(retries))")
    }

    /** Recrée le lecteur VLC si les réglages de lecture ont changé (relance le flux en cours). */
    func rebuildIfNeeded() {
        guard key != Prefs.playbackKey else { return }
        let u = url
        mp.stop()
        mp = VLCMediaPlayer(options: TVPlayer.options())
        mp.drawable = view
        observe()
        key = Prefs.playbackKey
        setVolume(volume)
        if let u = u { play(u) }
    }

    func play(_ u: String, startAt ms: Int = 0) {
        url = u
        retries = 0
        everShown = false
        start(startAt: ms)
    }

    private func start(startAt ms: Int = 0) {
        guard let u = url else { return }
        let m: VLCMedia
        if u.hasPrefix("/") {
            m = VLCMedia(url: URL(fileURLWithPath: u))
        } else {
            guard let x = URL(string: u) else { return }
            m = VLCMedia(url: x)
        }
        m.addOption(":network-caching=\(Prefs.caching)")
        if ms > 0 { m.addOption(":start-time=\(Double(ms) / 1000)") }
        mp.media = m
        mp.play()
        applyAudioDelay()
        startedAt = Date()
        playingSince = nil
        lastTrackCount = -1
        lostSound = 0
        applyAspect()
    }

    func stop() {
        url = nil
        mp.stop()
    }

    func close() {
        stop()
        timer?.invalidate()
        timer = nil
    }

    var isPlaying: Bool { mp.isPlaying }

    /** Résolution de l'image (« 1920×1080 »), vide si inconnue. */
    var resolution: String {
        let s = mp.videoSize
        return s.width > 0 ? "\(Int(s.width))×\(Int(s.height))" : ""
    }

    /** Proportions de l'image : format choisi, sinon piste vidéo (pixels non carrés compris) ; nil si inconnues. */
    var imageRatio: CGFloat? {
        let a = Prefs.aspect.split(separator: ":").compactMap { Double($0) }
        if a.count == 2, a[0] > 0, a[1] > 0 { return CGFloat(a[0] / a[1]) }
        let s = mp.videoSize
        guard s.width > 0, s.height > 0 else { return nil }
        var sar = 1.0, known = false
        let info: [Any] = mp.media?.tracksInformation ?? []
        for case let t as [String: Any] in info where (t[VLCMediaTracksInformationType] as? String) == VLCMediaTracksInformationTypeVideo {
            let n = (t[VLCMediaTracksInformationSourceAspectRatio] as? NSNumber)?.doubleValue ?? 0
            let d = (t[VLCMediaTracksInformationSourceAspectRatioDenominator] as? NSNumber)?.doubleValue ?? 0
            if n > 0, d > 0 { sar = n / d; known = n != d }
            break
        }
        if !known, s.height == 576, s.width == 720 || s.width == 704 { return 16.0 / 9 }   // TNT SD sans format annoncé
        let r = s.width / s.height * CGFloat(sar)
        return r > 0.3 && r < 5 ? r : nil
    }

    func togglePause() {
        if mp.isPlaying { mp.pause() } else { mp.play() }
    }

    /** Volume 0…200 (100 = normal). */
    func setVolume(_ v: Int) {
        volume = v
        let a: VLCAudio? = mp.audio
        a?.volume = Int32(max(0, min(200, v)))
    }

    /** Synchro audio (⚙ Paramètres › Lecture), en ms → µs pour VLC. */
    func applyAudioDelay() {
        mp.currentAudioPlaybackDelay = Prefs.audioDelay * 1000
    }

    func applyAspect() {
        let a = Prefs.aspect
        mp.videoAspectRatio = a.isEmpty ? nil : strdup(a)
    }

    // MARK: temps (enregistrements)

    var timeMs: Int { Int(mp.time.intValue) }
    var lengthMs: Int { Int(mp.media?.length.intValue ?? 0) }
    var position: Float {
        get { mp.position }
        set { mp.position = newValue }
    }

    func seek(byMs d: Int) {
        let t = max(0, timeMs + d)
        mp.time = VLCTime(int: Int32(t))
    }

    // MARK: pistes

    struct Track { let id: Int; let name: String }

    private static func list(_ names: [Any]?, _ ids: [Any]?) -> [Track] {
        let n = (names ?? []).map { "\($0)" }
        let i = (ids ?? []).compactMap { ($0 as? NSNumber)?.intValue }
        var out: [Track] = []
        for k in 0..<min(n.count, i.count) where i[k] >= 0 { out.append(Track(id: i[k], name: n[k])) }
        return out
    }

    var audioTracks: [Track] {
        let names: [Any]? = mp.audioTrackNames
        let ids: [Any]? = mp.audioTrackIndexes
        return TVPlayer.list(names, ids)
    }

    var spuTracks: [Track] {
        let names: [Any]? = mp.videoSubTitlesNames
        let ids: [Any]? = mp.videoSubTitlesIndexes
        return TVPlayer.list(names, ids)
    }

    var audioTrack: Int {
        get { Int(mp.currentAudioTrackIndex) }
        set { mp.currentAudioTrackIndex = Int32(newValue) }
    }

    var spuTrack: Int {
        get { Int(mp.currentVideoSubTitleIndex) }
        set { mp.currentVideoSubTitleIndex = Int32(newValue) }
    }

    /** Pistes vues, pour le journal AC-4 : « vidéo:hevc, audio:ac-4/eng ». */
    func trackSummary() -> String {
        let info: [Any] = mp.media?.tracksInformation ?? []
        var out: [String] = []
        for case let t as [String: Any] in info {
            let type = t[VLCMediaTracksInformationType] as? String
            let codec = (t[VLCMediaTracksInformationCodec] as? NSNumber)?.uint32Value ?? 0
            let lang = t[VLCMediaTracksInformationLanguage] as? String ?? ""
            let kind = type == VLCMediaTracksInformationTypeVideo ? "vidéo" : type == VLCMediaTracksInformationTypeAudio ? "audio"
                : type == VLCMediaTracksInformationTypeText ? "texte" : "?"
            let fc = String(Ac4.fourcc(codec).map { $0.isASCII && !$0.isNewline && $0 >= " " ? $0 : "?" })
            out.append("\(kind):\(fc)" + (lang.isEmpty ? "" : "/\(lang)"))
        }
        return out.isEmpty ? "(aucune)" : out.joined(separator: ", ")
    }

    /** Pistes du média : nombre de pistes vidéo et codecs (fourcc) des pistes audio (détection AC-4). */
    func trackCodecs() -> (video: Int, audio: [UInt32]) {
        let info: [Any] = mp.media?.tracksInformation ?? []
        var video = 0
        var audio: [UInt32] = []
        for case let t as [String: Any] in info {
            let type = t[VLCMediaTracksInformationType] as? String
            let codec = (t[VLCMediaTracksInformationCodec] as? NSNumber)?.uint32Value ?? 0
            if type == VLCMediaTracksInformationTypeVideo { video += 1 }
            else if type == VLCMediaTracksInformationTypeAudio { audio.append(codec) }
        }
        return (video, audio)
    }

    // MARK: surveillance

    static func isDeadCandidate(_ u: String) -> Bool {
        !u.hasPrefix("/") && !u.hasPrefix("file:") && !u.contains(":5004/auto/") && !u.hasPrefix("http://127.0.0.1")
    }

    @objc private func tick() {
        guard url != nil else { return }
        let st = mp.state
        if st == .playing, onVLCEvent != nil, Prefs.ac4, let m = mp.media {
            let n = Int(m.numberOfLostAudioBuffers)
            if n > lostSound { onVLCEvent?("! \(n - lostSound) morceau(x) de son arrivé(s) trop tard, jeté(s)") }
            lostSound = n
        }
        if st == .playing {
            if playingSince == nil {
                playingSince = Date()
                applyAudioDelay()
                onPlaying?()
            }
            if let p = playingSince, Date().timeIntervalSince(p) > 15 { retries = 0 }
            if mp.hasVideoOut || (playingSince.map { Date().timeIntervalSince($0) > 5 } ?? false) { everShown = true }
        }
        // Pistes : réappliquer les préférences pendant les premières secondes (elles arrivent peu à peu)
        if Date().timeIntervalSince(startedAt) < 20 {
            let n = audioTracks.count + spuTracks.count
            if n != lastTrackCount {
                lastTrackCount = n
                onTracksChanged?()
            }
        }
        guard live else { return }
        let failed = st == .error || st == .ended || (st == .stopped && Date().timeIntervalSince(startedAt) > 3)
        if failed && Date().timeIntervalSince(startedAt) > 2 {
            // IPTV (pas un tuner HDHomeRun, pas un fichier) jamais affichée : inutile d'insister   (↔ DeadIptv)
            if let u = url, TVPlayer.isDeadCandidate(u), !everShown {
                stop()   // efface l'image de la chaîne précédente
                onDead?()
                return
            }
            retries += 1
            if retries > 5 {
                stop()   // la chaîne se relance en zappant
                onFailed?()
                return
            }
            onRetry?(retries)
            start()
        }
    }
}
