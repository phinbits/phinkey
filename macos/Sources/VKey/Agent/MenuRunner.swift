import AppKit

/// Does what is chosen in the menu.
struct MenuRunner {
    let core: Core
    let apps: AppTracker
    unowned let actions: TrayActions
    var updater: Updater?

    func run(_ command: MenuCommand) {
        switch command {
        case .language(let vietnamese): setVietnamese(vietnamese)
        case .appLanguage(let language, let id): setLanguage(language, app: id)
        case .change(let path, let value): actions.changeRule(path, value)
        case .macroTable: SettingsProcess.show(.macros)
        case .settings: SettingsProcess.show()
        // Later, so that the menu bar icon doesn't stay highlighted behind the panel.
        case .exportSettings: RunLoop.main.perform { Backup.export(core) }
        case .importSettings: RunLoop.main.perform { Backup.restore(core, then: actions.settingsChanged) }
        case .showLog: Log.reveal()
        case .quit: NSApp.terminate(nil)
        case .checkUpdate:
            SettingsProcess.show(.system)
            updater?.check(asked: true)
        case .showUpdate: SettingsProcess.show(.system)
        case .restartUpdate: updater?.restartNow()
        }
    }

    func setVietnamese(_ vietnamese: Bool) {
        guard vietnamese != core.vietnamese else { return }
        core.vietnamese = vietnamese
        actions.languageSwitched()
    }

    /// The app that has the keys takes its new start language at once.
    private func setLanguage(_ language: AppLanguage, app id: String) {
        do {
            try core.setLanguage(language, app: id)
            if language != .last, apps.typingIn?.id.lowercased() == id { core.vietnamese = language == .vietnamese }
        } catch {
            Alert.show("Chưa đổi được thiết lập", error.localizedDescription)
        }
        actions.settingsChanged()
    }
}
