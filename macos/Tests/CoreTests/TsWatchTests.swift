import XCTest
@testable import HomeRunCore

final class TsWatchTests: XCTestCase {
    private func pes(_ pid: Int, _ id: UInt8, _ ms: Int) -> [UInt8] {
        let t: Int = (ms * 90) & 0x1_ffff_ffff
        var p = [UInt8](repeating: 0xff, count: 188)
        var h: [UInt8] = [0x47, UInt8(0x40 | (pid >> 8)), UInt8(pid & 255), 0x10, 0, 0, 1, id, 0, 0, 0x84, 0x80, 5]
        h.append(UInt8(0x21 | (((t >> 30) & 7) << 1)))
        h.append(UInt8((t >> 22) & 255))
        h.append(UInt8((((t >> 15) & 127) << 1) | 1))
        h.append(UInt8((t >> 7) & 255))
        h.append(UInt8(((t & 127) << 1) | 1))
        p.replaceSubrange(0..<h.count, with: h)
        return p
    }
    private func run(_ w: TsWatch, _ b: [UInt8], step: Int = 1000, waited: Int64 = 0) -> Bool {
        var ev = false
        b.withUnsafeBufferPointer { p in
            var i = 0
            while i < p.count {
                let n = min(step, p.count - i)
                ev = w.feed(UnsafeBufferPointer(rebasing: p[i..<i + n]), now: 0, waited: waited) || ev
                i += n
            }
        }
        return ev
    }

    func testCleanAcrossWrap() {
        var l = [String]()
        let w = TsWatch { l.append($0) }
        let t0 = (1 << 33) / 90 - 500
        var b = [UInt8]()
        for k in 0..<100 {
            b.append(contentsOf: pes(0x31, 0xe0, t0 + k * 32 + 900))
            b.append(contentsOf: pes(0x34, 0xbd, t0 + k * 32))
        }
        XCTAssertFalse(run(w, b))
        XCTAssertEqual(l, [])
        XCTAssertTrue(w.summary(now: 3200).hasPrefix("son sans coupure"))
    }

    func testHoles() {
        var l = [String]()
        let w = TsWatch { l.append($0) }
        var b = [UInt8]()
        for k in 0..<50 where k < 20 || k > 29 { b.append(contentsOf: pes(0x34, 0xbd, k * 32)) }
        XCTAssertTrue(run(w, b))
        XCTAssertEqual(w.holeMs, 320)
        XCTAssertEqual(l.count, 1)
        // plusieurs trames par paquet : pas de fausse coupure
        let w2 = TsWatch { l.append($0) }
        b.removeAll()
        for k in 0..<60 where k != 40 { b.append(contentsOf: pes(0x34, 0xc0, k * 371)) }
        _ = run(w2, b)
        XCTAssertEqual(w2.holes, 1)
    }

    func testSoundGoneAndWait() {
        var l = [String]()
        let w = TsWatch { l.append($0) }
        var b = pes(0x34, 0xbd, 0)
        for k in 0..<200 { b.append(contentsOf: pes(0x31, 0xe0, k * 33)) }
        _ = run(w, b)
        XCTAssertEqual(l.filter { $0.contains("SON ABSENT") }.count, 1)
        XCTAssertTrue(run(w, pes(0x31, 0xe0, 6700), waited: 1500))
        XCTAssertEqual(w.waits, 1)
    }

    func testCauses() {
        let o: [[String: Any]] = [["Resource": "tuner0", "VctNumber": "105.1", "SignalStrengthPercent": 88, "SignalQualityPercent": 55, "SymbolQualityPercent": 100],
                                  ["Resource": "tuner1", "VctNumber": "5.1"], ["Resource": "tuner2"]]
        XCTAssertEqual(Ac4.tunerText(o, "105.1"), "tuner0 (105.1) : signal 88 %, qualité 55 %, symboles 100 %")
        XCTAssertEqual(Ac4.tunerText([["Resource": "tuner2"]], "1"), "")
        let e = Ac4.ffErrors("[info] ok\n[ac4 @ 0x1] [error] bad\r\n[in#0] [warning] corrupt input packet\n")
        XCTAssertEqual(e, ["[ac4 @ 0x1] [error] bad", "[in#0] [warning] corrupt input packet"])
        XCTAssertEqual(Ac4.tunerAddress("http://10.0.0.2:5004/auto/v105.1")?.0, "http://10.0.0.2/status.json")
        XCTAssertEqual(Ac4.tunerAddress("http://10.0.0.2:5004/auto/v105.1")?.1, "105.1")
        XCTAssertNil(Ac4.tunerAddress("http://iptv/live/video.ts"))
    }

    func testLogos() {
        var g = GuideData()
        g.merge([["GuideNumber": "1", "GuideName": "A", "ImageURL": "https://x/a.png", "Guide": [[String: Any]]()]])
        XCTAssertEqual(g.channels["1"]?.logo, "https://x/a.png")
    }
}
