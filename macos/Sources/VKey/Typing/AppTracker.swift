import AppKit
import os

struct AppInfo: Equatable, Sendable {
    var id: String
    var name: String
    var isBrowser: Bool

    init?(pid: pid_t) {
        // Some programs are a bare file without an ID, such as games and tools started by Java or Python.
        guard let app = NSRunningApplication(processIdentifier: pid),
            let id = app.bundleIdentifier ?? app.executableURL?.lastPathComponent
        else { return nil }
        self.id = id
        name = app.localizedName ?? id
        isBrowser = app.bundleURL.flatMap(Bundle.init(url:)).map(AppInfo.isBrowser) ?? false
    }

    /// Asks the app itself, so a new browser needs no update of ours: browsers declare that they
    /// browse the web, and web apps made by Chromium browsers name the page they show.
    private static func isBrowser(_ bundle: Bundle) -> Bool {
        let activities = bundle.object(forInfoDictionaryKey: "NSUserActivityTypes") as? [String]
        return activities?.contains(NSUserActivityTypeBrowsingWeb) == true
            || bundle.object(forInfoDictionaryKey: "CrAppModeShortcutURL") != nil
    }
}

/// Knows which app gets the keys, and tells the core when that changes.
final class AppTracker: @unchecked Sendable {
    private struct State {
        var known: [pid_t: AppInfo] = [:]
        var current: pid_t = 0
        var frontmost: AppInfo?
    }

    private let core: Core
    private let state = OSAllocatedUnfairLock(initialState: State())
    private var observers: [NSObjectProtocol] = []

    init(core: Core, onChange: @escaping () -> Void) {
        self.core = core
        let center = NSWorkspace.shared.notificationCenter
        let observe = { (name: Notification.Name, action: @escaping (pid_t) -> Void) in
            center.addObserver(forName: name, object: nil, queue: .main) { note in
                let app = note.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication
                if let app { action(app.processIdentifier) }
            }
        }
        observers = [
            observe(NSWorkspace.didActivateApplicationNotification) { [weak self] pid in
                _ = self?.activate(pid)
                onChange()
            },
            observe(NSWorkspace.didTerminateApplicationNotification) { [weak self] pid in
                self?.state.withLock { _ = $0.known.removeValue(forKey: pid) }
            },
        ]
        if let app = NSWorkspace.shared.frontmostApplication { _ = activate(app.processIdentifier) }
    }

    /// The app the menu's per-app items are about.
    var current: AppInfo? { state.withLock { $0.frontmost } }

    /// The app the core was last told about, which can be VKey itself.
    var typingIn: AppInfo? { state.withLock { $0.known[$0.current] } }

    /// Panels such as Raycast take keys without becoming the active app, but their events say so.
    func follow(_ event: CGEvent) -> Bool {
        let pid = pid_t(event.getIntegerValueField(.eventTargetUnixProcessID))
        guard pid > 0, pid != currentPid else { return false }
        return activate(pid)
    }

    var currentPid: pid_t { state.withLock { $0.current } }

    /// The notice from macOS can come after the first key, so an app that is already current is left
    /// alone: switching to it again would forget the word being typed.
    private func activate(_ pid: pid_t) -> Bool {
        guard pid != currentPid, let app = state.withLock({ $0.known[pid] }) ?? AppInfo(pid: pid) else { return false }
        // The core is told under the same lock, so the two can't disagree about the app.
        return state.withLock {
            guard pid != $0.current else { return false }
            $0.known[pid] = app
            $0.current = pid
            if app.id != Bundle.main.bundleIdentifier { $0.frontmost = app }
            Log.write("app: \(app.id), browser: \(app.isBrowser)")
            return core.switchApp(app)
        }
    }
}
