import Foundation

/** Ce qui remplit le fichier d'un enregistrement : connexion HTTP au tuner, ou ffmpeg (chaîne AC-4). */
protocol RecSink: AnyObject {
    var bytes: Int64 { get }
    var running: Bool { get }
    var error: String? { get }
    func cancel()
}

extension Ac4RecTask: RecSink {}

/** Une connexion HTTP au flux d'une chaîne, copiée dans un fichier (thread URLSession). */
final class RecTask: NSObject, URLSessionDataDelegate, RecSink {
    private let lock = NSLock()
    private var _bytes: Int64 = 0
    private var _running = false
    private var _error: String?
    private var handle: FileHandle?
    private var session: URLSession?
    let noTunerText: String

    init(noTunerText: String) {
        self.noTunerText = noTunerText
    }

    var bytes: Int64 { lock.lock(); defer { lock.unlock() }; return _bytes }
    var running: Bool { lock.lock(); defer { lock.unlock() }; return _running }
    var error: String? { lock.lock(); defer { lock.unlock() }; return _error }

    func connect(url: URL, file: URL) {
        if !FileManager.default.fileExists(atPath: file.path) {
            FileManager.default.createFile(atPath: file.path, contents: nil)
        }
        do {
            let h = try FileHandle(forWritingTo: file)
            h.seekToEndOfFile()
            handle = h
        } catch {
            set(running: false, error: error.localizedDescription)
            return
        }
        let cfg = URLSessionConfiguration.ephemeral
        cfg.timeoutIntervalForRequest = 15
        cfg.timeoutIntervalForResource = 7 * 24 * 3600
        cfg.requestCachePolicy = .reloadIgnoringLocalCacheData
        let q = OperationQueue()
        q.maxConcurrentOperationCount = 1
        let s = URLSession(configuration: cfg, delegate: self, delegateQueue: q)
        session = s
        var r = URLRequest(url: url)
        r.setValue(Net.userAgent, forHTTPHeaderField: "User-Agent")
        set(running: true, error: nil)
        s.dataTask(with: r).resume()
    }

    func cancel() {
        session?.invalidateAndCancel()
    }

    private func set(running: Bool, error: String?) {
        lock.lock()
        _running = running
        if let e = error { _error = e } else if running { _error = nil }
        lock.unlock()
    }

    func urlSession(_ session: URLSession, dataTask: URLSessionDataTask, didReceive response: URLResponse,
                    completionHandler: @escaping (URLSession.ResponseDisposition) -> Void) {
        let code = (response as? HTTPURLResponse)?.statusCode ?? 200
        if code == 503 {
            set(running: true, error: noTunerText)
            completionHandler(.cancel)
        } else if !(200..<300).contains(code) {
            set(running: true, error: "HTTP \(code)")
            completionHandler(.cancel)
        } else {
            completionHandler(.allow)
        }
    }

    func urlSession(_ session: URLSession, dataTask: URLSessionDataTask, didReceive data: Data) {
        handle?.write(data)
        lock.lock()
        _bytes += Int64(data.count)
        lock.unlock()
    }

    func urlSession(_ session: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
        let prev = self.error
        let msg: String?
        if let e = error as NSError?, e.code != NSURLErrorCancelled { msg = e.localizedDescription } else { msg = prev }
        set(running: false, error: msg ?? "EOF")
        try? handle?.synchronizeFile()
        try? handle?.close()
        handle = nil
        session.finishTasksAndInvalidate()
    }
}

/** Fichier d'un enregistrement en cours, lu par le serveur du différé quand on regarde la chaîne
    (un seul tuner pour les deux ; tous fils). */
final class RecTap: TimeshiftRecSource, @unchecked Sendable {
    let path: String
    private let lock = NSLock()
    private var _alive = true
    init(path: String) { self.path = path }
    var alive: Bool { lock.lock(); defer { lock.unlock() }; return _alive }
    func end() { lock.lock(); _alive = false; lock.unlock() }
}

/** Enregistrement en cours. */
@MainActor
final class Rec {
    let id: Int
    let chName: String
    let title: String
    let url: String
    let file: URL
    let start = Date()
    var endAt: Int          // secondes epoch, 0 = sans limite
    var task: RecSink?
    var ac4 = false         // chaîne AC-4 : flux passé par ffmpeg, son converti en AC-3
    var tries = 0
    var lastAttempt = Date()
    var bytesAtAttempt: Int64 = 0
    var stopRequested = false
    var bytesBefore: Int64 = 0   // octets des connexions précédentes

    init(id: Int, chName: String, title: String, url: String, file: URL, endAt: Int) {
        self.id = id
        self.chName = chName
        self.title = title
        self.url = url
        self.file = file
        self.endAt = endAt
        tap = RecTap(path: file.path)
    }

    let tap: RecTap

    var bytes: Int64 { bytesBefore + (task?.bytes ?? 0) }
}

/** Enregistrement programmé depuis le guide (démarre si l'appli est ouverte à l'heure). */
struct Sched: Codable, Equatable {
    var id = UUID().uuidString
    let chName: String
    let chURL: String
    let title: String
    let start: Int
    let end: Int
}

/**
 * Enregistrements : copie du flux HTTP de la chaîne dans un fichier .ts
 * (« AAAA-MM-JJ HHhMM - Chaîne - Émission.ts »), jusqu'à l'heure de fin
 * (fin de l'émission + marge, ou durée choisie) ou sans limite ; nouvelles
 * tentatives si le flux coupe.  La mise en veille est empêchée pendant ce temps.
 */
@MainActor
final class Recorder: NSObject {
    static let shared = Recorder()

    private(set) var active: [Rec] = []
    private(set) var schedules: [Sched] = []
    /** Programmations manquées pendant que l'appli était fermée (signalées au démarrage). */
    private(set) var missedAtLaunch: [Sched] = []
    private var nextId = 1
    private var timer: Timer?
    private var activity: NSObjectProtocol?

    /** Changement de la liste (interface à rafraîchir). */
    var onChange: [() -> Void] = []
    /** Enregistrement lancé (adresse de la chaîne) : l'image principale peut passer sur son fichier. */
    var onStarted: [(String) -> Void] = []
    /** Fin d'un enregistrement au son converti (adresse) : le relais AC-4 reprend l'image si besoin. */
    var onConvEnded: [(String) -> Void] = []
    /** Message de fin (« terminé · 1 h 02 · 2,1 Go » ou erreur). */
    var onEvent: ((String) -> Void)?

    override init() {
        super.init()
        defer { updateActivity() }
        if let d = Prefs.d.data(forKey: "schedules"), let l = try? JSONDecoder().decode([Sched].self, from: d) {
            schedules = l.filter { $0.end > nowEpoch() }
            missedAtLaunch = l.filter { $0.end <= nowEpoch() }
            if !missedAtLaunch.isEmpty { saveSchedules() }
        }
        timer = Timer.scheduledTimer(timeInterval: 1, target: self, selector: #selector(tick), userInfo: nil, repeats: true)
    }

    var dir: URL {
        let d = Prefs.recDir
        try? FileManager.default.createDirectory(at: d, withIntermediateDirectories: true)
        return d
    }

    func isRecording(_ url: String) -> Bool { active.contains { $0.url == url } }

    /** Fichier de l'enregistrement en cours de cette chaîne (lu à la place d'un second tuner), ou nil. */
    func tap(for url: String) -> RecTap? { active.first { $0.url == url && !$0.stopRequested }?.tap }

    /** Enregistrement en cours de cette chaîne avec le son AC-4 converti : l'image le lit plutôt que de
        lancer le relais (un seul tuner, un seul ffmpeg). */
    func convTap(for url: String) -> Bool { active.contains { $0.url == url && !$0.stopRequested && $0.ac4 } }

    /** Lance un enregistrement ; endAt en secondes epoch (0 = sans limite). */
    @discardableResult
    func start(channel: Channel, title: String?, endAt: Int) -> Rec {
        let base = Naming.baseName(date: Date(), channel: channel.name, title: title)
        let f = Naming.freeFile(dir: dir, base: base) { FileManager.default.fileExists(atPath: $0.path) }
        let r = Rec(id: nextId, chName: channel.name, title: title ?? "", url: channel.url, file: f, endAt: endAt)
        r.ac4 = Ac4Manager.shared.wants(channel.url)     // son AC-4 : enregistré converti en AC-3
        nextId += 1
        active.append(r)
        connect(r)
        updateActivity()
        changed()
        for f in onStarted { f(channel.url) }
        return r
    }

    func stop(_ r: Rec) {
        r.stopRequested = true
        tick()
    }

    func stopAll() {
        for r in active { r.stopRequested = true }
        tick()
    }

    private func connect(_ r: Rec) {
        if let old = r.task { r.bytesBefore += old.bytes }
        r.lastAttempt = Date()
        if r.ac4 {
            let relay = Ac4Manager.shared.relay
            let t = Ac4RecTask(ffmpegPath: relay.ffmpegPath, logPath: relay.logPath)
            r.task = t
            r.bytesAtAttempt = r.bytes
            t.start(src: r.url, file: r.file)
            return
        }
        let t = RecTask(noTunerText: L("rec_err_no_tuner"))
        r.task = t
        r.lastAttempt = Date()
        r.bytesAtAttempt = r.bytes
        guard let u = URL(string: r.url) else { return }
        t.connect(url: u, file: r.file)
    }

    // MARK: programmation

    func schedule(_ s: Sched) {
        schedules.append(s)
        schedules.sort { $0.start < $1.start }
        saveSchedules()
        updateActivity()
        changed()
    }

    func cancel(_ s: Sched) {
        schedules.removeAll { $0.id == s.id }
        saveSchedules()
        updateActivity()
        changed()
    }

    func isScheduled(url: String, start: Int) -> Bool {
        schedules.contains { $0.chURL == url && $0.start == start }
    }

    private func saveSchedules() {
        if let d = try? JSONEncoder().encode(schedules) { Prefs.d.set(d, forKey: "schedules") }
    }

    // MARK: surveillance

    @objc private func tick() {
        let now = nowEpoch()
        // Programmations arrivées à l'heure (marge avant le début réglée)
        var due: [Sched] = []
        var missed: [Sched] = []
        schedules.removeAll { s in
            if now >= s.end { missed.append(s); return true }        // ordinateur en veille à l'heure prévue
            if now >= s.start - Prefs.recPre { due.append(s); return true }   // marge avant (↔ sched.h)
            return false
        }
        for s in missed { onEvent?(L("sched_missed", s.chName, s.title)) }
        if !due.isEmpty || !missed.isEmpty {
            saveSchedules()
            updateActivity()
            for s in due {
                start(channel: Channel(num: "", name: s.chName, url: s.chURL), title: s.title,
                      endAt: s.end + Prefs.recPost)
            }
        }
        var finished: [Rec] = []
        for r in active {
            guard let t = r.task else { continue }
            let timeUp = r.endAt != 0 && now >= r.endAt
            if r.stopRequested || timeUp {
                t.cancel()
                finished.append(r)
                continue
            }
            if t.running {
                if r.bytes > r.bytesAtAttempt + 1_000_000 { r.tries = 0 }
                continue
            }
            // Coupure : quelques nouvelles tentatives tant que l'heure de fin n'est pas passée
            if Date().timeIntervalSince(r.lastAttempt) < 2 { continue }
            r.tries += 1
            if r.tries > 5 {
                finished.append(r)
            } else {
                connect(r)
            }
        }
        for r in finished { finish(r) }
        if !finished.isEmpty || !active.isEmpty { changed() }
    }

    private func finish(_ r: Rec) {
        r.tap.end()                              // lecture du fichier : le tuner prend le relais
        active.removeAll { $0 === r }
        let dur = Naming.duration(Int(Date().timeIntervalSince(r.start)))
        let size = UI.fileSize(r.bytes)
        let err = r.task?.error
        let msg: String
        if r.bytes == 0 {
            try? FileManager.default.removeItem(at: r.file)   // fichier vide créé par nous
            msg = L("rec_failed", r.chName, err ?? L("rec_no_data"))
        } else if !r.stopRequested && r.tries > 5 {
            msg = L("rec_stopped_err", r.chName, err ?? "?", dur, size)
        } else {
            msg = L("rec_done", r.chName, dur, size)
        }
        updateActivity()
        onEvent?(msg)
        if r.ac4 { for f in onConvEnded { f(r.url) } }
    }

    private func updateActivity() {
        // Pas de mise en veille automatique pendant un enregistrement, ni tant qu'une programmation attend
        if active.isEmpty && schedules.isEmpty {
            if let a = activity { ProcessInfo.processInfo.endActivity(a) }
            activity = nil
        } else if activity == nil {
            activity = ProcessInfo.processInfo.beginActivity(options: [.idleSystemSleepDisabled, .userInitiated],
                                                             reason: "HomeRun Player recording")
        }
    }

    private func changed() {
        for f in onChange { f() }
    }
}
