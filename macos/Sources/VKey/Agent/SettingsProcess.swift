import AppKit

/// The tabs of the settings window, in their order. The name is how one process asks the other for a tab.
enum SettingsTab: String, CaseIterable {
    case general, apps, macros, advanced

    static let request = Notification.Name("dev.vkey.VKey.showTab")
    static let argument = "--tab="
}

/// Starts the settings window, or brings the open one forward.
enum SettingsProcess {
    private static var process: Process?

    static func close() { process?.terminate() }

    static func show(_ tab: SettingsTab? = nil, welcome: Bool = false, onProblem: (String) -> Void) {
        if let process, process.isRunning {
            if let tab {
                DistributedNotificationCenter.default().postNotificationName(
                    SettingsTab.request, object: tab.rawValue, userInfo: nil, deliverImmediately: true)
            }
            NSRunningApplication(processIdentifier: process.processIdentifier)?.activate(options: .activateAllWindows)
            return
        }
        let next = Process()
        next.executableURL = Bundle.main.executableURL
        next.arguments = ["--settings"] + (welcome ? [SettingsApp.welcomeArgument] : []) + (tab.map { [SettingsTab.argument + $0.rawValue] } ?? [])
        do {
            try next.run()
            process = next
        } catch {
            onProblem(error.localizedDescription)
        }
    }
}
