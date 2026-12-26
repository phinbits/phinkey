import AppKit

/// Starts the settings window, or brings the open one forward.
enum SettingsProcess {
    private static var process: Process?

    static func close() { process?.terminate() }

    static func show(welcome: Bool = false, onProblem: (String) -> Void) {
        if let process, process.isRunning {
            NSRunningApplication(processIdentifier: process.processIdentifier)?.activate(options: .activateAllWindows)
            return
        }
        let next = Process()
        next.executableURL = Bundle.main.executableURL
        next.arguments = ["--settings"] + (welcome ? [SettingsApp.welcomeArgument] : [])
        do {
            try next.run()
            process = next
        } catch {
            onProblem(error.localizedDescription)
        }
    }
}
