import AppKit
import CommonCrypto

/**
 * Logos des chaînes du guide (ImageURL de SiliconDust, <icon> d'un guide XMLTV) : demandés quand leur ligne est
 * affichée (4 à la fois ; la grille redessinée demande les suivants), gardés 30 jours dans le cache de l'appli.
 * Les miniatures des émissions (`mini`) suivent le même chemin, gardées 3 jours.
 *                                                                              (↔ src/logos.h)
 */
@MainActor
final class Logos {
    static let shared = Logos()
    static let box = NSSize(width: 56, height: 34)
    static let miniBox = NSSize(width: 60, height: 34)
    private var images: [String: NSImage] = [:]
    private var tried = Set<String>()                  // en cours, ou illisible : plus redemandé
    private var busy = 0
    private var purged = false
    private let cache = FileManager.default.urls(for: .cachesDirectory, in: .userDomainMask).first?
        .appendingPathComponent("fr.popov.homerun", isDirectory: true)

    /** Logo prêt, sinon nil : il est demandé, et `ready` est appelée quand il arrive. */
    func get(_ url: String, mini: Bool = false, ready: @escaping @MainActor () -> Void) -> NSImage? {
        let key = (mini ? "m:" : "l:") + url
        if let i = images[key] { return i }
        guard busy < 4, !tried.contains(key), url.hasPrefix("https://") || url.hasPrefix("http://") else { return nil }
        tried.insert(key)
        busy += 1
        let d = cache?.appendingPathComponent(mini ? "miniatures" : "logos", isDirectory: true)
        let keep: TimeInterval = (mini ? 3 : 30) * 86400, clean = mini && !purged
        if mini { purged = true }
        let box = mini ? Logos.miniBox : Logos.box
        Task {
            if clean { await Logos.purge(d, keep) }
            let cg = await Logos.load(url, d, keep)
            self.busy -= 1
            if let c = cg {
                let k = min(1, min(box.width / CGFloat(c.width), box.height / CGFloat(c.height)))
                if self.images.count > 400 {           // l'appli reste ouverte des jours : on repart de zéro
                    self.images.removeAll()
                    self.tried.removeAll()
                }
                self.images[key] = NSImage(cgImage: c, size: NSSize(width: CGFloat(c.width) * k, height: CGFloat(c.height) * k))
            }
            ready()
        }
        return nil
    }

    /** Miniatures périmées : effacées, une fois par lancement (il en passe des centaines par jour). */
    nonisolated private static func purge(_ dir: URL?, _ keep: TimeInterval) async {
        guard let dir = dir, let l = try? FileManager.default.contentsOfDirectory(at: dir, includingPropertiesForKeys: [.contentModificationDateKey]) else { return }
        for f in l {
            if let t = (try? f.resourceValues(forKeys: [.contentModificationDateKey]))?.contentModificationDate,
               Date().timeIntervalSince(t) >= keep { try? FileManager.default.removeItem(at: f) }
        }
    }

    nonisolated private static func load(_ url: String, _ dir: URL?, _ keep: TimeInterval) async -> CGImage? {
        var h = [UInt8](repeating: 0, count: Int(CC_SHA256_DIGEST_LENGTH))
        let u = Array(url.utf8)
        CC_SHA256(u, CC_LONG(u.count), &h)
        let f = dir?.appendingPathComponent(h.prefix(16).map { String(format: "%02x", $0) }.joined())
        let old = f.flatMap { try? Data(contentsOf: $0) }
        let at = f.flatMap { (try? FileManager.default.attributesOfItem(atPath: $0.path))?[.modificationDate] as? Date }
        if let o = old, let a = at, Date().timeIntervalSince(a) < keep, let c = decode(o) { return c }
        if let d = try? await Net.request(url), d.count <= 1 << 20, let c = decode(d) {
            if let dir = dir, let f = f {
                try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
                try? d.write(to: f, options: .atomic)
            }
            return c
        }
        return old.flatMap(decode)                     // hors ligne : l'ancien
    }

    /** Image sans ses marges transparentes, souvent très larges. */
    nonisolated private static func decode(_ d: Data) -> CGImage? {
        guard let s = CGImageSourceCreateWithData(d as CFData, nil), let i = CGImageSourceCreateImageAtIndex(s, 0, nil),
              i.width > 0, i.height > 0, i.width <= 4096, i.height <= 4096 else { return nil }
        let w = i.width, h = i.height
        var px = [UInt8](repeating: 0, count: w * h)
        let ok = px.withUnsafeMutableBytes { b -> Bool in
            guard let c = CGContext(data: b.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w,
                                    space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.alphaOnly.rawValue) else { return false }
            c.draw(i, in: CGRect(x: 0, y: 0, width: w, height: h))
            return true
        }
        if !ok { return i }
        var x0 = w, x1 = -1, y0 = h, y1 = -1
        for y in 0..<h { for x in 0..<w where px[y * w + x] > 16 {
            x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y)
        } }
        return x1 < 0 ? nil : i.cropping(to: CGRect(x: x0, y: y0, width: x1 - x0 + 1, height: y1 - y0 + 1))
    }
}
