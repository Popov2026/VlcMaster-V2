import AppKit
import Darwin

/**
 * Son des chaînes ATSC 3.0 (AC-4) dans l'appli : ffmpeg installé dans Application Support,
 * chaînes repérées, relais (Ac4Relay, cœur) et téléchargement.  Un relais par image ; celui de l'encart ne
 * démarre que si on lui donne le son.
 *                                                                              (↔ src/ac4.h)
 */
@MainActor
final class Ac4Manager {
    static let shared = Ac4Manager()

    /** ~/Library/Application Support/HomeRun Player/ffmpeg-ac4-2 */
    let dir: URL
    let relay: Ac4Relay
    /** Relais de l'encart. */
    let pipRelay: Ac4Relay
    /** L'image principale passe par le relais. */
    private(set) var active = false
    /** L'encart passe par le relais. */
    private(set) var pipActive = false
    /** Téléchargement en cours. */
    private(set) var busy = false

    static let changed = Notification.Name("HomeRunAc4Changed")

    /** Journal de l'appli ($TMPDIR/HomeRunPlayer-ac4.log) et de ffmpeg ($TMPDIR/HomeRunPlayer-ffmpeg.log). */
    let log: Ac4Log
    let ffLogPath: String

    private init() {
        let sup = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
            ?? URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("Library/Application Support")
        dir = sup.appendingPathComponent("HomeRun Player/ffmpeg-ac4-2", isDirectory: true)   // -2 : filtres de conversion
        let tmp = FileManager.default.temporaryDirectory
        let appLog = tmp.appendingPathComponent("HomeRunPlayer-ac4.log").path
        ffLogPath = tmp.appendingPathComponent("HomeRunPlayer-ffmpeg.log").path
        Ac4Log.rotate(appLog)            // bornés à 4 Mo : l'ancien devient .old
        Ac4Log.rotate(ffLogPath)
        log = Ac4Log(path: appLog)
        relay = Ac4Relay(ffmpegPath: dir.appendingPathComponent("ffmpeg").path, logPath: ffLogPath, log: log)
        pipRelay = Ac4Relay(ffmpegPath: relay.ffmpegPath, logPath: ffLogPath, log: log)
        Ac4Relay.appVersion = Prefs.appVersion
        Ac4Relay.stoppedFormat = L("ac4_ff_stopped")
        Ac4Relay.cannotStartFormat = L("ac4_ff_nostart")
        logHeader()
    }

    /** En-tête de session : version, option, ffmpeg (chemin, taille, architectures), architecture de l'appli. */
    private func logHeader() {
        let ff = relay.ffmpegPath
        let fm = FileManager.default
        var ffText = "ABSENT"
        if let a = try? fm.attributesOfItem(atPath: ff) {
            let size = (a[.size] as? Int) ?? 0
            let perm = (a[.posixPermissions] as? Int).map { String($0, radix: 8) } ?? "?"
            let archs = (try? Data(contentsOf: URL(fileURLWithPath: ff), options: .mappedIfSafe)).map { Ac4.machoArchs($0) } ?? []
            ffText = "présent (\(size) octets, droits \(perm), \(archs.isEmpty ? "format inconnu" : archs.joined(separator: "+")), "
                + (fm.isExecutableFile(atPath: ff) ? "exécutable" : "NON exécutable")
                + (getxattr(ff, "com.apple.quarantine", nil, 0, 0, 0) >= 0 ? ", QUARANTAINE" : "") + ")"
        }
        log.write("=== HomeRun Player \(Prefs.appVersion) — option son AC-4 \(Prefs.ac4 ? "ACTIVÉE" : "désactivée") ; "
            + "ffmpeg \(ffText) : \(ff)")
        log.write("    macOS \(ProcessInfo.processInfo.operatingSystemVersionString) ; appli \(Ac4Manager.processArch())"
            + " ; machine \(Ac4Manager.machine())")
    }

    /** Architecture du processus de l'appli (arm64, x86_64, x86_64 sous Rosetta). */
    static func processArch() -> String {
        #if arch(arm64)
        let a = "arm64"
        #else
        let a = "x86_64"
        #endif
        var t: Int32 = 0
        var n = MemoryLayout<Int32>.size
        let rosetta = sysctlbyname("sysctl.proc_translated", &t, &n, nil, 0) == 0 && t == 1
        return rosetta ? a + " (Rosetta)" : a
    }

    static func machine() -> String {
        var n = 0
        sysctlbyname("hw.machine", nil, &n, nil, 0)
        var b = [CChar](repeating: 0, count: max(n, 1))
        sysctlbyname("hw.machine", &b, &n, nil, 0)
        var m = String(cString: b)
        n = 0
        sysctlbyname("machdep.cpu.brand_string", nil, &n, nil, 0)
        if n > 0 {
            var c = [CChar](repeating: 0, count: n)
            sysctlbyname("machdep.cpu.brand_string", &c, &n, nil, 0)
            m += ", " + String(cString: c)
        }
        return m
    }

    /** Ouvre les deux journaux (Console ou l'éditeur par défaut) ; false s'il n'y en a aucun. */
    func openLogs() -> Bool {
        var any = false
        for p in [log.path, ffLogPath] where FileManager.default.fileExists(atPath: p) {
            NSWorkspace.shared.open(URL(fileURLWithPath: p))
            any = true
        }
        return any
    }

    static let logMail = "contact.popovradio@gmail.com"

    /** Fin (2 Mo) d'un journal, à partir d'un début de ligne ; nil s'il est vide ou absent. */
    private static func logTail(_ path: String, cap: Int = 2 << 20) -> Data? {
        guard let d = FileManager.default.contents(atPath: path), !d.isEmpty else { return nil }
        var t = d
        if d.count > cap {
            t = d.suffix(cap)
            if let nl = t.firstIndex(of: 10) { t = t.suffix(from: t.index(after: nl)) }
        }
        let name = (path as NSString).lastPathComponent
        var out = Data("\n##### \(name) (\(d.count / 1024) Ko)\(d.count > cap ? " — fin" : "")\n".utf8)
        out.append(t)
        return out
    }

    /**
     * « Envoyer au développeur » : e-mail tout prêt, journal joint si la messagerie le permet, sinon montré dans le
     * Finder.  Rien ne part sans l'utilisateur.  false s'il n'y a aucun journal.          (↔ src/update.h)
     */
    func sendLogs() -> Bool {
        let parts = [log.path, ffLogPath].compactMap { Ac4Manager.logTail($0) }
        if parts.isEmpty { return false }
        var d = Data(("HomeRun Player \(Prefs.appVersion) — macOS \(ProcessInfo.processInfo.operatingSystemVersionString), "
            + "\(Ac4Manager.machine())\n\(Ac4Manager.logMail)\n").utf8)
        for p in parts { d.append(p) }
        let f = FileManager.default.temporaryDirectory.appendingPathComponent("HomeRunPlayer-log.txt")
        do { try d.write(to: f) } catch { UI.alert(error.localizedDescription); return true }
        if UI.alert(L("log_send"), L("log_send_ask", Ac4Manager.logMail, f.path), buttons: [L("ok"), L("cancel")]) != 0 { return true }
        let subject = "HomeRun Player \(Prefs.appVersion) — AC-4 log — macOS"
        let body = L("log_send_body")
        let items: [Any] = [body, f]
        if let s = NSSharingService(named: .composeEmail), s.canPerform(withItems: items) {
            s.recipients = [Ac4Manager.logMail]
            s.subject = subject
            s.perform(withItems: items)
            return true
        }
        NSWorkspace.shared.activateFileViewerSelecting([f])
        var c = URLComponents()
        c.scheme = "mailto"
        c.path = Ac4Manager.logMail
        c.queryItems = [URLQueryItem(name: "subject", value: subject), URLQueryItem(name: "body", value: body)]
        if let u = c.url { NSWorkspace.shared.open(u) }
        return true
    }

    /** Cause de l'échec du relais en cours, si ffmpeg s'est arrêté ou n'a pas démarré. */
    var failText: String? { active ? relay.lastError : nil }
    var pipFailText: String? { pipActive ? pipRelay.lastError : nil }

    var installed: Bool { FileManager.default.isExecutableFile(atPath: relay.ffmpegPath) }

    func isKnown(_ url: String) -> Bool { Prefs.ac4Channels.contains(url) }

    func remember(_ url: String) {
        var s = Prefs.ac4Channels
        s.insert(url)
        Prefs.ac4Channels = s
    }

    /** Cette chaîne doit-elle passer par le relais ? */
    func wants(_ url: String) -> Bool { Prefs.ac4 && installed && isKnown(url) }

    /** Adresse à donner au lecteur principal pour la chaîne url (relais ou flux direct). */
    func playURL(for url: String, name: String = "") -> String {
        if wants(url), let r = relay.url(for: url, name: name, audioPref: Prefs.audioPref) {
            active = true
            return r
        }
        stop()
        return url
    }

    func stop() {
        guard active else { return }
        active = false
        relay.stopRelay()
    }

    /** Même chose pour l'encart, quand c'est lui qu'on écoute. */
    func pipURL(for url: String, name: String = "") -> String {
        if wants(url), let r = pipRelay.url(for: url, name: name + " (encart)", audioPref: Prefs.audioPref) {
            pipActive = true
            return r
        }
        stopPip()
        return url
    }

    func stopPip() {
        guard pipActive else { return }
        pipActive = false
        pipRelay.stopRelay()
    }

    func shutdown() {
        active = false
        pipActive = false
        pipRelay.shutdown()
        relay.shutdown()
    }

    /** Télécharge ffmpeg-ac4-macos-universal.zip, vérifie son SHA-256, l'installe et active l'option. */
    func download() {
        guard !busy else { return }
        busy = true
        NotificationCenter.default.post(name: Ac4Manager.changed, object: nil)
        let dest = dir
        let lg = log
        Task {
            var err: String?
            do {
                lg.write("téléchargement de ffmpeg AC-4 : \(Ac4.zipURL)")
                let data = try await Net.request(Ac4.zipURL, timeout: 120)
                lg.write("  reçu \(data.count) octets, SHA-256 \(Ac4.sha256Hex(data)) (attendu \(Ac4.zipSHA))")
                try await Task.detached { try Ac4.install(zip: data, into: dest) }.value
            } catch Ac4.InstallError.badSHA {
                err = L("ac4_bad_sha")
            } catch Ac4.InstallError.cannotInstall(let what) {
                err = L("ac4_cannot_install", what, dest.path)
            } catch {
                err = Net.describe(error)
            }
            self.busy = false
            lg.write("  installation : \(err ?? "réussie")")
            if err == nil { self.logHeader() }
            if let e = err {
                NotificationCenter.default.post(name: Ac4Manager.changed, object: nil)
                UI.alert(L("ac4_dl_failed", e), style: .warning)
            } else {
                Prefs.ac4 = true
                NotificationCenter.default.post(name: Ac4Manager.changed, object: nil)
                AppDelegate.shared.mainWC.ac4SettingsChanged()
            }
        }
    }
}
