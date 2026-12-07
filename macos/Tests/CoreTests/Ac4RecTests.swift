import XCTest
@testable import HomeRunCore

/** Enregistrement d'une chaîne AC-4 : la sortie de ffmpeg (faux ffmpeg ici) est ajoutée au fichier. */
final class Ac4RecTests: XCTestCase {
    private func tempDir() throws -> URL {
        let d = FileManager.default.temporaryDirectory.appendingPathComponent("ac4rec-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: d, withIntermediateDirectories: true)
        return d
    }

    private func waitFor(_ s: Double = 10, _ cond: () -> Bool) -> Bool {
        let end = Date().addingTimeInterval(s)
        while Date() < end { if cond() { return true }; Thread.sleep(forTimeInterval: 0.05) }
        return cond()
    }

    private func fake(_ d: URL, _ body: String) throws -> String {
        let f = d.appendingPathComponent("ffmpeg")
        try ("#!/bin/sh\n" + body + "\n").write(to: f, atomically: true, encoding: .utf8)
        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: f.path)
        return f.path
    }

    /** Sortie copiée à la suite du fichier, arguments du relais (son en AC-3), arrêt demandé sans erreur. */
    func testRecordsOutputThenCancel() throws {
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let args = d.appendingPathComponent("args.txt").path
        // 3 blocs de 1000 « G » puis attend (comme un flux en direct)
        let ff = try fake(d, """
        echo "$@" > '\(args)'
        for i in 1 2 3; do head -c 1000 /dev/zero | tr '\\0' 'G'; done
        exec sleep 30
        """)
        let file = d.appendingPathComponent("rec.ts")
        try Data("AB".utf8).write(to: file)                          // connexion précédente : on ajoute
        let t = Ac4RecTask(ffmpegPath: ff, logPath: d.appendingPathComponent("ffmpeg.log").path)
        t.start(src: "http://192.0.2.1:5004/auto/v7", file: file)
        XCTAssertTrue(waitFor { t.bytes == 3000 }, "octets : \(t.bytes)")
        XCTAssertTrue(t.running)
        let a = try String(contentsOfFile: args, encoding: .utf8)
        XCTAssertTrue(a.contains("-i http://192.0.2.1:5004/auto/v7"), a)
        XCTAssertTrue(a.contains("-c:v copy -c:a ac3"), a)
        t.cancel()
        XCTAssertTrue(waitFor { !t.running }, "ffmpeg arrêté")
        XCTAssertNil(t.error, "arrêt demandé : pas d'erreur")
        let got = try Data(contentsOf: file)
        XCTAssertEqual(got, Data("AB".utf8) + Data(repeating: UInt8(ascii: "G"), count: 3000))
        let log = try String(contentsOfFile: d.appendingPathComponent("ffmpeg.log").path, encoding: .utf8)
        XCTAssertTrue(log.contains("(enregistrement)"), log)
    }

    /** ffmpeg qui s'arrête tout seul : tâche finie avec la cause (le Recorder relance). */
    func testFfmpegStops() throws {
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let ff = try fake(d, "printf 'xyz'; exit 3")
        let file = d.appendingPathComponent("rec.ts")
        let t = Ac4RecTask(ffmpegPath: ff, logPath: d.appendingPathComponent("ffmpeg.log").path)
        t.start(src: "http://192.0.2.1:5004/auto/v7", file: file)
        XCTAssertTrue(waitFor { !t.running && t.error != nil }, "fin attendue")
        XCTAssertEqual(t.bytes, 3)
        XCTAssertEqual(t.error, String(format: Ac4Relay.stoppedFormat, "code 3"))
        XCTAssertEqual(try Data(contentsOf: file), Data("xyz".utf8))
    }

    /** ffmpeg absent : pas de lancement, cause donnée. */
    func testCannotStart() throws {
        let d = try tempDir()
        defer { try? FileManager.default.removeItem(at: d) }
        let t = Ac4RecTask(ffmpegPath: d.appendingPathComponent("absent/ffmpeg").path,
                           logPath: d.appendingPathComponent("ffmpeg.log").path)
        t.start(src: "http://192.0.2.1:5004/auto/v7", file: d.appendingPathComponent("rec.ts"))
        XCTAssertFalse(t.running)
        XCTAssertNotNil(t.error)
    }
}
