import AppKit

private let loginWindow = "com.apple.loginwindow"
private func fourCC(_ s: String) -> OSType { s.utf8.reduce(0) { $0 << 8 | OSType($1) } }

/**
 * Arrêt auto : à l'heure choisie, éteint le Mac, le met en veille ou ferme l'appli.   (↔ src/sleep.h)
 *
 * Réglé pour la séance (clic droit sur l'image, bouton ☾) : 15 à 90 minutes, ou la fin de l'émission.  Seule l'action
 * est mémorisée ; la minuterie est toujours désactivée au lancement.  Une minute avant, un message sur l'image propose
 * d'annuler (Échap) ou d'ajouter 15 minutes (Entrée).  Enregistrements en cours ou programmés : l'image et le son
 * s'arrêtent, et l'action attend qu'ils soient finis.  L'extinction est celle du menu Pomme, jamais forcée ; macOS
 * demande une fois l'autorisation (Automatisation), dès le réglage de la minuterie et non à l'heure dite.
 */
@MainActor
final class SleepTimer: NSObject {
    private weak var wc: MainWindowController?
    private(set) var end = 0                      // heure de l'arrêt (0 : désactivé)
    private var last = 0
    private var sel = 0                           // rang dans le menu (-1 : prolongé)
    private(set) var waiting = false              // image arrêtée, attend la fin des enregistrements
    private var idle = 0
    private var timer: Timer?

    let box = NSStackView()
    private let label = UI.label("", size: 15)

    private static let minutes = [15, 30, 45, 60, 90]
    private static let warn = 60

    init(_ w: MainWindowController) {
        wc = w
        super.init()
        label.textColor = .white
        label.alignment = .center
        let more = UI.button(L("sleep_btn_more"), self, #selector(moreClicked))
        let cancel = UI.button(L("sleep_btn_cancel"), self, #selector(cancelClicked))
        let row = NSStackView(views: [more, cancel])
        row.spacing = 10
        box.orientation = .vertical
        box.spacing = 10
        box.edgeInsets = NSEdgeInsets(top: 14, left: 18, bottom: 14, right: 18)
        box.addArrangedSubview(label)
        box.addArrangedSubview(row)
        box.wantsLayer = true
        box.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.8).cgColor
        box.layer?.cornerRadius = 10
        box.translatesAutoresizingMaskIntoConstraints = false
        box.isHidden = true
    }

    private var busy: Bool { !Recorder.shared.active.isEmpty || !Recorder.shared.schedules.isEmpty }

    // MARK: réglage

    private func off() {
        timer?.invalidate()
        timer = nil
        end = 0
        sel = 0
        waiting = false
        box.isHidden = true
        wc?.updateSleepButton()
    }

    func cancel() {
        guard end > 0 else { return }
        off()
        wc?.showOSD(L("sleep_cancelled"))
    }

    private func set(_ t: Int, _ s: Int) {
        end = t
        sel = s
        waiting = false
        last = nowEpoch()
        box.isHidden = true
        if timer == nil {
            let tm = Timer(timeInterval: 1, target: self, selector: #selector(tick), userInfo: nil, repeats: true)
            RunLoop.main.add(tm, forMode: .common)
            timer = tm
        }
        wc?.showOSD(L(busy ? "sleep_at_rec" : "sleep_at", hm(t)))
        wc?.updateSleepButton()
        askPermission()
    }

    private func more() { set(max(end, nowEpoch()) + 15 * 60, -1) }
    @objc private func moreClicked() { more() }
    @objc private func cancelClicked() { cancel() }

    /** Entrée (ok) ou Échap pendant le message ; true si la touche est prise. */
    func key(ok: Bool) -> Bool {
        if box.isHidden { return false }
        if ok { more() } else { cancel() }
        return true
    }

    func menu() -> NSMenu {
        let m = NSMenu()
        m.autoenablesItems = false
        m.addItem(ClosureMenuItem(L("sleep_none"), checked: end == 0) { [weak self] in self?.cancel() })
        for (i, n) in SleepTimer.minutes.enumerated() {
            m.addItem(ClosureMenuItem(L("sleep_in", n), checked: end > 0 && sel == i + 1) { [weak self] in
                self?.set(nowEpoch() + n * 60, i + 1)
            })
        }
        let stop = wc?.programEnd()
        m.addItem(ClosureMenuItem(L("sleep_prog") + (stop.map { "  (" + hm($0) + ")" } ?? ""), checked: end > 0 && sel == 6, enabled: stop != nil) { [weak self] in
            if let t = self?.wc?.programEnd() { self?.set(t, 6) }
        })
        m.addItem(.separator())
        for (i, k) in ["sleep_act_off", "sleep_act_suspend", "sleep_act_close"].enumerated() {
            m.addItem(ClosureMenuItem(L(k), checked: Prefs.sleepAct == i) { [weak self] in
                Prefs.sleepAct = i
                if let s = self, s.end > 0 { s.askPermission() }
            })
        }
        return m
    }

    /** Titre du sous-menu : l'heure prévue quand la minuterie tourne. */
    var menuTitle: String { L("sleep_title") + (end > 0 ? "  (" + hm(end) + ")" : "") }

    func buttonTitle(compact: Bool) -> String {
        if waiting { return "☾ ●" }
        if end > 0 {
            let n = (max(0, end - nowEpoch()) + 59) / 60
            return compact ? "☾ \(n)" : "☾ \(n) min"
        }
        return compact ? "☾" : "☾ " + L("sleep_title")
    }

    // MARK: déroulement

    @objc private func tick() {
        let now = nowEpoch(), gap = now - last
        last = now
        guard end > 0, let w = wc else { return }
        if waiting {
            if w.isPlaying { cancel(); return }                // lecture relancée : quelqu'un est là
            if busy { idle = 0 } else { idle += 1; if idle >= 3 { act() } }
            return
        }
        if now >= end && gap > 90 { cancel(); return }         // le Mac dormait à l'heure dite : rien au réveil
        w.updateSleepButton()
        if now >= end {
            box.isHidden = true
            w.stopPlayback()
            w.closePip(forget: false)
            waiting = true
            idle = 0
            if busy { w.showOSD(L("sleep_wait"), seconds: 8) }
            w.updateSleepButton()
        } else if end - now <= SleepTimer.warn {
            label.stringValue = L(["sleep_warn_off", "sleep_warn_suspend", "sleep_warn_close"][Prefs.sleepAct], end - now)
            box.isHidden = false
        }
    }

    private func act() {
        off()
        switch Prefs.sleepAct {
        case 1:
            let p = Process()
            p.executableURL = URL(fileURLWithPath: "/usr/bin/pmset")
            p.arguments = ["sleepnow"]
            try? p.run()
        case 2: NSApp.terminate(nil)
        default: if !shutDown() { wc?.showOSD(L("sleep_refused"), seconds: 30) }
        }
    }

    // MARK: extinction (événement Apple à loginwindow, comme « Éteindre… » du menu Pomme)

    private func shutDown() -> Bool {
        let e = NSAppleEventDescriptor(eventClass: fourCC("aevt"), eventID: fourCC("shut"), targetDescriptor: NSAppleEventDescriptor(bundleIdentifier: loginWindow),
                                       returnID: AEReturnID(kAutoGenerateReturnID), transactionID: AETransactionID(kAnyTransactionID))
        do { _ = try e.sendEvent(options: [.noReply], timeout: 10); return true } catch {
            NSLog("arrêt auto : extinction refusée : %@", "\(error)")
            return false
        }
    }

    /** Demande l'autorisation d'éteindre le Mac pendant que quelqu'un est devant ; la question n'est posée qu'une fois. */
    private func askPermission() {
        guard Prefs.sleepAct == 0 else { return }
        DispatchQueue.global().async {
            let target = NSAppleEventDescriptor(bundleIdentifier: loginWindow)
            let r = withExtendedLifetime(target) {
                target.aeDesc.map { AEDeterminePermissionToAutomateTarget($0, fourCC("aevt"), fourCC("shut"), true) } ?? noErr
            }
            if r == OSStatus(errAEEventNotPermitted) {
                DispatchQueue.main.async { [weak self] in self?.wc?.showOSD(L("sleep_refused"), seconds: 12) }
            }
        }
    }
}
