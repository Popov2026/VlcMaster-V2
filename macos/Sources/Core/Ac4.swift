import Foundation
import CommonCrypto

/*
 * Son des chaînes ATSC 3.0 (États-Unis) : VLC 3 ne décode pas le Dolby AC-4 (image sans son).
 * Option « Son ATSC 3.0 » : l'appli télécharge ffmpeg-ac4-macos-universal.zip (ffmpeg compilé depuis
 * librempeg, qui contient un décodeur AC-4 ; workflow .github/workflows/ffmpeg-ac4-macos.yml), vérifie
 * son SHA-256 et l'installe dans Application Support.  Une chaîne dont VLC ne trouve aucune piste son
 * lisible (image présente) est notée, puis relue par un relais : ffmpeg lit le flux du tuner, copie
 * l'image et convertit le son en AC-3 ; un petit serveur HTTP local (127.0.0.1) passe le résultat à VLC.
 * Journaux ($TMPDIR, bornés à 4 Mo, l'ancien gardé en .old) :
 *  - HomeRunPlayer-ac4.log : ce que fait l'appli (pistes vues, relais, connexions de VLC, lancement de ffmpeg,
 *    octets relayés, fin et code de sortie, événements de VLCKit, téléchargement) ;
 *  - HomeRunPlayer-ffmpeg.log : sortie de ffmpeg en mode détaillé, chaque lancement précédé d'un en-tête « === ».
 *                                                                              (↔ src/ac4.h)
 */
public enum Ac4 {
    public static let zipName = "ffmpeg-ac4-macos-universal.zip"
    public static let zipURL = "https://github.com/Popov2026/VlcMaster-V2/releases/download/ffmpeg-ac4-3/" + zipName
    /** Empreinte du zip produit par le workflow ffmpeg-ac4-macos.yml, exécution 53015078438 : c'est ce zip-là
     *  qui doit être publié (publish + from_run=53015078438), une nouvelle compilation donnerait une autre empreinte. */
    public static let zipSHA = "6a4c0292d16e18c0c274728969ea8421639b7748b39c2e6c9143da0ba16a3d65"   // exécution 53015078438 (fréquence du son par aasrc)
    public static let files = ["ffmpeg", "LICENSE.txt", "SOURCE.txt"]

    /** Codecs audio que VLC 3 sait décoder (fourcc libVLC). */
    static let okCodecs: Set<String> = ["mp4a", "a52 ", "eac3", "mpga", "mp3 ", "mp2 ", "lpcm", "araw", "dts ",
                                        "opus", "vorb", "flac", "alac", "mlp ", "trhd", "s16l", "s16b", "f32l", "ADTS", "LATM", "LOAS"]

    /** fourcc libVLC (VLC_FOURCC : 1ᵉʳ caractère dans l'octet de poids faible) → texte. */
    public static func fourcc(_ f: UInt32) -> String {
        let b = [UInt8(f & 0xff), UInt8((f >> 8) & 0xff), UInt8((f >> 16) & 0xff), UInt8(f >> 24)]
        return String(decoding: b, as: UTF8.self)
    }

    public static func audioCodecOK(_ f: UInt32) -> Bool { okCodecs.contains(fourcc(f)) }

    /** Image présente et aucune piste son lisible par VLC : son AC-4 (ou inconnu). */
    public static func needsRelay(videoTracks: Int, audioCodecs: [UInt32]) -> Bool {
        videoTracks > 0 && !audioCodecs.contains(where: audioCodecOK)
    }

    // Causes d'une coupure du son, pour le journal

    static func ffErrors(_ txt: String) -> [String] {
        txt.split(whereSeparator: { $0.isNewline }).map { $0.trimmingCharacters(in: .whitespaces) }
            .filter { !$0.hasPrefix("===") && ($0.contains("[error]") || $0.contains("[fatal]") || $0.contains("corrupt")) }
    }

    /** http://<tuner>:5004/auto/v<n°> → (adresse de status.json, numéro) ; nil si ce n'est pas un tuner HDHomeRun. */
    static func tunerAddress(_ src: String) -> (String, String)? {
        guard let u = URL(string: src), u.scheme == "http", let h = u.host else { return nil }
        let p = u.path.split(separator: "/")
        guard p.count == 2, p[0] == "auto" || p[0].hasPrefix("tuner"), p[1].hasPrefix("v") else { return nil }
        return ("http://\(h)/status.json", String(p[1].dropFirst()))
    }

    /** Réception du tuner qui lit cette chaîne (sinon de tous ceux qui servent). */
    static func tunerText(_ a: [[String: Any]], _ num: String) -> String {
        let all = a.filter { $0["VctNumber"] != nil }
        let mine = all.filter { $0.str("VctNumber") == num }
        return (mine.isEmpty ? all : mine).map { o in
            func v(_ k: String) -> String { o[k] == nil ? "?" : "\(o.int(k)) %" }
            return "\(o.str("Resource")) (\(o.str("VctNumber"))) : signal \(v("SignalStrengthPercent")), "
                + "qualité \(v("SignalQualityPercent")), symboles \(v("SymbolQualityPercent"))"
        }.joined(separator: " ; ")
    }

    // Langues : seule celle qu'on écoute est convertie (chacune coûte autant de processeur)

    private static let langLock = NSLock()
    private static var langStore: [String: [String]] = [:]
    /** Langues des pistes son de cette chaîne (codes, « eng »), vues par ffmpeg à son dernier passage ; vide si inconnues. */
    public static func langs(_ url: String) -> [String] { langLock.lock(); defer { langLock.unlock() }; return langStore[url] ?? [] }
    static func setLangs(_ url: String, _ l: [String]) { langLock.lock(); langStore[url] = l; langLock.unlock() }

    /** Les mêmes, dans le journal de ffmpeg : dernier flux ouvert à cette adresse ; vide s'il n'a pas fini de l'analyser. */
    public static func parseLangs(_ log: String, url: String) -> [String] {
        guard let a = log.range(of: "from '\(url)'", options: .backwards),
              let b = log.range(of: "Stream mapping", range: a.upperBound..<log.endIndex) else { return [] }
        return log[a.upperBound..<b.lowerBound].split(whereSeparator: { $0.isNewline }).compactMap { l in
            guard let s = l.range(of: "Stream #0:"), let e = l.range(of: ": Audio:"), s.upperBound <= e.lowerBound else { return nil }
            let id = l[s.upperBound..<e.lowerBound]                      // 1[0x32](eng)
            guard id.last == ")", let p = id.lastIndex(of: "(") else { return "und" }
            return String(id[id.index(after: p)...].dropLast())
        }
    }

    /** Noms de ces pistes, écrits comme ceux de VLC : « AC-4 - [English] », « AC-4 - [English 2] ». */
    public static func langNames(_ l: [String]) -> [String] {
        let en = Locale(identifier: "en")
        return l.enumerated().map { i, c in
            let n = TrackNames.code(c).flatMap { en.localizedString(forLanguageCode: $0) } ?? c
            let k = l[..<i].filter { $0 == c }.count + 1
            return "AC-4 - [\(n)\(k > 1 ? " \(k)" : "")]"
        }
    }

    /** Piste à convertir : la langue mémorisée, sinon la première ; -1 = toutes (langue voulue, mais pistes encore inconnues). */
    public static func pickTrack(_ l: [String], pref: String) -> Int {
        if pref.isEmpty { return 0 }
        if l.isEmpty { return -1 }
        return langNames(l).firstIndex { TrackNames.key($0) == pref } ?? 0
    }

    /** Arguments de ffmpeg : image copiée, son converti en AC-3 (piste track, -1 = toutes), sortie MPEG-TS sur stdout. */
    public static func ffmpegArgs(src: String, track: Int = -1) -> [String] {
        ["-hide_banner", "-nostdin", "-loglevel", "level+verbose", "-stats", "-stats_period", "10",
         "-fflags", "+genpts+discardcorrupt",
         "-probesize", "5000000", "-analyzeduration", "3000000", "-i", src,
         "-map", "0:v:0?", "-map", track < 0 ? "0:a?" : "0:a:\(track)?", "-c:v", "copy", "-c:a", "ac3", "-b:a", "384k", "-f", "mpegts", "pipe:1"]
    }

    /**
     * Erreur à afficher, tirée du journal de ffmpeg : dans le dernier lancement (après le dernier « === »),
     * la première ligne [error] ou [fatal] (la plus précise), sinon la dernière ligne utile ; sans les
     * avertissements sans importance ni les statistiques ; préfixes « [mpegts @ 0x…] [error] » retirés.
     */
    public static func lastFfError(_ log: String) -> String? {
        var best: Substring?, firstErr: Substring?
        for raw in log.split(omittingEmptySubsequences: true, whereSeparator: { $0.isNewline }) {
            let l = raw.drop { $0 == " " }
            if l.hasPrefix("===") { best = nil; firstErr = nil; continue }
            if l.isEmpty || l.contains("non-existing PPS") || l.contains("Last message repeated")
                || l.hasPrefix("frame=") || l.hasPrefix("size=") || l.contains("[info]") || l.contains("[verbose]") { continue }
            if firstErr == nil && (l.contains("[error]") || l.contains("[fatal]")) { firstErr = l }
            best = l
        }
        guard var b = firstErr ?? best else { return nil }
        for _ in 0..<3 where b.first == "[" {
            guard let e = b.firstIndex(of: "]") else { break }
            b = b[b.index(after: e)...].drop { $0 == " " }
        }
        let t = b.trimmingCharacters(in: .whitespaces)
        return t.isEmpty ? nil : t
    }

    /** Architectures d'un exécutable Mach-O (universel ou non) : ["arm64", "x86_64"]. */
    public static func machoArchs(_ d: Data) -> [String] {
        let b = [UInt8](d.prefix(4096))
        func be32(_ o: Int) -> UInt32 { o + 4 <= b.count ? b[o..<o + 4].reduce(0) { $0 << 8 | UInt32($1) } : 0 }
        func le32(_ o: Int) -> UInt32 { o + 4 <= b.count ? b[o..<o + 4].reversed().reduce(0) { $0 << 8 | UInt32($1) } : 0 }
        func name(_ t: UInt32) -> String {
            switch t { case 0x0100000c: return "arm64"; case 0x01000007: return "x86_64"; default: return String(format: "cpu 0x%x", t) }
        }
        switch be32(0) {
        case 0xcafebabe, 0xcafebabf:
            let n = Int(be32(4))
            let step = be32(0) == 0xcafebabe ? 20 : 32
            return (0..<min(n, 8)).map { name(be32(8 + $0 * step)) }
        case 0xcffaedfe:   // Mach-O 64 bits petit-boutiste
            return [name(le32(4))]
        default:
            return b.starts(with: Array("#!".utf8)) ? ["script"] : []
        }
    }

    public static func sha256Hex(_ d: Data) -> String {
        var h = [UInt8](repeating: 0, count: Int(CC_SHA256_DIGEST_LENGTH))
        d.withUnsafeBytes { p in _ = CC_SHA256(p.baseAddress, CC_LONG(d.count), &h) }
        return h.map { String(format: "%02x", $0) }.joined()
    }

    public enum InstallError: Error, Equatable {
        case badSHA
        case cannotInstall(String)
    }

    /**
     * Vérifie le zip (SHA-256) et installe ffmpeg, LICENSE.txt et SOURCE.txt dans dir.
     * Le zip est décompressé par ditto ; ffmpeg rendu exécutable, sans attribut de quarantaine.
     */
    public static func install(zip: Data, sha: String = zipSHA, into dir: URL) throws {
        guard sha256Hex(zip).lowercased() == sha.lowercased() else { throw InstallError.badSHA }
        let fm = FileManager.default
        let tmp = fm.temporaryDirectory.appendingPathComponent("hrp-ac4-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: tmp) }
        do {
            try fm.createDirectory(at: tmp, withIntermediateDirectories: true)
            let z = tmp.appendingPathComponent("a.zip")
            try zip.write(to: z)
            let x = tmp.appendingPathComponent("x")
            let p = Process()
            p.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
            p.arguments = ["-x", "-k", z.path, x.path]
            try p.run()
            p.waitUntilExit()
            guard p.terminationStatus == 0 else { throw InstallError.cannotInstall("ditto") }
            try fm.createDirectory(at: dir, withIntermediateDirectories: true)
            for f in files {
                let s = x.appendingPathComponent(f)
                guard fm.fileExists(atPath: s.path) else { throw InstallError.cannotInstall(f) }
                let part = dir.appendingPathComponent(f + ".part")
                try? fm.removeItem(at: part)
                try fm.copyItem(at: s, to: part)
                removexattr(part.path, "com.apple.quarantine", 0)
                if f == "ffmpeg" { try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: part.path) }
                _ = try fm.replaceItemAt(dir.appendingPathComponent(f), withItemAt: part)
            }
        } catch let e as InstallError {
            throw e
        } catch {
            throw InstallError.cannotInstall(error.localizedDescription)
        }
    }
}

/**
 * Journal horodaté à la milliseconde (fichier texte UTF-8, en ajout), partagé entre fils.
 */
public final class Ac4Log: @unchecked Sendable {
    public let path: String
    private let lock = NSLock()
    public static let maxSize = 4 << 20

    public init(path: String) { self.path = path }

    /** Au-delà de 4 Mo, l'ancien journal devient .old et on repart de zéro. */
    public static func rotate(_ path: String, max: Int = maxSize) {
        let fm = FileManager.default
        guard let a = try? fm.attributesOfItem(atPath: path), let n = a[.size] as? Int, n > max else { return }
        try? fm.removeItem(atPath: path + ".old")
        try? fm.moveItem(atPath: path, toPath: path + ".old")
    }

    public static func stamp(_ d: Date = Date()) -> String {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.dateFormat = "yyyy-MM-dd HH:mm:ss.SSS"
        return f.string(from: d)
    }

    public func write(_ s: String) {
        append(Ac4Log.stamp() + "  " + s + "\n")
    }

    /** Texte brut ajouté tel quel (en-têtes du journal de ffmpeg). */
    public func append(_ s: String) {
        lock.lock(); defer { lock.unlock() }
        let fm = FileManager.default
        if !fm.fileExists(atPath: path) { fm.createFile(atPath: path, contents: nil) }
        guard let h = FileHandle(forWritingAtPath: path) else { return }
        h.seekToEndOfFile()
        h.write(Data(s.utf8))
        h.closeFile()
    }

    /** Fin du fichier (64 Ko au plus). */
    public func tail(_ max: Int = 65536) -> String {
        guard let h = FileHandle(forReadingAtPath: path) else { return "" }
        defer { h.closeFile() }
        let size = h.seekToEndOfFile()
        h.seek(toFileOffset: size > UInt64(max) ? size - UInt64(max) : 0)
        return String(decoding: h.readDataToEndOfFile(), as: UTF8.self)
    }
}

/**
 * Relais local : http://127.0.0.1:<port>/ac4/<génération>.  Chaque connexion de VLC dont la
 * génération est la courante lance ffmpeg sur la source et lui renvoie sa sortie ; zapper ou
 * arrêter change de génération et arrête ffmpeg (les vieilles connexions reçoivent 404).
 * Quand ffmpeg s'arrête tout seul (ou ne démarre pas), `lastError` donne la cause à afficher.
 */
/**
 * Enregistrement d'une chaîne AC-4 : ffmpeg lit le flux du tuner, copie l'image et convertit le son en
 * AC-3 (mêmes options que le relais) ; sa sortie est ajoutée au fichier .ts.  Indépendant du relais de
 * l'image (un ffmpeg par enregistrement).  Le Recorder relance une tâche si ffmpeg s'arrête trop tôt.
 */
public final class Ac4RecTask: @unchecked Sendable {
    public let ffmpegPath: String
    public let logPath: String
    private let lock = NSLock()
    private var _bytes: Int64 = 0
    private var _running = false
    private var _error: String?
    private var proc: Process?
    private var cancelled = false

    public init(ffmpegPath: String, logPath: String) {
        self.ffmpegPath = ffmpegPath
        self.logPath = logPath
    }

    public var bytes: Int64 { lock.lock(); defer { lock.unlock() }; return _bytes }
    public var running: Bool { lock.lock(); defer { lock.unlock() }; return _running }
    public var error: String? { lock.lock(); defer { lock.unlock() }; return _error }

    /** Lance ffmpeg sur src, sortie ajoutée à file (créé si besoin). */
    public func start(src: String, file: URL) {
        if !FileManager.default.fileExists(atPath: file.path) {
            FileManager.default.createFile(atPath: file.path, contents: nil)
        }
        guard let h = try? FileHandle(forWritingTo: file) else {
            lock.lock(); _error = "\(file.path) : écriture impossible"; lock.unlock()
            return
        }
        h.seekToEndOfFile()
        let args = Ac4.ffmpegArgs(src: src)
        Ac4Log(path: logPath).append("\n=== \(Ac4Log.stamp())  HomeRun Player \(Ac4Relay.appVersion) — \(Ac4Relay.commandLine(ffmpegPath, args)) (enregistrement)\n")
        let p = Process()
        p.executableURL = URL(fileURLWithPath: ffmpegPath)
        p.arguments = args
        let out = Pipe()
        p.standardOutput = out
        p.standardInput = FileHandle.nullDevice
        let efd = Darwin.open(logPath, O_WRONLY | O_APPEND | O_CREAT, 0o644)
        let errH = efd >= 0 ? FileHandle(fileDescriptor: efd, closeOnDealloc: true) : nil
        p.standardError = errH ?? FileHandle.nullDevice
        lock.lock()
        if cancelled { lock.unlock(); try? errH?.close(); try? h.close(); return }
        do { try p.run() } catch {
            _error = String(format: Ac4Relay.cannotStartFormat, error.localizedDescription)
            lock.unlock()
            try? errH?.close()
            try? h.close()
            return
        }
        proc = p
        _running = true
        _error = nil
        lock.unlock()
        try? errH?.close()
        try? out.fileHandleForWriting.close()
        let rd = out.fileHandleForReading
        let t = Thread { [self] in
            while true {
                let d = rd.availableData                     // bloquant ; vide à la fin de la sortie
                if d.isEmpty { break }
                h.write(d)
                lock.lock(); _bytes += Int64(d.count); lock.unlock()
            }
            try? h.synchronize()
            try? h.close()
            p.waitUntilExit()
            lock.lock()
            if !cancelled { _error = String(format: Ac4Relay.stoppedFormat, "code \(p.terminationStatus)") }
            _running = false
            proc = nil
            lock.unlock()
        }
        t.start()
    }

    /** Arrêt demandé (fin de l'enregistrement) : ffmpeg arrêté, sa sortie se ferme. */
    public func cancel() {
        lock.lock()
        cancelled = true
        let p = proc
        lock.unlock()
        if let p = p, p.isRunning { p.terminate() }
    }
}

public final class Ac4Relay: @unchecked Sendable {
    public let ffmpegPath: String
    /** Journal de ffmpeg (sa sortie d'erreur, en ajout). */
    public let logPath: String
    /** Journal de l'appli. */
    public let log: Ac4Log?
    public private(set) var port = 0
    /** Textes traduits (fixés par l'appli) : « … ffmpeg s'est arrêté — %@ », « … n'a pas pu démarrer (%@) ». */
    public static var stoppedFormat = "AC-4 sound: ffmpeg stopped — %@"
    public static var cannotStartFormat = "AC-4 sound: ffmpeg could not start (%@)"
    /** Version de l'appli, pour l'en-tête du journal de ffmpeg. */
    public static var appVersion = ""

    private let lock = NSLock()
    private var listenFD: Int32 = -1
    private var gen = 0
    private var src = ""
    private var trk = -1
    private var proc: Process?
    private var lastErr: String?
    private var lastCode: Int32?

    public init(ffmpegPath: String, logPath: String, log: Ac4Log? = nil) {
        self.ffmpegPath = ffmpegPath
        self.logPath = logPath
        self.log = log
    }

    /** Génération courante (tests). */
    public var generation: Int { lock.lock(); defer { lock.unlock() }; return gen }

    /** ffmpeg en cours (tests). */
    public var running: Bool { lock.lock(); defer { lock.unlock() }; return proc?.isRunning ?? false }

    /** Adresse lue et piste son convertie (-1 = toutes). */
    public var source: String { lock.lock(); defer { lock.unlock() }; return src }
    public var track: Int { lock.lock(); defer { lock.unlock() }; return trk }

    /** Cause du dernier échec du relais en cours (nil si aucun). */
    public var lastError: String? { lock.lock(); defer { lock.unlock() }; return lastErr }

    /** Code de sortie du dernier ffmpeg (nil si inconnu). */
    public var lastExitCode: Int32? { lock.lock(); defer { lock.unlock() }; return lastCode }

    /** Adresse locale à donner à VLC pour lire src par ffmpeg ; nil si le serveur ne démarre pas. */
    public func url(for source: String, name: String = "", audioPref: String = "") -> String? {
        guard serverUp() else {
            log?.write("ÉCHEC : serveur local du relais non démarré (errno \(errno))")
            return nil
        }
        let t = Ac4.pickTrack(Ac4.langs(source), pref: audioPref)
        lock.lock()
        src = source
        trk = t
        gen += 1
        let g = gen
        lastErr = nil
        killLocked()
        lock.unlock()
        let u = "http://127.0.0.1:\(port)/ac4/\(g)"
        log?.write("relais pour « \(name) » (\(source)) : génération \(g), \(u)")
        return u
    }

    /** Zapping vers une chaîne normale, arrêt : plus de relais. */
    public func stopRelay() {
        log?.write("relais arrêté (zapping vers une chaîne normale, arrêt ou fichier)")
        lock.lock()
        gen += 1
        killLocked()
        lock.unlock()
    }

    /** Fermeture de l'appli. */
    public func shutdown() {
        stopRelay()
        lock.lock()
        if listenFD >= 0 { Darwin.close(listenFD); listenFD = -1 }
        lock.unlock()
    }

    private func killLocked() {
        if let p = proc, p.isRunning { p.terminate() }
        proc = nil
    }

    private func serverUp() -> Bool {
        lock.lock(); defer { lock.unlock() }
        if listenFD >= 0 { return true }
        let fd = socket(AF_INET, SOCK_STREAM, 0)
        guard fd >= 0 else { return false }
        var a = sockaddr_in()
        a.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        a.sin_family = sa_family_t(AF_INET)
        a.sin_addr.s_addr = inet_addr("127.0.0.1")
        a.sin_port = 0
        var len = socklen_t(MemoryLayout<sockaddr_in>.size)
        let ok = withUnsafeMutablePointer(to: &a) { p -> Bool in
            p.withMemoryRebound(to: sockaddr.self, capacity: 1) { sp in
                bind(fd, sp, len) == 0 && Darwin.listen(fd, 8) == 0 && getsockname(fd, sp, &len) == 0
            }
        }
        guard ok else { Darwin.close(fd); return false }
        port = Int(UInt16(bigEndian: a.sin_port))
        listenFD = fd
        let t = Thread { [self] in acceptLoop(fd) }
        t.name = "ac4-relay"
        t.start()
        return true
    }

    private func acceptLoop(_ fd: Int32) {
        while true {
            let c = Darwin.accept(fd, nil, nil)
            if c < 0 {
                if errno == EINTR { continue }
                return
            }
            let t = Thread { [self] in client(c) }
            t.start()
        }
    }

    private static func sendAll(_ fd: Int32, _ p: UnsafeRawPointer, _ n: Int) -> Bool {
        var k = 0
        while k < n {
            let r = Darwin.send(fd, p + k, n - k, 0)
            if r <= 0 { if r < 0 && errno == EINTR { continue }; return false }
            k += r
        }
        return true
    }

    private static func reply(_ fd: Int32, _ s: String) {
        var b = Array(s.utf8)
        _ = sendAll(fd, &b, b.count)
    }

    /** Ligne de commande lisible (journal). */
    static func commandLine(_ exe: String, _ args: [String]) -> String {
        ([exe] + args).map { $0.contains(" ") || $0.isEmpty ? "\"\($0)\"" : $0 }.joined(separator: " ")
    }

    private var ffPos: UInt64 = 0          // journal de ffmpeg déjà examiné
    private var whyAt = Date.distantPast   // dernière recherche de cause

    /** « ; N erreur(s) de ffmpeg, la dernière : … » depuis le dernier appel, sinon "". */
    private func ffNews() -> String {
        guard let f = FileHandle(forReadingAtPath: logPath) else { return "" }
        defer { try? f.close() }
        lock.lock()
        defer { lock.unlock() }
        guard let end = try? f.seekToEnd() else { return "" }
        let at = min(max(ffPos, end > 65536 ? end - 65536 : 0), end)
        ffPos = end
        guard (try? f.seek(toOffset: at)) != nil, let d = try? f.readToEnd() else { return "" }
        let e = Ac4.ffErrors(String(decoding: d, as: UTF8.self))
        return e.isEmpty ? "" : " ; \(e.count) erreur(s) de ffmpeg, la dernière : \(e.last!.prefix(200))"
    }

    /** Après un incident (une fois par 10 s au plus) : réception du tuner et nouvelles erreurs de ffmpeg, au journal. */
    private func explain(_ source: String) {
        guard Date().timeIntervalSince(whyAt) >= 10 else { return }
        whyAt = Date()
        Task.detached { [self] in
            var a = ""
            if let (u, num) = Ac4.tunerAddress(source) {
                a = ((try? await Net.getJSON(u, timeout: 3)) as? [[String: Any]]).map { Ac4.tunerText($0, num) } ?? "tuner muet"
            }
            let b = ffNews()
            if !a.isEmpty || !b.isEmpty { log?.write("    à ce moment-là : \(a.isEmpty ? String(b.dropFirst(3)) : a + b)") }
        }
    }

    /** Temps de processeur pris par ffmpeg (ms). */
    private static func cpuMs(_ pid: Int32) -> Int64 {
        var i = proc_taskinfo()
        let n = Int32(MemoryLayout<proc_taskinfo>.size)
        guard proc_pidinfo(pid, PROC_PIDTASKINFO, 0, &i, n) == n else { return 0 }
        var tb = mach_timebase_info_data_t()
        mach_timebase_info(&tb)
        return Int64(Double(i.pti_total_user + i.pti_total_system) * Double(tb.numer) / Double(max(tb.denom, 1)) / 1e6)
    }

    private func client(_ c: Int32) {
        defer { Darwin.close(c) }
        var one: Int32 = 1
        setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, socklen_t(MemoryLayout<Int32>.size))
        // requête
        var req = [UInt8]()
        var buf = [UInt8](repeating: 0, count: 2048)
        while req.count < 8192 {
            let r = Darwin.recv(c, &buf, buf.count, 0)
            if r <= 0 { break }
            req += buf[0..<r]
            if req.count >= 4, String(decoding: req, as: UTF8.self).contains("\r\n\r\n") { break }
        }
        let line = String(decoding: req, as: UTF8.self).split(separator: "\r\n").first.map(String.init) ?? ""
        let parts = line.split(separator: " ")
        var g = -1
        if parts.count >= 2, parts[0] == "GET", parts[1].hasPrefix("/ac4/") { g = Int(parts[1].dropFirst(5)) ?? -1 }
        log?.write("connexion de VLC : « \(line) » (génération attendue \(generation))")

        lock.lock()
        guard g == gen, !src.isEmpty else {
            lock.unlock()
            log?.write("  → 404 (ancienne génération ou requête inconnue)")
            Ac4Relay.reply(c, "HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n")
            return
        }
        let source = src
        let track = trk
        lock.unlock()
        log?.write("  source : \(source)")

        // ffmpeg : sortie d'erreur ajoutée au journal de ffmpeg, après un en-tête
        let args = Ac4.ffmpegArgs(src: source, track: track)
        let cmd = Ac4Relay.commandLine(ffmpegPath, args)
        let ffLog = Ac4Log(path: logPath)
        ffLog.append("\n=== \(Ac4Log.stamp())  HomeRun Player \(Ac4Relay.appVersion) — \(cmd)\n")
        let p = Process()
        p.executableURL = URL(fileURLWithPath: ffmpegPath)
        p.arguments = args
        let out = Pipe()
        p.standardOutput = out
        p.standardInput = FileHandle.nullDevice
        // O_APPEND : chaque écriture de ffmpeg va à la fin, même si un autre lancement écrit aussi
        let efd = Darwin.open(logPath, O_WRONLY | O_APPEND | O_CREAT, 0o644)
        let errH = efd >= 0 ? FileHandle(fileDescriptor: efd, closeOnDealloc: true) : nil
        if errH == nil { log?.write("journal de ffmpeg impossible à ouvrir (errno \(errno)) : \(logPath)") }
        p.standardError = errH ?? FileHandle.nullDevice
        lock.lock()
        guard g == gen else {
            lock.unlock()
            log?.write("  → 404 (zapping pendant la préparation)")
            Ac4Relay.reply(c, "HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n")
            return
        }
        killLocked()
        ffPos = (try? FileManager.default.attributesOfItem(atPath: logPath))?[.size] as? UInt64 ?? 0
        do { try p.run() } catch {
            let ns = error as NSError
            let why = "\(ns.localizedDescription) [\(ns.domain) \(ns.code)]"
            lastErr = String(format: Ac4Relay.cannotStartFormat, why)
            lastCode = nil
            lock.unlock()
            try? errH?.close()
            log?.write("ÉCHEC du lancement de ffmpeg (Process.run) : \(why) — \(cmd)")
            log?.write("  → 503 (ffmpeg non lancé)")
            Ac4Relay.reply(c, "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n")
            return
        }
        proc = p
        lock.unlock()
        try? errH?.close()
        try? out.fileHandleForWriting.close()
        log?.write("ffmpeg lancé, pid \(p.processIdentifier) : \(cmd)")

        // flux converti, jusqu'à la fin, la déconnexion de VLC ou le zapping
        let t0 = Date()
        var total = 0
        var lastLog = t0
        var why = "réponse 200 non envoyée à VLC"
        let ok = "HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\n\r\n"
        var okBytes = Array(ok.utf8)
        if Ac4Relay.sendAll(c, &okBytes, okBytes.count) {
            why = "fin de la sortie de ffmpeg (ffmpeg arrêté)"
            let rd = out.fileHandleForReading.fileDescriptor
            var data = [UInt8](repeating: 0, count: 188 * 1024)
            let w = TsWatch { [log] s in log?.write(s) }
            func ms() -> Int64 { Int64(DispatchTime.now().uptimeNanoseconds / 1_000_000) }
            var cpu = Ac4Relay.cpuMs(p.processIdentifier)
            while true {
                if generation != g { why = "zapping (nouvelle génération)"; break }
                let r0 = ms()
                let n = Darwin.read(rd, &data, data.count)
                if n < 0 && errno == EINTR { continue }
                if n <= 0 { break }
                let r1 = ms()
                let bad = data.withUnsafeBufferPointer {
                    w.feed(UnsafeBufferPointer(rebasing: $0[0..<n]), now: r1, waited: total == 0 ? 0 : r1 - r0)
                }
                if bad { explain(source) }
                if total == 0 {
                    log?.write("  premiers octets de ffmpeg après \(Int(Date().timeIntervalSince(t0) * 1000)) ms")
                    let l = Ac4.parseLangs(ffLog.tail(), url: source)
                    if !l.isEmpty {
                        Ac4.setLangs(source, l)
                        log?.write("  langues : \(l.joined(separator: ", ")) ; convertie : "
                            + (track < 0 ? "toutes" : track < l.count ? l[track] : "piste absente, relance"))
                        if track >= l.count { why = "piste son absente"; break }      // la chaîne a changé de pistes
                    }
                }
                total += n
                if !Ac4Relay.sendAll(c, &data, n) { why = "VLC a fermé la connexion"; break }
                if Date().timeIntervalSince(lastLog) >= 30 {
                    let c1 = Ac4Relay.cpuMs(p.processIdentifier)
                    let pc = Int(Double(c1 - cpu) / Date().timeIntervalSince(lastLog) / 10)
                    lastLog = Date()
                    cpu = c1
                    log?.write("  … \(total / 1024) Ko relayés en \(Int(lastLog.timeIntervalSince(t0))) s ; \(w.summary(now: ms())) ; "
                        + "processeur pour la conversion : \(pc) % d'un cœur" + ffNews())
                }
            }
        }
        try? out.fileHandleForReading.close()
        lock.lock()
        let mine = g == gen
        if proc === p { killLocked() } else if p.isRunning { p.terminate() }
        lock.unlock()
        if !mine && why.hasPrefix("fin de la sortie") { why = "zapping (ffmpeg arrêté par l'appli)" }
        // code de sortie (2 s au plus)
        for _ in 0..<20 where p.isRunning { usleep(100_000) }
        var code: Int32?
        var end = "toujours en cours"
        if !p.isRunning {
            code = p.terminationStatus
            end = p.terminationReason == .uncaughtSignal ? "signal \(p.terminationStatus)" : "code de sortie \(p.terminationStatus)"
        }
        log?.write("  relais terminé : \(why) ; \(total / 1024) Ko en \(Int(Date().timeIntervalSince(t0))) s ; ffmpeg : \(end)")
        if mine && why.hasPrefix("fin de la sortie") {   // ffmpeg s'est arrêté tout seul : cause pour l'écran
            var e = Ac4.lastFfError(ffLog.tail()) ?? ""
            let codeText = p.isRunning ? "" : (p.terminationReason == .uncaughtSignal ? "signal \(p.terminationStatus)" : "code \(p.terminationStatus)")
            if e.isEmpty { e = codeText } else if !codeText.isEmpty && codeText != "code 0" { e += " (\(codeText))" }
            if e.isEmpty { e = "?" }
            let msg = String(format: Ac4Relay.stoppedFormat, e)
            lock.lock()
            if g == gen { lastErr = msg; lastCode = code }
            lock.unlock()
            log?.write("  erreur affichée : \(msg)")
        }
    }
}
