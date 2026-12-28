import AppKit

/// The settings window: a program of its own, beside ours. It is written in Rust and shared with
/// Windows, and what it needs is gone from memory once its window closes.
enum SettingsProcess {
    /// The name is how the window is asked for it.
    enum Tab: String { case macros }

    private static var process: Process?
    private static var request: String?
    private static let program = Bundle.main.executableURL?.deletingLastPathComponent().appendingPathComponent("VNKeySettings")

    static func close() { process?.terminate() }

    /// The window asks for this each time it reads the settings. Empty stands for no tab in particular.
    static func takeRequest() -> String? {
        defer { request = nil }
        return request
    }

    static func show(_ tab: Tab? = nil, welcome: Bool = false) {
        if let process, process.isRunning {
            request = tab?.rawValue ?? ""
            NSRunningApplication(processIdentifier: process.processIdentifier)?.activate(options: .activateAllWindows)
            return
        }
        let next = Process()
        next.executableURL = program
        next.arguments = (welcome ? ["--welcome"] : []) + (tab.map { ["--tab=\($0.rawValue)"] } ?? [])
        do {
            try next.run()
            process = next
        } catch {
            Alert.show("Không mở được cửa sổ cài đặt", error.localizedDescription)
        }
    }
}
