import AppKit
import Carbon

/// Watches what can stop typing from working, and repairs what can be repaired.
final class Health {
    enum State: Equatable {
        case working
        case needsPermission
        /// Another app switched on Secure Input, which hides the keyboard from everyone else.
        case blocked(by: String?)

        var explanation: String? {
            switch self {
            case .working: nil
            case .needsPermission: "\(appName) cần quyền Trợ năng (Accessibility) để gõ tiếng Việt"
            case .blocked(let app): "\(appName) tạm dừng: \(app ?? "một ứng dụng khác") đang khoá bàn phím"
            }
        }

        /// What the user can do about it, when the explanation isn't already a button.
        var advice: String? {
            guard case .blocked(let app) = self else { return nil }
            guard let app else { return "Bấm ra ngoài ô mật khẩu đang mở" }
            return "Bấm ra ngoài ô mật khẩu trong \(app), hoặc thoát \(app)"
        }
    }

    private(set) var state = State.working
    private let tap: EventTap
    private let core: Core
    private let onChange: () -> Void
    private var timer: Timer?
    private var observers: [NSObjectProtocol] = []
    private var checksWithoutPermission = 0
    /// False after a restart that didn't help, so that VKey can't restart over and over.
    private var canRestart = !Restart.happened

    init(tap: EventTap, core: Core, onChange: @escaping () -> Void) {
        (self.tap, self.core, self.onChange) = (tap, core, onChange)
    }

    var isTrusted: Bool { AXIsProcessTrusted() }

    func start() {
        check()
        // Neither a lost permission nor a silently disabled tap sends a notification.
        let timer = Timer(timeInterval: 1, repeats: true) { [weak self] _ in self?.check() }
        timer.tolerance = 0.3
        RunLoop.main.add(timer, forMode: .common)
        self.timer = timer
        let workspace = NSWorkspace.shared.notificationCenter
        for name in [NSWorkspace.didWakeNotification, NSWorkspace.sessionDidBecomeActiveNotification] {
            observers.append(
                workspace.addObserver(forName: name, object: nil, queue: .main) { [weak self] _ in
                    self?.core.jump()
                    self?.check()
                })
        }
    }

    func askForPermission() {
        AXIsProcessTrustedWithOptions([kAXTrustedCheckOptionPrompt.takeUnretainedValue(): true] as CFDictionary)
    }

    private func check() {
        let next = repair()
        guard next != state else { return }
        state = next
        // Keys went by unseen while typing was blocked.
        core.jump()
        Log.write("state: \(next)")
        onChange()
    }

    private func repair() -> State {
        guard isTrusted else {
            // A tap left behind without permission can freeze the keyboard.
            tap.stop()
            restartIfGranted()
            return .needsPermission
        }
        (canRestart, checksWithoutPermission) = (true, 0)
        if !tap.reviveIfDisabled() {
            tap.stop()
            guard tap.start() else { return .needsPermission }
            core.jump()
        }
        return IsSecureEventInputEnabled() ? .blocked(by: secureInputOwner()) : .working
    }

    /// Asks every third check, because each question starts a process.
    private func restartIfGranted() {
        checksWithoutPermission += 1
        guard canRestart, checksWithoutPermission % 3 == 0 else { return }
        do {
            try Restart.isNewCopyTrusted { [weak self] granted in
                guard granted, let self, self.canRestart, !self.isTrusted else { return }
                self.canRestart = false
                do { try Restart.now() } catch { self.reportRestart(error) }
            }
        } catch {
            canRestart = false
            reportRestart(error)
        }
    }

    private func reportRestart(_ error: Error) {
        Alert.show("\(appName) không tự khởi động lại được. Hãy thoát rồi mở lại", error.localizedDescription)
    }

    /// Nil when macOS doesn't say, or names the login window, which it also does for a lock left by another app.
    private func secureInputOwner() -> String? {
        let root = IORegistryGetRootEntry(kIOMainPortDefault)
        defer { IOObjectRelease(root) }
        let users = IORegistryEntryCreateCFProperty(root, "IOConsoleUsers" as CFString, kCFAllocatorDefault, 0)?
            .takeRetainedValue() as? [[String: Any]]
        let pid = users?.lazy.compactMap { $0["kCGSSessionSecureInputPID"] as? pid_t }.first
        let owner = pid.flatMap(NSRunningApplication.init(processIdentifier:))
        return owner?.bundleIdentifier == "com.apple.loginwindow" ? nil : owner?.localizedName
    }
}
