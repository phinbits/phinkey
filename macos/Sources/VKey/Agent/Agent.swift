import AppKit

/// The part that stays running: the menu bar icon, the event tap and the settings file.
final class Agent: NSObject, NSApplicationDelegate {
    private var core: Core!
    private var health: Health!
    private var tray: Tray!
    private var server: SettingsServer!
    private var apps: AppTracker!
    private var startsAtLogin: Bool?
    private var pendingSave: DispatchWorkItem?
    private var saveProblem: String?
    private var updater: Updater?

    static let settingsPath = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("VKey/settings.json").path

    func applicationDidFinishLaunching(_: Notification) {
        guard !handOverToRunningCopy() else { return }
        core = Core(settingsPath: Agent.settingsPath)
        let refresh = { [weak self] in DispatchQueue.main.async { self?.refresh() } }
        apps = AppTracker(core: core, onChange: refresh)
        let tap = EventTap(core: core, layout: KeyboardLayout(), apps: apps) { [weak self] byUser in
            DispatchQueue.main.async { byUser ? self?.languageSwitched() : self?.refresh() }
        }
        health = Health(tap: tap, core: core, onChange: refresh)
        updater = Updater.ofThisApp(
            stamp: URL(fileURLWithPath: Agent.settingsPath).deletingLastPathComponent()
                .appendingPathComponent("update-checked"))
        tray = Tray(core: core, apps: apps, health: health, updater: updater, actions: self)
        // Later, so that an alert can't hold up the answer the settings window is waiting for.
        server = SettingsServer(core: core, health: health, tap: tap, updater: updater) { [weak self] in
            DispatchQueue.main.async { self?.settingsChanged() }
        }
        health.start()
        settingsChanged()
        // Started in full, so the app we replaced can go.
        if let replaced = Restart.replacedName {
            DispatchQueue.global(qos: .utility).async {
                AppSwap.removeReplaced(replaced, beside: Bundle.main.bundleURL)
            }
        }
        // Before the alert, because a change made while it is open writes the file.
        let hasNoFile = !FileManager.default.fileExists(atPath: Agent.settingsPath)
        // A broken file that was set aside leaves none either, and is no first run.
        let isFirstRun = hasNoFile && core.startNotice == nil
        if let notice = core.startNotice {
            Log.write(notice.log)
            Alert.show(notice.title, notice.text)
        }
        if isFirstRun {
            SettingsProcess.show(welcome: true)
        } else if Restart.updateAsked {
            SettingsProcess.show(.system, updated: true)
        } else if !health.isTrusted || Restart.happened {
            SettingsProcess.show()
        }
        if hasNoFile {
            startFile()
            LoginItem.apply(enabled: startsAtLogin == true)
        }
    }

    /// macOS can hide a menu bar icon behind the notch, so opening the app again shows the settings.
    func applicationShouldHandleReopen(_: NSApplication, hasVisibleWindows _: Bool) -> Bool {
        SettingsProcess.show()
        return false
    }

    func applicationWillTerminate(_: Notification) {
        guard core != nil else { return }
        updater?.quit()
        save()
        // Without VKey its window can't change anything.
        SettingsProcess.close()
    }

    /// Setting anything writes the file, so that the next start is no longer the first.
    private func startFile() {
        guard let method = core.get(["method"]) else { return }
        changeRule(["method"], method)
    }

    private func handOverToRunningCopy() -> Bool {
        guard SettingsClient.isAgentRunning else { return false }
        _ = try? SettingsClient().call("show")
        NSApp.terminate(nil)
        return true
    }

    /// Only when the setting changes: otherwise a failure, or the user turning it off in System
    /// Settings, would come up again with every other change.
    private func applyLoginItem() {
        let wanted = core.get(["start_at_login"]) as? Bool ?? false
        defer { startsAtLogin = wanted }
        guard let startsAtLogin, wanted != startsAtLogin else { return }
        LoginItem.apply(enabled: wanted)
    }

    private func playSwitchSound() {
        if core.get(["switch_sound"]) as? Bool == true { SwitchSound.play(vietnamese: core.vietnamese) }
    }

    private func refresh() {
        tray.refresh()
        saveSoon()
    }

    /// Waits a moment, so that dragging a colour or typing a name writes the file once.
    private func saveSoon(after seconds: TimeInterval = 1) {
        pendingSave?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.save() }
        pendingSave = work
        DispatchQueue.main.asyncAfter(deadline: .now() + seconds, execute: work)
    }

    private func save() {
        do {
            try core.save()
            saveProblem = nil
        } catch {
            saveSoon(after: 30)
            let problem = error.localizedDescription
            guard problem != saveProblem else { return }
            saveProblem = problem
            Alert.show("Không lưu được cài đặt", problem)
        }
    }
}

extension Agent: TrayActions {
    func languageSwitched() {
        refresh()
        playSwitchSound()
    }

    func settingsChanged() {
        Log.turn(on: core.get(["debug_log"]) as? Bool ?? false)
        applyLoginItem()
        saveSoon()
        tray.reloadIcons()
        updater?.automatic = core.get(["check_updates"]) as? Bool ?? false
    }

    func changeRule(_ path: [String], _ value: Any) {
        do {
            try core.set(path, value)
            settingsChanged()
        } catch {
            Alert.show("Chưa đổi được thiết lập", error.localizedDescription)
        }
    }
}

enum Alert {
    static func show(_ title: String, _ text: String) {
        let alert = NSAlert()
        (alert.messageText, alert.informativeText) = (title, text)
        NSApp.activate(ignoringOtherApps: true)
        alert.runModal()
    }
}
