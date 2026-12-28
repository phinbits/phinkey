import AppKit

/// The settings window in Rune, a program of its own that sits beside ours in builds that try it out.
enum SettingsTrial {
    private static var process: Process?
    private static let program = Bundle.main.executableURL?.deletingLastPathComponent().appendingPathComponent("VNKeySettings")

    static var isThere: Bool { program.map { FileManager.default.isExecutableFile(atPath: $0.path) } ?? false }

    static func close() { process?.terminate() }

    static func show(onProblem: (String) -> Void) {
        if let process, process.isRunning {
            NSRunningApplication(processIdentifier: process.processIdentifier)?.activate(options: .activateAllWindows)
            return
        }
        let next = Process()
        next.executableURL = program
        do {
            try next.run()
            process = next
        } catch {
            onProblem(error.localizedDescription)
        }
    }
}
