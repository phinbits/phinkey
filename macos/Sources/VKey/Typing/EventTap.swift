import CoreGraphics
import Foundation
import os

/// Sees every key before the app does. Runs on its own thread, so a busy main thread never delays typing.
final class EventTap: @unchecked Sendable {
    private let core: Core
    private let layout: KeyboardLayout
    private let apps: AppTracker
    private let writer: Writer
    /// Says whether the user switched the language, or changing apps did.
    private let onSwitch: (_ byUser: Bool) -> Void
    /// The main thread starts and stops the tap while the tap's own thread uses it.
    private let running = OSAllocatedUnfairLock<(port: CFMachPort, loop: CFRunLoop)?>(uncheckedState: nil)
    /// Only the tap's thread uses it.
    private var ledger = KeyLedger()
    /// The key of the last shortcut. Its repeats while held must neither fire again nor reach the app.
    private var shortcutKey: Int64?
    /// While a shortcut is being recorded, keys only pass through. It ends by itself in case the settings
    /// window never says so.
    private let pausedUntil = OSAllocatedUnfairLock(initialState: DispatchTime(uptimeNanoseconds: 0))

    init(core: Core, layout: KeyboardLayout, apps: AppTracker, onSwitch: @escaping (_ byUser: Bool) -> Void) {
        (self.core, self.layout, self.apps, self.onSwitch) = (core, layout, apps, onSwitch)
        writer = Writer(currentPid: { [unowned apps] in apps.currentPid })
    }

    /// Returns false when macOS refuses, which means a permission is missing.
    func start() -> Bool {
        let types: [CGEventType] = [
            .keyDown, .keyUp, .flagsChanged, .leftMouseDown, .rightMouseDown, .otherMouseDown,
        ]
        let mask = types.reduce(CGEventMask(0)) { $0 | (1 << $1.rawValue) }
        let port = CGEvent.tapCreate(
            tap: .cgSessionEventTap, place: .headInsertEventTap, options: .defaultTap, eventsOfInterest: mask,
            callback: { proxy, type, event, context in
                let tap = Unmanaged<EventTap>.fromOpaque(context!).takeUnretainedValue()
                return autoreleasepool { tap.handle(proxy, type, event) }
            },
            userInfo: Unmanaged.passUnretained(self).toOpaque())
        guard let port else { return false }
        let source = CFMachPortCreateRunLoopSource(nil, port, 0)
        let ready = DispatchSemaphore(value: 0)
        let thread = Thread { [self] in
            ledger = KeyLedger()
            let loop = CFRunLoopGetCurrent()!
            CFRunLoopAddSource(loop, source, .commonModes)
            running.withLockUnchecked { $0 = (port, loop) }
            ready.signal()
            CFRunLoopRun()
        }
        thread.name = "vkey.tap"
        thread.qualityOfService = .userInteractive
        thread.start()
        ready.wait()
        return true
    }

    func stop() {
        let old = running.withLockUnchecked { state in
            defer { state = nil }
            return state
        }
        guard let old else { return }
        CGEvent.tapEnable(tap: old.port, enable: false)
        CFMachPortInvalidate(old.port)
        CFRunLoopStop(old.loop)
    }

    /// macOS turns off a tap that was slow once, and doesn't always say so. Returns whether it is on.
    @discardableResult
    func reviveIfDisabled() -> Bool {
        guard let port = running.withLockUnchecked({ $0?.port }) else { return false }
        if CGEvent.tapIsEnabled(tap: port) { return true }
        Log.write("macOS turned the tap off")
        core.jump()
        CGEvent.tapEnable(tap: port, enable: true)
        return CGEvent.tapIsEnabled(tap: port)
    }

    func setPaused(_ paused: Bool) {
        pausedUntil.withLock { $0 = paused ? .now() + 10 : DispatchTime(uptimeNanoseconds: 0) }
    }

    private func handle(_ proxy: CGEventTapProxy, _ type: CGEventType, _ event: CGEvent) -> Unmanaged<CGEvent>? {
        let pass = Unmanaged.passUnretained(event)
        switch type {
        case .tapDisabledByTimeout, .tapDisabledByUserInput:
            reviveIfDisabled()
            return pass
        case .keyDown, .keyUp, .flagsChanged:
            if event.getIntegerValueField(.eventSourceUserData) == KeyPress.marker { return pass }
        default:
            core.jump()
            return pass
        }
        if type != .keyUp, pausedUntil.withLock({ $0 }) > .now() {
            core.jump()
            // Still held when recording ends, it must not fire the shortcut it just became.
            if type == .keyDown {
                let code = event.getIntegerValueField(.keyboardEventKeycode)
                shortcutKey = code
                ledger.delivered(code)
            }
            return pass
        }
        if type == .flagsChanged {
            // A panel such as Raycast may get the switch shortcut before any letter.
            if apps.follow(event) { onSwitch(false) }
            let result = core.modifiers(KeyPress.mods(event.flags))
            if result.switched { onSwitch(true) }
            _ = write(result.edit, proxy)
            return pass
        }
        let keep = type == .keyDown ? keyDown(proxy, event) : keyUp(event)
        return keep ? pass : nil
    }

    /// Returns whether the app still gets the event.
    private func keyDown(_ proxy: CGEventTapProxy, _ event: CGEvent) -> Bool {
        let code = event.getIntegerValueField(.keyboardEventKeycode)
        let isRepeat = event.getIntegerValueField(.keyboardEventAutorepeat) != 0
        if code == shortcutKey, isRepeat { return false }
        shortcutKey = nil
        ledger.pressed(code, isRepeat: isRepeat)
        guard !layout.isInputMethod else {
            core.jump()
            ledger.delivered(code)
            return true
        }
        if apps.follow(event) { onSwitch(false) }
        let press = KeyPress(event, layout: layout)
        let result = core.key(press)
        if result.switched { onSwitch(true) }
        if result.consumed, press.isCommand { shortcutKey = code }
        let isPaced = write(result.edit, proxy, then: result.consumed ? nil : event)
        if result.consumed {
            ledger.swallowed(code)
            return false
        }
        ledger.delivered(code, later: isPaced)
        return !isPaced
    }

    /// Returns whether the app gets its keys with pauses. Then `event` is sent after the edit.
    private func write(_ edit: Edit?, _ proxy: CGEventTapProxy, then event: CGEvent? = nil) -> Bool {
        let rule = core.outputRule
        if let edit { Log.write("edit: \(edit.backspaces) back, \(edit.text.count) typed, \(rule.method), \(rule.delay) µs") }
        let strokes = edit.map { Stroke.plan($0, method: rule.method, held: ledger.held) } ?? []
        if rule.delay > 0 {
            writer.writePaced(strokes, delay: rule.delay, then: event?.copy())
            return true
        }
        writer.write(strokes, proxy: proxy)
        return false
    }

    private func keyUp(_ event: CGEvent) -> Bool {
        let code = event.getIntegerValueField(.keyboardEventKeycode)
        let release = ledger.released(code)
        if release == .sendLater { writer.writePaced([], delay: core.outputRule.delay, then: event.copy()) }
        return release == .pass
    }
}
