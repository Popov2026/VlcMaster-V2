import AppKit
import GameController
import MediaPlayer

/** Touches d'une manette, avec les mêmes rôles sous Windows, Linux et macOS. */
enum PadButton: CaseIterable {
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
    var repeats: Bool { [.up, .down, .left, .right, .lb, .rb].contains(self) }
}

/**
 * Manette de jeu (Xbox, PlayStation, Switch Pro… en USB ou Bluetooth) comme télécommande, par GameController.
 * macOS ne la transmet que lorsque l'appli est au premier plan.
 */
final class Gamepad {
    static let shared = Gamepad()
    private var down = Set<PadButton>()
    private var timer: Timer?

    func start() {
        let nc = NotificationCenter.default
        nc.addObserver(forName: .GCControllerDidConnect, object: nil, queue: .main) { [weak self] n in
            if let c = n.object as? GCController { self?.attach(c) }
        }
        nc.addObserver(forName: .GCControllerDidDisconnect, object: nil, queue: .main) { [weak self] _ in self?.releaseAll() }
        nc.addObserver(forName: NSApplication.didResignActiveNotification, object: nil, queue: .main) { [weak self] _ in self?.releaseAll() }
        GCController.controllers().forEach(attach)
    }

    private func attach(_ c: GCController) {
        c.handlerQueue = .main
        guard let g = c.extendedGamepad else { return }
        g.valueChangedHandler = { [weak self] g, _ in self?.changed(g) }
    }

    private func releaseAll() {
        down = []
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
        let t = Timer(timeInterval: s, repeats: false) { [weak self] _ in
            guard let self = self, self.down.contains(b) else { return }
            self.arm(b, after: 0.11)
            self.press(b, repeated: true)
        }
        RunLoop.main.add(t, forMode: .common)
        timer = t
    }

    private func press(_ b: PadButton, repeated: Bool) {
        let app = AppDelegate.shared
        guard let w = NSApp.keyWindow ?? NSApp.mainWindow else { return }
        if NSApp.modalWindow == nil, w === app.mainWC.window { app.mainWC.pad(b, repeated: repeated); return }
        if NSApp.modalWindow == nil, app.padInWindow(w, b) { return }
        guard let k = b.key else { return }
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
enum MediaKeys {
    static func start(_ w: MainWindowController) {
        let c = MPRemoteCommandCenter.shared()
        func on(_ cmd: MPRemoteCommand, _ f: @escaping (MainWindowController) -> Void) {
            cmd.addTarget { [weak w] _ in
                guard let w = w else { return .commandFailed }
                DispatchQueue.main.async { f(w) }
                return .success
            }
        }
        on(c.togglePlayPauseCommand) { $0.togglePause() }
        on(c.playCommand) { if !$0.main.isPlaying { $0.togglePause() } }
        on(c.pauseCommand) { if $0.main.isPlaying { $0.togglePause() } }
        on(c.stopCommand) { if $0.main.isPlaying { $0.togglePause() } }
        on(c.nextTrackCommand) { $0.nextChannel() }
        on(c.previousTrackCommand) { $0.prevChannel() }
    }

    static func update(title: String, playing: Bool) {
        let i = MPNowPlayingInfoCenter.default()
        i.nowPlayingInfo = [MPMediaItemPropertyTitle: title, MPNowPlayingInfoPropertyIsLiveStream: true]
        i.playbackState = playing ? .playing : .paused
    }
}
