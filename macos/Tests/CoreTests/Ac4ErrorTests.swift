import XCTest
import Network
@testable import HomeRunCore

/**
 * Relais AC-4 : journaux et erreur de ffmpeg affichée.
 * Les échecs réels (connexion refusée, flux invalide) et la sortie de bout en bout se testent avec le vrai
 * ffmpeg AC-4 de la release (FFMPEG_AC4, fourni par la CI après vérification de son SHA-256).
 */
final class Ac4ErrorTests: XCTestCase {

    // MARK: dernière ligne utile du journal de ffmpeg

    func testLastFfError() {
        let log = """

        === 2026-12-06 10:00:00.000  HomeRun Player 3.13 — ffmpeg -i http://old
        [tcp @ 0x600000a] [error] Connection to tcp://10.0.0.1:5004 failed: Operation timed out

        === 2026-12-06 10:05:00.000  HomeRun Player 3.13 — ffmpeg -i http://192.168.1.90:5004/auto/v5.1
        [info] Input #0, mpegts, from 'http://192.168.1.90:5004/auto/v5.1':
        [verbose] [hevc @ 0x7f8] non-existing PPS 0 referenced
        [tcp @ 0x6000012c] [error] Connection to tcp://192.168.1.90:5004 failed: Connection refused
        [in#0 @ 0x60000] [fatal] Error opening input: Connection refused
        [fatal] Error opening input files: Connection refused
        [info] frame=  0 fps=0.0 q=0.0 size=       0KiB time=N/A bitrate=N/A speed=N/A
        """
        // dernier lancement seulement, première erreur (la plus précise), préfixes retirés
        XCTAssertEqual(Ac4.lastFfError(log), "Connection to tcp://192.168.1.90:5004 failed: Connection refused")

        // sans [error] : dernière ligne utile, sans les avertissements sans importance ni les statistiques
        let warn = """
        === x
        [mpegts @ 0x1] [warning] Packet corrupt (stream = 1, dts = 123)
        [hevc @ 0x2] [warning] non-existing PPS 0 referenced
            Last message repeated 4 times
        frame=  100 fps= 25 q=-1.0 size=    1024KiB time=00:00:04.00 bitrate=2097.2kbits/s speed=   1x\r
        """
        XCTAssertEqual(Ac4.lastFfError(warn), "Packet corrupt (stream = 1, dts = 123)")

        // ancien format sans niveau (-loglevel warning)
        XCTAssertEqual(Ac4.lastFfError("[mpegts @ 0x7fa] Invalid data found when processing input\r\n"),
                       "Invalid data found when processing input")
        XCTAssertEqual(Ac4.lastFfError("dyld[123]: Library not loaded: /opt/homebrew/lib/libx.dylib\n"),
                       "dyld[123]: Library not loaded: /opt/homebrew/lib/libx.dylib")
        XCTAssertNil(Ac4.lastFfError(""))
        XCTAssertNil(Ac4.lastFfError("=== seulement un en-tête\n\n"))
        XCTAssertNil(Ac4.lastFfError("=== x\n[info] Stream mapping:\n"))
    }

    func testMachoArchs() {
        func be(_ v: UInt32) -> [UInt8] { [UInt8(v >> 24), UInt8((v >> 16) & 0xff), UInt8((v >> 8) & 0xff), UInt8(v & 0xff)] }
        var fat = be(0xcafebabe) + be(2)
        fat += be(0x01000007) + be(3) + be(0x4000) + be(100) + be(14)
        fat += be(0x0100000c) + be(0) + be(0x8000) + be(100) + be(14)
        XCTAssertEqual(Ac4.machoArchs(Data(fat)), ["x86_64", "arm64"])
        XCTAssertEqual(Ac4.machoArchs(Data([0xcf, 0xfa, 0xed, 0xfe, 0x0c, 0x00, 0x00, 0x01])), ["arm64"])
        XCTAssertEqual(Ac4.machoArchs(Data("#!/bin/sh\n".utf8)), ["script"])
        XCTAssertEqual(Ac4.machoArchs(Data([1, 2, 3])), [])
        XCTAssertTrue(Ac4.ffmpegArgs(src: "x").joined(separator: " ").contains("-loglevel level+verbose -stats -stats_period 10"))
    }

    private func tempDir() throws -> URL {
        let d = FileManager.default.temporaryDirectory.appendingPathComponent("ac4err-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: d, withIntermediateDirectories: true)
        return d
    }

    func testLogAndRotate() throws {
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let p = d.appendingPathComponent("a.log").path
        let l = Ac4Log(path: p)
        l.write("première ligne")
        l.write("deuxième ligne")
        let t = try String(contentsOfFile: p, encoding: .utf8)
        let lines = t.split(separator: "\n")
        XCTAssertEqual(lines.count, 2)
        XCTAssertNotNil(lines[0].range(of: #"^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3}  première ligne$"#, options: .regularExpression), t)
        XCTAssertTrue(l.tail().hasSuffix("deuxième ligne\n"))
        Ac4Log.rotate(p, max: 1 << 20)                       // petit : gardé
        XCTAssertTrue(FileManager.default.fileExists(atPath: p))
        Ac4Log.rotate(p, max: 10)                            // trop grand : devient .old
        XCTAssertFalse(FileManager.default.fileExists(atPath: p))
        XCTAssertEqual(try String(contentsOfFile: p + ".old", encoding: .utf8), t)
        l.write("après")                                     // on repart de zéro
        XCTAssertEqual(try String(contentsOfFile: p, encoding: .utf8).split(separator: "\n").count, 1)
    }

    // MARK: relais (client HTTP minimal)

    /** GET sur le relais : (première ligne de la réponse, corps), lecture jusqu'à la fin ou 30 s. */
    private func get(_ url: String) -> (String, [UInt8]) {
        guard let u = URL(string: url), let port = u.port else { return ("", []) }
        let fd = socket(AF_INET, SOCK_STREAM, 0)
        defer { close(fd) }
        var tv = timeval(tv_sec: 30, tv_usec: 0)
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, socklen_t(MemoryLayout<timeval>.size))
        var a = sockaddr_in()
        a.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        a.sin_family = sa_family_t(AF_INET)
        a.sin_addr.s_addr = inet_addr("127.0.0.1")
        a.sin_port = UInt16(port).bigEndian
        let ok = withUnsafePointer(to: &a) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(fd, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) == 0 }
        }
        guard ok else { return ("connect", []) }
        let req = Array("GET \(u.path) HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n".utf8)
        _ = req.withUnsafeBytes { send(fd, $0.baseAddress, req.count, 0) }
        var all = [UInt8]()
        var buf = [UInt8](repeating: 0, count: 65536)
        while true {
            let n = recv(fd, &buf, buf.count, 0)
            if n <= 0 { break }
            all += buf[0..<n]
        }
        guard let r = all.indices.dropLast(3).first(where: { all[$0] == 13 && all[$0 + 1] == 10 && all[$0 + 2] == 13 && all[$0 + 3] == 10 })
        else { return (String(decoding: all, as: UTF8.self), []) }
        let head = String(decoding: all[0..<r], as: UTF8.self)
        return (head.components(separatedBy: "\r\n").first ?? "", Array(all[(r + 4)...]))
    }

    private func waitFor(_ secs: Double = 10, _ cond: () -> Bool) -> Bool {
        for _ in 0..<Int(secs * 10) { if cond() { return true }; usleep(100_000) }
        return cond()
    }

    /** Faux ffmpeg qui échoue comme le vrai : message d'erreur sur stderr, code 1. */
    func testRelayShowsFfmpegError() throws {
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let fake = d.appendingPathComponent("ffmpeg")
        try """
        #!/bin/sh
        echo "[info] Input #0 ..." >&2
        echo "[tcp @ 0x600001] [error] Connection to tcp://192.0.2.1:5004 failed: Connection refused" >&2
        echo "[in#0 @ 0x60000] [fatal] Error opening input: Connection refused" >&2
        exit 1
        """.write(to: fake, atomically: true, encoding: .utf8)
        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: fake.path)
        let ffLog = d.appendingPathComponent("ffmpeg.log").path
        let appLog = Ac4Log(path: d.appendingPathComponent("ac4.log").path)
        let relay = Ac4Relay(ffmpegPath: fake.path, logPath: ffLog, log: appLog)
        defer { relay.shutdown() }

        for round in 1...2 {                                   // deux lancements : le journal s'allonge
            let u = try XCTUnwrap(relay.url(for: "http://192.0.2.1:5004/auto/v7", name: "KXYZ 7.1"))
            XCTAssertNil(relay.lastError, "effacée à chaque nouveau relais")
            let (st, body) = get(u)
            XCTAssertEqual(st, "HTTP/1.0 200 OK")
            XCTAssertEqual(body.count, 0)
            XCTAssertTrue(waitFor { relay.lastError != nil }, "cause attendue")
            XCTAssertEqual(relay.lastError, "AC-4 sound: ffmpeg stopped — Connection to tcp://192.0.2.1:5004 failed: Connection refused (code 1)")
            XCTAssertEqual(relay.lastExitCode, 1)
            let ff = try String(contentsOfFile: ffLog, encoding: .utf8)
            XCTAssertEqual(ff.components(separatedBy: "\n=== ").count - 1, round, ff)   // un en-tête par lancement, en ajout
            XCTAssertTrue(ff.contains("HomeRun Player"), ff)
            XCTAssertTrue(ff.contains("-loglevel level+verbose"), ff)
        }
        let a = appLog.tail()
        for s in ["relais pour « KXYZ 7.1 » (http://192.0.2.1:5004/auto/v7) : génération",
                  "connexion de VLC : « GET /ac4/", "ffmpeg lancé, pid ", "relais terminé : fin de la sortie de ffmpeg",
                  "code de sortie 1", "erreur affichée : AC-4 sound: ffmpeg stopped"] {
            XCTAssertTrue(a.contains(s), "« \(s) » absent du journal :\n\(a)")
        }
        // zapping : plus de cause affichée, ancienne adresse refusée (et notée)
        relay.stopRelay()
        XCTAssertEqual(get("http://127.0.0.1:\(relay.port)/ac4/1").0, "HTTP/1.0 404 Not Found")
        XCTAssertTrue(waitFor { appLog.tail().contains("→ 404") })
    }

    /** ffmpeg absent ou non exécutable : 503 et « ffmpeg n'a pas pu démarrer (…) ». */
    func testRelayCannotStart() throws {
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let appLog = Ac4Log(path: d.appendingPathComponent("ac4.log").path)
        let relay = Ac4Relay(ffmpegPath: d.appendingPathComponent("absent/ffmpeg").path,
                             logPath: d.appendingPathComponent("ffmpeg.log").path, log: appLog)
        defer { relay.shutdown() }
        let u = try XCTUnwrap(relay.url(for: "http://192.0.2.1:5004/auto/v7"))
        XCTAssertEqual(get(u).0, "HTTP/1.0 503 Service Unavailable")
        let e = try XCTUnwrap(relay.lastError)
        XCTAssertTrue(e.hasPrefix("AC-4 sound: ffmpeg could not start ("), e)
        XCTAssertTrue(appLog.tail().contains("ÉCHEC du lancement de ffmpeg (Process.run)"), appLog.tail())
    }

    // MARK: vrai ffmpeg AC-4 (FFMPEG_AC4)

    private func realFfmpeg() throws -> String {
        guard let ff = ProcessInfo.processInfo.environment["FFMPEG_AC4"], FileManager.default.isExecutableFile(atPath: ff)
        else { throw XCTSkip("FFMPEG_AC4 non défini (la CI le fournit)") }
        return ff
    }

    /** Faux tuner : répond 200 avec `body`, puis ferme. */
    private func fakeTuner(_ body: Data) throws -> (NWListener, UInt16) {
        let l = try NWListener(using: .tcp, on: .any)
        let q = DispatchQueue(label: "fake-tuner-ac4")
        l.newConnectionHandler = { c in
            c.start(queue: q)
            c.receive(minimumIncompleteLength: 1, maximumLength: 4096) { _, _, _, _ in
                var r = Data("HTTP/1.1 200 OK\r\nContent-Type: video/mp2t\r\nConnection: close\r\n\r\n".utf8)
                r += body
                c.send(content: r, contentContext: .finalMessage, isComplete: true,
                       completion: .contentProcessed { _ in c.cancel() })
            }
        }
        let ready = expectation(description: "faux tuner prêt")
        ready.assertForOverFulfill = false
        l.stateUpdateHandler = { if case .ready = $0 { ready.fulfill() } }
        l.start(queue: q)
        wait(for: [ready], timeout: 5)
        return (l, l.port!.rawValue)
    }

    /** Échecs réels : tuner injoignable, flux invalide → l'erreur de ffmpeg arrive dans le message. */
    func testRealFfmpegErrors() throws {
        let ff = try realFfmpeg()
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let appLog = Ac4Log(path: d.appendingPathComponent("ac4.log").path)
        let ffLog = d.appendingPathComponent("ffmpeg.log").path
        let relay = Ac4Relay(ffmpegPath: ff, logPath: ffLog, log: appLog)
        defer { relay.shutdown() }

        // port 1 de 127.0.0.1 : connexion refusée
        let u1 = try XCTUnwrap(relay.url(for: "http://127.0.0.1:1/auto/v5.1"))
        XCTAssertEqual(get(u1).0, "HTTP/1.0 200 OK")
        XCTAssertTrue(waitFor(20) { relay.lastError != nil }, appLog.tail())
        let e1 = relay.lastError ?? ""
        print("message (tuner injoignable) : \(e1)")
        XCTAssertTrue(e1.contains("Connection refused"), e1 + "\n" + ((try? String(contentsOfFile: ffLog, encoding: .utf8)) ?? ""))

        // flux qui n'est pas du MPEG-TS
        let junk = Data((0..<400_000).map { UInt8(truncatingIfNeeded: $0 &* 2654435761 >> 13) })
        let (tuner, port) = try fakeTuner(junk)
        defer { tuner.cancel() }
        let u2 = try XCTUnwrap(relay.url(for: "http://127.0.0.1:\(port)/auto/v6.1"))
        XCTAssertEqual(get(u2).0, "HTTP/1.0 200 OK")
        XCTAssertTrue(waitFor(30) { relay.lastError != nil }, appLog.tail())
        let e2 = relay.lastError ?? ""
        print("message (flux invalide) : \(e2)")
        XCTAssertTrue(e2.contains("Invalid data found"), e2 + "\n" + ((try? String(contentsOfFile: ffLog, encoding: .utf8)) ?? ""))
        print("--- journal de l'appli ---\n\(appLog.tail())")
    }

    /**
     * De bout en bout : faux tuner → vrai ffmpeg AC-4 → relais → client HTTP (à la place de VLC).
     * Flux d'entrée fabriqué ici : MPEG-TS avec 10 s de son MPEG-1 Layer II (silence), que ffmpeg convertit en AC-3.
     */
    func testRealFfmpegEndToEnd() throws {
        let ff = try realFfmpeg()
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let appLog = Ac4Log(path: d.appendingPathComponent("ac4.log").path)
        let ffLog = d.appendingPathComponent("ffmpeg.log").path
        let relay = Ac4Relay(ffmpegPath: ff, logPath: ffLog, log: appLog)
        defer { relay.shutdown() }
        let (tuner, port) = try fakeTuner(Ac4ErrorTests.mp2TS(seconds: 10))
        defer { tuner.cancel() }
        let u = try XCTUnwrap(relay.url(for: "http://127.0.0.1:\(port)/auto/v9.1"))
        let (st, body) = get(u)
        let ffText = (try? String(contentsOfFile: ffLog, encoding: .utf8)) ?? ""
        XCTAssertEqual(st, "HTTP/1.0 200 OK")
        XCTAssertGreaterThan(body.count, 188 * 20, ffText)
        XCTAssertEqual(body.first, 0x47, ffText)
        XCTAssertEqual(body.count % 188, 0)
        XCTAssertTrue(stride(from: 0, to: body.count, by: 188).allSatisfy { body[$0] == 0x47 }, "paquets TS")
        XCTAssertTrue(ffText.contains("ac3"), ffText)                              // son converti en AC-3
        XCTAssertTrue(waitFor { appLog.tail().contains("relais terminé") })
        let a = appLog.tail()
        XCTAssertTrue(a.contains("premiers octets de ffmpeg après"), a)
        XCTAssertTrue(a.contains("code de sortie 0"), a)
        print("sortie de ffmpeg : \(body.count) octets\n--- journal de l'appli ---\n\(a)\n--- journal de ffmpeg (fin) ---\n\(ffText.suffix(3000))")
    }

    // MARK: flux de test MPEG-TS (son MPEG-1 Layer II, silence)

    private static func crc32mpeg(_ b: [UInt8]) -> UInt32 {
        var c: UInt32 = 0xffffffff
        for x in b {
            c ^= UInt32(x) << 24
            for _ in 0..<8 { c = c & 0x80000000 != 0 ? (c << 1) ^ 0x04c11db7 : c << 1 }
        }
        return c
    }

    /** Section PSI dans un paquet TS (PUSI, pointer_field 0, bourrage 0xff). */
    private static func psiPacket(pid: UInt16, section: [UInt8], cc: UInt8) -> [UInt8] {
        let crc = crc32mpeg(section)
        var p: [UInt8] = [0x47, 0x40 | UInt8(pid >> 8), UInt8(pid & 0xff), 0x10 | (cc & 0x0f), 0x00]
        p += section + [UInt8(crc >> 24), UInt8((crc >> 16) & 0xff), UInt8((crc >> 8) & 0xff), UInt8(crc & 0xff)]
        return p + [UInt8](repeating: 0xff, count: 188 - p.count)
    }

    static func mp2TS(seconds: Int) -> Data {
        let apid: UInt16 = 0x100, pmtPid: UInt16 = 0x1000
        // PAT : programme 1 → PMT
        let pat: [UInt8] = [0x00, 0xb0, 0x0d, 0x00, 0x01, 0xc1, 0x00, 0x00,
                            0x00, 0x01, 0xe0 | UInt8(pmtPid >> 8), UInt8(pmtPid & 0xff)]
        // PMT : PCR sur la piste son, une piste MPEG-1 audio (type 0x03)
        let pmt: [UInt8] = [0x02, 0xb0, 0x12, 0x00, 0x01, 0xc1, 0x00, 0x00,
                            0xe0 | UInt8(apid >> 8), UInt8(apid & 0xff), 0xf0, 0x00,
                            0x03, 0xe0 | UInt8(apid >> 8), UInt8(apid & 0xff), 0xf0, 0x00]
        // Trame MPEG-1 Layer II, 48 kHz, 192 kbit/s, mono : 576 octets ; allocation nulle = silence
        var frame: [UInt8] = [0xff, 0xfd, 0xa4, 0xc0]
        frame += [UInt8](repeating: 0, count: 576 - 4)
        var out = [UInt8]()
        var cc: UInt8 = 0
        let frames = seconds * 48000 / 1152
        for i in 0..<frames {
            if i % 20 == 0 {
                out += psiPacket(pid: 0, section: pat, cc: UInt8(i / 20))
                out += psiPacket(pid: pmtPid, section: pmt, cc: UInt8(i / 20))
            }
            let pts = UInt64(90_000 + i * 1152 * 90_000 / 48000)
            let ptsB: [UInt8] = [0x21 | UInt8((pts >> 29) & 0x0e), UInt8((pts >> 22) & 0xff), UInt8(((pts >> 14) & 0xfe) | 1),
                                 UInt8((pts >> 7) & 0xff), UInt8(((pts << 1) & 0xfe) | 1)]
            let pesLen = 3 + 5 + frame.count
            var pes: [UInt8] = [0, 0, 1, 0xc0, UInt8(pesLen >> 8), UInt8(pesLen & 0xff), 0x80, 0x80, 0x05] + ptsB
            pes += frame
            var first = true
            while !pes.isEmpty {
                var h: [UInt8] = [0x47, (first ? 0x40 : 0) | UInt8(apid >> 8), UInt8(apid & 0xff)]
                let room = 184
                if first && i % 10 == 0 {
                    // champ d'adaptation avec PCR (= PTS), puis la charge utile
                    let pcr = pts
                    let af: [UInt8] = [0x10, UInt8((pcr >> 25) & 0xff), UInt8((pcr >> 17) & 0xff), UInt8((pcr >> 9) & 0xff),
                                       UInt8((pcr >> 1) & 0xff), UInt8(((pcr & 1) << 7) | 0x7e), 0x00]
                    let n = min(pes.count, room - 1 - af.count)
                    let stuff = room - 1 - af.count - n
                    h.append(0x30 | cc)
                    h.append(UInt8(af.count + stuff))
                    h += af + [UInt8](repeating: 0xff, count: stuff)
                    h += pes.prefix(n)
                    pes.removeFirst(n)
                } else if pes.count >= room {
                    h.append(0x10 | cc)
                    h += pes.prefix(room)
                    pes.removeFirst(room)
                } else {
                    // dernier morceau : bourrage dans le champ d'adaptation
                    let n = pes.count
                    let afLen = room - 1 - n
                    h.append(0x30 | cc)
                    h.append(UInt8(afLen))
                    if afLen > 0 { h += [0x00] + [UInt8](repeating: 0xff, count: afLen - 1) }
                    h += pes
                    pes.removeAll()
                }
                cc = (cc + 1) & 0x0f
                first = false
                out += h
            }
        }
        return Data(out)
    }
}
