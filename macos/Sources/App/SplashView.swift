import Cocoa

/**
 * Animation de lancement (2 s) au-dessus de toute la fenêtre principale, puis fondu.
 *
 * Même déroulé que sous Windows, Linux et Android (temps en secondes) :
 *   0    – 0,45 : le téléviseur apparaît en rebondissant (échelle 0,7 → 1) ;
 *   0,15 – 0,65 : les antennes oscillent (−12° → +6° → 0°) ;
 *   0,3  – 0,65 : l'écran s'allume comme un vieux téléviseur (point blanc → ligne → écran bleu) ;
 *   0,6  – 0,9  : le triangle « lecture » glisse en place ;
 *   0,8  – 1,05 : le point rouge d'enregistrement apparaît ;
 *   0,85 / 1,0  : le nom puis la version montent en fondu ;
 *   1,5  – 2    : tout disparaît en fondu et laisse voir l'appli.
 * Un clic la ferme.  Coordonnées de l'icône : 0..108, comme ic_launcher.
 */
final class SplashView: NSView {
    private var t0 = CACurrentMediaTime()
    private var timer: Timer?

    override var isFlipped: Bool { true }
    override var acceptsFirstResponder: Bool { false }

    /** Pose l'animation sur toute la zone de la fenêtre. */
    static func show(in cv: NSView) {
        let s = SplashView(frame: cv.bounds)
        s.autoresizingMask = [.width, .height]
        s.wantsLayer = true
        cv.addSubview(s, positioned: .above, relativeTo: nil)
        s.start()
    }

    private func start() {
        t0 = CACurrentMediaTime()
        let tm = Timer(timeInterval: 1.0 / 60, repeats: true) { [weak self] _ in self?.tick() }
        RunLoop.main.add(tm, forMode: .common)
        timer = tm
    }

    private func tick() {
        let t = CACurrentMediaTime() - t0
        if t >= 2 { finish(); return }
        alphaValue = t < 1.5 ? 1 : CGFloat(1 - (t - 1.5) / 0.5)
        needsDisplay = true
    }

    private func finish() {
        timer?.invalidate()
        timer = nil
        removeFromSuperview()
    }

    override func mouseDown(with event: NSEvent) { finish() }
    override func rightMouseDown(with event: NSEvent) { finish() }

    // MARK: dessin

    private static func clamp(_ x: Double) -> Double { min(max(x, 0), 1) }
    private static func seg(_ t: Double, _ a: Double, _ d: Double) -> Double { clamp((t - a) / d) }
    private static func out(_ x: Double) -> Double { let y = 1 - x; return 1 - y * y * y }
    private static func back(_ x: Double) -> Double {
        let c1 = 1.70158 * 1.3, c3 = c1 + 1, y = x - 1
        return 1 + c3 * y * y * y + c1 * y * y
    }
    private static func rgb(_ c: UInt32, _ a: Double = 1) -> CGColor {
        CGColor(red: CGFloat((c >> 16) & 255) / 255, green: CGFloat((c >> 8) & 255) / 255,
                blue: CGFloat(c & 255) / 255, alpha: CGFloat(a))
    }

    override func draw(_ dirtyRect: NSRect) {
        guard let cg = NSGraphicsContext.current?.cgContext else { return }
        let t = CACurrentMediaTime() - t0
        cg.setFillColor(Self.rgb(0x14181C))
        cg.fill(bounds)
        let B: CGFloat = 150, th: CGFloat = 24, vh: CGFloat = 13
        let total = B + 10 + th * 4 / 3 + 2 + vh * 4 / 3
        let ix = (bounds.width - B) / 2, iy = (bounds.height - total) / 2
        cg.saveGState()
        cg.translateBy(x: ix, y: iy)
        cg.scaleBy(x: B / 108, y: B / 108)
        drawIcon(cg, t)
        cg.restoreGState()
        let y = iy + B + 10
        drawText("HomeRun Player", size: th, bold: true, color: 0xFFFFFF, p: Self.seg(t, 0.85, 0.35), y: y)
        drawText("v" + Prefs.appVersion, size: vh, bold: false, color: 0x8A96A3, p: Self.seg(t, 1.0, 0.35), y: y + th * 4 / 3 + 2)
    }

    private func drawIcon(_ cg: CGContext, _ t: Double) {
        let p = Self.seg(t, 0, 0.45), k = CGFloat(0.7 + 0.3 * Self.back(p)), op = Self.out(p)
        cg.translateBy(x: 54, y: 54); cg.scaleBy(x: k, y: k); cg.translateBy(x: -54, y: -54)
        cg.setAlpha(CGFloat(op))
        cg.beginTransparencyLayer(auxiliaryInfo: nil)

        cg.setFillColor(Self.rgb(0x1E88E5))
        cg.addPath(CGPath(roundedRect: CGRect(x: 14, y: 14, width: 80, height: 80), cornerWidth: 18, cornerHeight: 18, transform: nil))
        cg.fillPath()

        // antennes
        var e = Self.out(Self.seg(t, 0.15, 0.5))
        let rot: Double, ao: Double
        if e < 0.6 { rot = -12 + 18 * e / 0.6; ao = e / 0.6 } else { rot = 6 - 6 * (e - 0.6) / 0.4; ao = 1 }
        if ao > 0 {
            cg.saveGState()
            cg.translateBy(x: 54, y: 38); cg.rotate(by: CGFloat(rot * .pi / 180)); cg.translateBy(x: -54, y: -38)
            cg.setStrokeColor(Self.rgb(0xFFFFFF, ao))
            cg.setFillColor(Self.rgb(0xFFFFFF, ao))
            cg.setLineWidth(3)
            cg.setLineCap(.round)
            cg.move(to: CGPoint(x: 46, y: 36)); cg.addLine(to: CGPoint(x: 38, y: 26))
            cg.move(to: CGPoint(x: 62, y: 36)); cg.addLine(to: CGPoint(x: 70, y: 26))
            cg.strokePath()
            cg.fillEllipse(in: CGRect(x: 35, y: 23, width: 6, height: 6))
            cg.fillEllipse(in: CGRect(x: 67, y: 23, width: 6, height: 6))
            cg.restoreGState()
        }

        // cadre blanc
        cg.setFillColor(Self.rgb(0xFFFFFF))
        cg.addPath(CGPath(roundedRect: CGRect(x: 26, y: 38, width: 56, height: 36), cornerWidth: 4, cornerHeight: 4, transform: nil))
        cg.fillPath()

        // écran qui s'allume : point blanc → ligne → écran bleu
        e = Self.out(Self.seg(t, 0.3, 0.35))
        let sx, sy, mix: Double
        if e < 0.5 { sx = 0.05 + 0.95 * e / 0.5; sy = 0.02 + 0.02 * e / 0.5; mix = 0 }
        else { sx = 1; sy = 0.04 + 0.96 * (e - 0.5) / 0.5; mix = (e - 0.5) / 0.5 }
        cg.saveGState()
        cg.translateBy(x: 54, y: 55); cg.scaleBy(x: CGFloat(sx), y: CGFloat(sy)); cg.translateBy(x: -54, y: -55)
        cg.setFillColor(CGColor(red: CGFloat(1 + (0x1E / 255.0 - 1) * mix), green: CGFloat(1 + (0x88 / 255.0 - 1) * mix),
                                blue: CGFloat(1 + (0xE5 / 255.0 - 1) * mix), alpha: 1))
        cg.fill(CGRect(x: 33, y: 42, width: 42, height: 26))
        cg.restoreGState()

        // triangle « lecture »
        e = Self.out(Self.seg(t, 0.6, 0.3))
        if e > 0 {
            let dx = CGFloat(-8 * (1 - e))
            cg.setFillColor(Self.rgb(0x64B5F6, e))
            cg.move(to: CGPoint(x: 48 + dx, y: 47))
            cg.addLine(to: CGPoint(x: 62 + dx, y: 55))
            cg.addLine(to: CGPoint(x: 48 + dx, y: 63))
            cg.closePath()
            cg.fillPath()
        }

        // point rouge
        e = Self.out(Self.seg(t, 0.8, 0.25))
        if e > 0 {
            let s = e < 0.7 ? 1.5 * e / 0.7 : 1.5 - 0.5 * (e - 0.7) / 0.3, o = e < 0.7 ? e / 0.7 : 1
            let r = CGFloat(2.6 * s)
            cg.setFillColor(Self.rgb(0xE53935, o))
            cg.fillEllipse(in: CGRect(x: 72 - r, y: 46 - r, width: 2 * r, height: 2 * r))
        }
        cg.endTransparencyLayer()
    }

    private func drawText(_ s: String, size: CGFloat, bold: Bool, color: UInt32, p: Double, y: CGFloat) {
        let e = Self.out(p)
        guard e > 0 else { return }
        let c = NSColor(cgColor: Self.rgb(color, e)) ?? .white
        let a: [NSAttributedString.Key: Any] = [
            .font: NSFont.systemFont(ofSize: size, weight: bold ? .semibold : .regular),
            .foregroundColor: c,
        ]
        let str = NSAttributedString(string: s, attributes: a)
        let w = str.size().width
        str.draw(at: NSPoint(x: (bounds.width - w) / 2, y: y + CGFloat(8 * (1 - e))))
    }
}
