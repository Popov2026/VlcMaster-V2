import AppKit

/** Actions que l'on peut donner à une touche ou à un bouton.   (↔ src/keymap.h) */
enum KeyAction: String, CaseIterable {
    case none, ok, chup, chdown, last, volup, voldown, mute, pause, stop, live, guide, recs, record, info, pip, swap, audio, subs, full, back,
         list, settings, size, side
    static let list_ = allCases.filter { $0 != .none }
    var label: String { L("km_act_" + rawValue) }
    var repeats: Bool { self == .volup || self == .voldown }
}

/**
 * Rôle des touches et des boutons.  Identifiants : « pad.x » (manette), « k.36 » (code de touche), « c.m » (caractère),
 * « m.next » (touche multimédia).  Les rôles d'origine sont dans MainWindow.swift (handleKey, pad) ; `defaults` les répète
 * pour l'affichage.  Seules les différences choisies par l'utilisateur sont gardées et passent avant le reste.
 */
enum KeyMap {
    static let defaults: [(id: String, act: KeyAction)] = [
        ("pad.up", .volup), ("pad.down", .voldown), ("pad.left", .chdown), ("pad.right", .chup), ("pad.menu", .ok), ("pad.options", .info),
        ("pad.l3", .mute), ("pad.r3", .full), ("pad.lb", .chdown), ("pad.rb", .chup), ("pad.lt", .pip), ("pad.rt", .audio),
        ("pad.a", .pause), ("pad.b", .back), ("pad.x", .record), ("pad.y", .guide),
        ("k.36", .ok), ("k.76", .ok), ("k.126", .chdown), ("k.116", .chdown), ("k.125", .chup), ("k.121", .chup),
        ("k.123", .voldown), ("k.124", .volup), ("c.+", .volup), ("c.=", .volup), ("c.-", .voldown), ("c.m", .mute), ("k.49", .pause),
        ("c.d", .live), ("c.i", .info), ("c.f", .full), ("k.53", .back), ("c.z", .size), ("c.c", .list), ("c.g", .guide), ("c.v", .audio),
        ("c.u", .subs), ("c.r", .record), ("c.e", .recs), ("c.p", .pip), ("c.j", .side), ("c.w", .swap), ("c.s", .settings), ("k.51", .last), ("c.x", .stop),
        ("m.toggle", .pause), ("m.stop", .stop), ("m.next", .chup), ("m.previous", .chdown),
    ]
    private(set) static var user: [String: KeyAction] = {
        let d = UserDefaults.standard.dictionary(forKey: "keymap") as? [String: String] ?? [:]
        return d.compactMapValues { KeyAction(rawValue: $0) }
    }()

    static func builtIn(_ id: String) -> KeyAction { defaults.first { $0.id == id }?.act ?? .none }
    static func action(_ id: String) -> KeyAction { user[id] ?? builtIn(id) }

    static func set(_ id: String, _ a: KeyAction) {
        user[id] = a == builtIn(id) ? nil : a
        save()
    }

    static func clear(_ a: KeyAction) {
        for id in ids(a) { user[id] = builtIn(id) == .none ? nil : KeyAction.none }
        save()
    }

    static func reset() { user = [:]; save() }
    private static func save() { UserDefaults.standard.set(user.mapValues { $0.rawValue }, forKey: "keymap") }

    /** Touches d'une action : celles d'origine, puis celles choisies. */
    static func ids(_ a: KeyAction) -> [String] {
        defaults.filter { $0.act == a && user[$0.id] == nil }.map { $0.id } + user.filter { $0.value == a }.map { $0.key }.sorted()
    }

    static func id(_ e: NSEvent) -> String {
        if e.keyCode != 49, let c = e.charactersIgnoringModifiers?.lowercased(), c.count == 1, let u = c.unicodeScalars.first,
           u.value > 32, u.value != 127, !(0xF700...0xF8FF).contains(u.value) { return "c." + c }
        return "k.\(e.keyCode)"
    }

    static func isDigit(_ id: String) -> Bool { id.hasPrefix("c.") && id.count == 3 && id.last?.isNumber == true }

    static func name(_ id: String) -> String {
        let names = ["pad.up": "↑", "pad.down": "↓", "pad.left": "←", "pad.right": "→", "pad.menu": "Start / Options",
                     "pad.options": "Back / Share", "pad.l3": "L3", "pad.r3": "R3", "pad.lb": "LB / L1", "pad.rb": "RB / R1",
                     "pad.lt": "LT / L2", "pad.rt": "RT / R2", "pad.a": "A / ✕", "pad.b": "B / ○", "pad.x": "X / □", "pad.y": "Y / △",
                     "k.36": "↩", "k.76": "⌤", "k.49": "␣", "k.53": "esc", "k.51": "⌫", "k.117": "⌦", "k.48": "⇥", "k.126": "↑", "k.125": "↓",
                     "k.123": "←", "k.124": "→", "k.116": "Page ↑", "k.121": "Page ↓", "k.115": "↖", "k.119": "↘",
                     "k.122": "F1", "k.120": "F2", "k.99": "F3", "k.118": "F4", "k.96": "F5", "k.97": "F6", "k.98": "F7", "k.100": "F8",
                     "k.101": "F9", "k.109": "F10", "k.103": "F11", "k.111": "F12",
                     "m.toggle": "Play/Pause", "m.play": "Play", "m.pause": "Pause", "m.stop": "Stop", "m.next": "Next", "m.previous": "Previous"]
        if let n = names[id] { return n }
        if id.hasPrefix("c.") { return String(id.dropFirst(2)).uppercased() }
        return L("km_key") + " " + id.dropFirst(2)
    }
}

/** Onglet « Manette / télécommande » des Paramètres : essai des touches et affectation. */
@MainActor
final class KeyMapPage: NSObject, NSTableViewDataSource, NSTableViewDelegate {
    let view = NSView()
    private let pad = UI.label("", size: 12)
    private let test = UI.label("", size: 14, bold: true)
    private let table = NSTableView()
    private var setBtn: NSButton!
    private var capture: KeyAction?
    private var timer: Timer?
    private var monitor: Any?

    override init() {
        super.init()
        let help = UI.label(L("km_help"), size: 11)
        help.textColor = .secondaryLabelColor
        help.maximumNumberOfLines = 0
        help.preferredMaxLayoutWidth = 580
        test.textColor = .controlAccentColor
        test.lineBreakMode = .byTruncatingTail
        for (id, title, w) in [("act", "km_action", 220), ("pad", "km_pad", 130), ("key", "km_keys", 220)] {
            let c = NSTableColumn(identifier: NSUserInterfaceItemIdentifier(id))
            c.title = L(title)
            c.width = CGFloat(w)
            table.addTableColumn(c)
        }
        table.dataSource = self
        table.delegate = self
        table.target = self
        table.doubleAction = #selector(assign)
        table.usesAlternatingRowBackgroundColors = true
        let sv = NSScrollView()
        sv.hasVerticalScroller = true
        sv.borderType = .bezelBorder
        sv.documentView = table
        setBtn = UI.button(L("km_assign"), self, #selector(assign))
        let buttons = NSStackView(views: [setBtn, UI.button(L("km_clear"), self, #selector(clear)), UI.button(L("km_reset"), self, #selector(resetAll))])
        for v in [help, pad, test, sv, buttons] as [NSView] {
            v.translatesAutoresizingMaskIntoConstraints = false
            view.addSubview(v)
            v.leadingAnchor.constraint(equalTo: view.leadingAnchor, constant: 14).isActive = true
            if v !== buttons { v.trailingAnchor.constraint(equalTo: view.trailingAnchor, constant: -14).isActive = true }
        }
        NSLayoutConstraint.activate([
            help.topAnchor.constraint(equalTo: view.topAnchor, constant: 12),
            pad.topAnchor.constraint(equalTo: help.bottomAnchor, constant: 8),
            test.topAnchor.constraint(equalTo: pad.bottomAnchor, constant: 6),
            sv.topAnchor.constraint(equalTo: test.bottomAnchor, constant: 8),
            sv.bottomAnchor.constraint(equalTo: buttons.topAnchor, constant: -10),
            buttons.bottomAnchor.constraint(equalTo: view.bottomAnchor, constant: -12),
        ])
        sv.setContentHuggingPriority(.defaultLow, for: .vertical)
        table.reloadData()
        table.selectRowIndexes(IndexSet(integer: 0), byExtendingSelection: false)
    }

    /** L'onglet est affiché dans la fenêtre active. */
    var active: Bool { view.window?.isKeyWindow == true && !view.isHiddenOrHasHiddenAncestor && view.superview != nil }

    func shown() {
        arm(nil)
        test.stringValue = L("km_wait")
        refreshPad()
        table.reloadData()
        guard monitor == nil else { return }
        monitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] e in
            let keep = MainActor.assumeIsolated { self?.key(e) ?? false }
            return keep ? nil : e
        }
    }

    func hidden() {
        arm(nil)
        if let m = monitor { NSEvent.removeMonitor(m); monitor = nil }
    }

    func refreshPad() {
        pad.stringValue = Gamepad.shared.name.map { L("km_found", $0) } ?? L("km_nopad")
    }

    /** Vrai si la touche ne doit pas aller plus loin. */
    private func key(_ e: NSEvent) -> Bool {
        guard active, NSApp.modalWindow == nil, e.modifierFlags.intersection([.command, .control, .option]).isEmpty else { return false }
        let cap = capture != nil
        if !cap && e.keyCode == 48 { return false }
        if !e.isARepeat { input(KeyMap.id(e)) }
        return cap || [36, 76, 53, 49, 51].contains(e.keyCode)     // celles qui cliqueraient ou fermeraient
    }

    /** Touche ou bouton reçu : essai, ou affectation. */
    func input(_ id: String) {
        let n = KeyMap.name(id)
        guard let a = capture else {
            test.stringValue = L("km_got", n, KeyMap.isDigit(id) ? L("km_digit") : KeyMap.action(id).label)
            return
        }
        arm(nil)
        if KeyMap.isDigit(id) { test.stringValue = L("km_digits"); return }
        let old = KeyMap.action(id)
        KeyMap.set(id, a)
        test.stringValue = old != .none && old != a ? L("km_before", n, a.label, old.label) : "\(n) : « \(a.label) »"
        reload()
    }

    private func reload() {
        let r = table.selectedRow
        table.reloadData()
        if r >= 0 { table.selectRowIndexes(IndexSet(integer: r), byExtendingSelection: false) }
    }

    private func arm(_ a: KeyAction?) {
        capture = a
        timer?.invalidate()
        timer = nil
        setBtn.title = a == nil ? L("km_assign") : L("cancel")
        guard let a = a else { return }
        test.stringValue = L("km_press", a.label)
        timer = Timer.scheduledTimer(timeInterval: 8, target: self, selector: #selector(timeout), userInfo: nil, repeats: false)
    }

    @objc private func timeout() {
        arm(nil)
        test.stringValue = L("km_timeout")
    }

    @objc private func assign() {
        if capture != nil { arm(nil); test.stringValue = L("km_wait"); return }
        let r = table.selectedRow
        if r >= 0 { arm(KeyAction.list_[r]) }
    }

    @objc private func clear() {
        arm(nil)
        let r = table.selectedRow
        if r >= 0 { KeyMap.clear(KeyAction.list_[r]); reload() }
    }

    @objc private func resetAll() {
        arm(nil)
        if !KeyMap.user.isEmpty, UI.alert(L("km_resetq"), "", buttons: [L("km_reset"), L("cancel")]) == 0 { KeyMap.reset(); reload() }
    }

    func numberOfRows(in tableView: NSTableView) -> Int { KeyAction.list_.count }

    func tableView(_ tableView: NSTableView, viewFor tableColumn: NSTableColumn?, row: Int) -> NSView? {
        let a = KeyAction.list_[row], c = tableColumn?.identifier.rawValue
        let text = c == "act" ? a.label : KeyMap.ids(a).filter { $0.hasPrefix("pad.") == (c == "pad") }.map(KeyMap.name).joined(separator: ",  ")
        let t = NSTextField(labelWithString: text)
        t.lineBreakMode = .byTruncatingTail
        t.toolTip = text
        return t
    }
}
