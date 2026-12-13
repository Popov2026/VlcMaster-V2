import AppKit
import GameController
import MediaPlayer

/** Touches d'une manette, avec les mêmes rôles sous Windows, Linux et macOS. */
enum PadButton: String, CaseIterable {
    case up, down, left, right, a, b, x, y, lb, rb, lt, rt, menu, options, l3, r3

    /** Touche du clavier équivalente dans les autres fenêtres (guide, enregistrements, dialogues). */
    var key: (code: UInt16, chars: String)? {
        switch self {
        case .up: return (126, "\u{F700}")
        case .down: return (125, "\u{F701}")
        case .left: return (123, "\u{F702}")
        case .right: return (124, "\u{F703}")
        case .lb: return (116, "\u{F72C}")
        case .rb: return (121, "\u{F72D}")
        case .a: return (36, "\r")
        case .b: return (53, "\u{1B}")
        default: return nil
        }
    }
    var repeats: Bool { [.up, .down, .left, .right, .lb, .rb].contains(self) || KeyMap.action(id).repeats }
    /** Identifiant dans KeyMap. */
    var id: String { "pad." + rawValue }
}

/**
 * Manette de jeu (Xbox, PlayStation, Switch Pro… en USB ou Bluetooth) comme télécommande, par GameController.
 * macOS ne la transmet que lorsque l'appli est au premier plan.
 */
@MainActor
final class Gamepad: NSObject {
    static let shared = Gamepad()
    private var down = Set<PadButton>()
    private var held: PadButton?
    private var timer: Timer?
    /** Nom de la manette branchée, nil s'il n'y en a pas. */
    var name: String? { GCController.controllers().first { $0.extendedGamepad != nil }.map { $0.vendorName ?? $0.productCategory } }

    func start() {
        let nc = NotificationCenter.default
        nc.addObserver(self, selector: #selector(connected(_:)), name: .GCControllerDidConnect, object: nil)
        nc.addObserver(self, selector: #selector(releaseAll), name: .GCControllerDidDisconnect, object: nil)
        nc.addObserver(self, selector: #selector(releaseAll), name: NSApplication.didResignActiveNotification, object: nil)
        for c in GCController.controllers() { attach(c) }
    }

    @objc private func connected(_ n: Notification) {
        if let c = n.object as? GCController { attach(c) }
        AppDelegate.shared?.keyMapPage?.refreshPad()
    }

    private func attach(_ c: GCController) {
        c.handlerQueue = .main
        guard let g = c.extendedGamepad else { return }
        g.valueChangedHandler = { [weak self] g, _ in self?.changed(g) }
    }

    @objc private func releaseAll() {
        AppDelegate.shared?.keyMapPage?.refreshPad()
        down = []
        held = nil
        timer?.invalidate()
        timer = nil
    }

    private func changed(_ g: GCExtendedGamepad) {
        guard NSApp.isActive else { return }
        var now = Set<PadButton>()
        func add(_ on: Bool, _ b: PadButton) { if on { now.insert(b) } }
        add(g.dpad.up.isPressed, .up); add(g.dpad.down.isPressed, .down)
        add(g.dpad.left.isPressed, .left); add(g.dpad.right.isPressed, .right)
        let x = g.leftThumbstick.xAxis.value, y = g.leftThumbstick.yAxis.value
        if abs(x) > abs(y) { add(x < -0.6, .left); add(x > 0.6, .right) } else { add(y > 0.6, .up); add(y < -0.6, .down) }
        add(g.buttonA.isPressed, .a); add(g.buttonB.isPressed, .b)
        add(g.buttonX.isPressed, .x); add(g.buttonY.isPressed, .y)
        add(g.leftShoulder.isPressed, .lb); add(g.rightShoulder.isPressed, .rb)
        add(g.leftTrigger.value > 0.4, .lt); add(g.rightTrigger.value > 0.4, .rt)
        add(g.buttonMenu.isPressed, .menu); add(g.buttonOptions?.isPressed ?? false, .options)
        add(g.leftThumbstickButton?.isPressed ?? false, .l3); add(g.rightThumbstickButton?.isPressed ?? false, .r3)
        let pressed = now.subtracting(down)
        down = now
        if now.isEmpty || !pressed.isEmpty { timer?.invalidate(); timer = nil }
        for b in PadButton.allCases where pressed.contains(b) {
            if b.repeats { arm(b, after: 0.45) }
            press(b, repeated: false)
        }
    }

    private func arm(_ b: PadButton, after s: TimeInterval) {
        timer?.invalidate()
        held = b
        let t = Timer(timeInterval: s, target: self, selector: #selector(repeatHeld), userInfo: nil, repeats: false)
        RunLoop.main.add(t, forMode: .common)
        timer = t
    }

    @objc private func repeatHeld() {
        guard let b = held, down.contains(b) else { return }
        arm(b, after: 0.11)
        press(b, repeated: true)
    }

    private func press(_ b: PadButton, repeated: Bool) {
        guard let app = AppDelegate.shared, let w = NSApp.keyWindow ?? NSApp.mainWindow else { return }
        if NSApp.modalWindow == nil, let p = app.keyMapPage, p.active { if !repeated { p.input(b.id) }; return }   // essai, affectation
        if NSApp.modalWindow == nil, w === app.mainWC.window { app.mainWC.pad(b, repeated: repeated); return }
        if NSApp.modalWindow == nil, app.padInWindow(w, b) { return }
        let k: (code: UInt16, chars: String)
        if let x = b.key { k = x } else if KeyMap.user[b.id] == .ok { k = (36, "\r") } else { return }
        for type in [NSEvent.EventType.keyDown, .keyUp] {
            let flags: NSEvent.ModifierFlags = k.code >= 115 ? [.function, .numericPad] : []
            if let e = NSEvent.keyEvent(with: type, location: .zero, modifierFlags: flags, timestamp: ProcessInfo.processInfo.systemUptime,
                                        windowNumber: w.windowNumber, context: nil, characters: k.chars,
                                        charactersIgnoringModifiers: k.chars, isARepeat: repeated, keyCode: k.code) {
                NSApp.postEvent(e, atStart: false)
            }
        }
    }
}

/** Touches multimédias (clavier, télécommande USB, casque) : l'appli se déclare comme lecteur en cours. */
@MainActor
final class MediaKeys: NSObject {
    static let shared = MediaKeys()
    private weak var target: MainWindowController?

    func start(_ w: MainWindowController) {
        target = w
        let c = MPRemoteCommandCenter.shared()
        c.togglePlayPauseCommand.addTarget(self, action: #selector(toggle(_:)))
        c.playCommand.addTarget(self, action: #selector(play(_:)))
        c.pauseCommand.addTarget(self, action: #selector(pause(_:)))
        c.stopCommand.addTarget(self, action: #selector(stop(_:)))
        c.nextTrackCommand.addTarget(self, action: #selector(next(_:)))
        c.previousTrackCommand.addTarget(self, action: #selector(previous(_:)))
    }

    private func run(_ id: String, _ s: Selector) -> MPRemoteCommandHandlerStatus {
        guard let w = target else { return .commandFailed }
        if let p = AppDelegate.shared?.keyMapPage, p.active { p.input(id); return .success }
        if let a = KeyMap.user[id] { w.run(a, repeated: false); return .success }
        w.performSelector(onMainThread: s, with: nil, waitUntilDone: false)
        return .success
    }

    @objc private func toggle(_ e: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus { run("m.toggle", #selector(MainWindowController.togglePause)) }
    @objc private func play(_ e: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus { run("m.toggle", #selector(MainWindowController.mediaPlay)) }
    @objc private func pause(_ e: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus { run("m.toggle", #selector(MainWindowController.mediaPause)) }
    @objc private func stop(_ e: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus { run("m.stop", #selector(MainWindowController.stopPlayback)) }
    @objc private func next(_ e: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus { run("m.next", #selector(MainWindowController.nextChannel)) }
    @objc private func previous(_ e: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus { run("m.previous", #selector(MainWindowController.prevChannel)) }

    func update(title: String, playing: Bool) {
        let i = MPNowPlayingInfoCenter.default()
        i.nowPlayingInfo = [MPMediaItemPropertyTitle: title, MPNowPlayingInfoPropertyIsLiveStream: true]
        i.playbackState = playing ? .playing : .paused
    }
}
