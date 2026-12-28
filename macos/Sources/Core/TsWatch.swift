import Foundation

/**
 * Surveille un flux MPEG-TS relayé et note chaque coupure du son avec ce qui l'explique : trou dans les
 * horodatages du son, son absent alors que l'image continue, attente sans aucune donnée.  Ne change rien au flux.
 *                                                                              (↔ src/tswatch.h)
 */
public final class TsWatch {
    private let log: (String) -> Void
    private var carry = [UInt8]()
    private var aPid = -1
    private var aPts: Int64?
    private var away = false
    private var gaps = [Int64]()          // derniers écarts entre paquets de son (ms)
    private var lines = 0, hidden = 0

    /** Depuis le début. */
    public private(set) var holes = 0, waits = 0
    public private(set) var holeMs: Int64 = 0

    // période du bilan
    private var pT: Int64?
    private var pMedia: Int64 = 0, pHoleMs: Int64 = 0
    private var pHoles = 0, pWaits = 0

    private static let waitMs: Int64 = 700      // sans aucune donnée
    private static let more: Int64 = 28         // ms de plus que l'écart habituel entre deux paquets de son
    private static let maxLines = 12            // par période

    public init(log: @escaping (String) -> Void) { self.log = log }

    /** Analyse n octets ; waited = attente (ms) avant leur arrivée.  true si quelque chose d'anormal a été noté. */
    public func feed(_ d: UnsafeBufferPointer<UInt8>, now: Int64, waited: Int64) -> Bool {
        let h0 = holes
        var ev = false
        if pT == nil { pT = now }
        else if waited >= TsWatch.waitMs { waits += 1; ev = true; say("aucune donnée reçue pendant \(waited) ms") }
        var i = 0
        let n = d.count
        if !carry.isEmpty {
            let k = min(188 - carry.count, n)
            carry.append(contentsOf: d[0..<k])
            i = k
            if carry.count < 188 { return ev }
            carry.withUnsafeBufferPointer { packet($0, 0) }
            carry.removeAll(keepingCapacity: true)
        }
        while i < n {
            if d[i] != 0x47 { i += 1; continue }
            if n - i < 188 { carry.append(contentsOf: d[i..<n]); break }
            packet(d, i)
            i += 188
        }
        return ev || holes > h0
    }

    private func say(_ s: String) {
        if lines < TsWatch.maxLines { lines += 1; log("  ! " + s) } else { hidden += 1 }
    }

    private func packet(_ b: UnsafeBufferPointer<UInt8>, _ o: Int) {
        let pid = Int(b[o + 1] & 0x1f) << 8 | Int(b[o + 2])
        let afc = (b[o + 3] >> 4) & 3
        if pid == 0x1fff || b[o + 1] & 0x40 == 0 || afc & 1 == 0 { return }
        let p = o + 4 + (afc == 3 ? Int(b[o + 4]) + 1 : 0)
        if p + 14 > o + 188 || b[p] != 0 || b[p + 1] != 0 || b[p + 2] != 1 { return }
        let id = b[p + 3]
        let video = (0xe0...0xef).contains(id)
        if !video && id != 0xbd && !(0xc0...0xdf).contains(id) { return }
        if b[p + 7] & 0x80 == 0 { return }
        var pts = Int64((b[p + 9] >> 1) & 7) << 30
        pts |= Int64(b[p + 10]) << 22
        pts |= Int64(b[p + 11] >> 1) << 15
        pts |= Int64(b[p + 12]) << 7
        pts |= Int64(b[p + 13] >> 1)
        if video {
            if let a = aPts, !away {
                let d = TsWatch.diff(pts, a)
                if d >= 3 * 90_000 && d <= 60 * 90_000 { away = true; say("SON ABSENT du flux alors que l'image continue") }
            }
            return
        }
        if aPid < 0 { aPid = pid }
        if pid != aPid { return }
        if let a = aPts {
            let d = TsWatch.diff(pts, a)
            if d < -45_000 || d > 60 * 90_000 { say("saut de l'horloge du flux : \(d / 90) ms") }
            else {
                pMedia += d / 90
                let u = usual()
                gaps.append(d / 90)
                if gaps.count > 9 { gaps.removeFirst() }
                if u > 0 && d > (u + TsWatch.more) * 90 {
                    let ms = d / 90 - u
                    holes += 1
                    holeMs += ms
                    say("COUPURE DU SON : \(ms) ms manquantes dans le flux")
                }
            }
        }
        aPts = pts
        away = false
    }

    /** Écart habituel entre deux paquets de son (médiane des derniers, 32 ms au moins) ; 0 = pas encore connu. */
    private func usual() -> Int64 { gaps.count < 4 ? 0 : max(32, gaps.sorted()[gaps.count / 2]) }

    private static func diff(_ a: Int64, _ b: Int64) -> Int64 {
        let m: Int64 = (1 << 33) - 1
        let d = (a - b) & m
        return d > m / 2 ? d - m - 1 : d
    }

    /** Bilan depuis le précédent (toutes les 30 s environ). */
    public func summary(now: Int64) -> String {
        var s = [String]()
        s.append(holes == pHoles ? "son sans coupure" : "\(holes - pHoles) coupure(s) du son, \(holeMs - pHoleMs) ms")
        s.append(String(format: "%.1f s de son en %.1f s", Double(pMedia) / 1000, Double(now - (pT ?? now)) / 1000))
        if waits > pWaits { s.append("\(waits - pWaits) attente(s) sans donnée") }
        if hidden > 0 { s.append("\(hidden) autre(s) incident(s) non détaillé(s)") }
        pT = now; pMedia = 0; pHoles = holes; pHoleMs = holeMs; pWaits = waits; lines = 0; hidden = 0
        return s.joined(separator: " ; ")
    }
}
