import AppKit

/// The settings window: a program of its own, beside ours. It is written in Rust and shared with
/// Windows, and what it needs is gone from memory once its window closes.
enum SettingsProcess {
    /// The name is how the window is asked for it.
    enum Tab: String { case macros, system }

    private static var process: Process?
    private static var request: String?
    private static let program = Bundle.main.executableURL?.deletingLastPathComponent().appendingPathComponent("PhinKeySettings")

    static var isOpen: Bool { process?.isRunning == true }

    static func close() { process?.terminate() }

    /// The window asks for this each time it reads the settings. Empty stands for no tab in particular.
    static func takeRequest() -> String? {
        defer { request = nil }
        return request
    }

    /// `updated` tells the window that we have just restarted into a new version.
    static func show(_ tab: Tab? = nil, welcome: Bool = false, updated: Bool = false) {
        if let process, process.isRunning {
            request = tab?.rawValue ?? ""
            NSRunningApplication(processIdentifier: process.processIdentifier)?.activate(options: .activateAllWindows)
            return
        }
        let next = Process()
        next.executableURL = program
        next.arguments = (welcome ? ["--welcome"] : []) + (tab.map { ["--tab=\($0.rawValue)"] } ?? [])
        if updated { next.arguments?.append("--updated") }
        let screens = NSScreen.screens.map { (frame: $0.frame, visible: $0.visibleFrame) }
        if let area = areaUnder(NSEvent.mouseLocation, screens) {
            next.arguments?.append("--screen=\(area.minX),\(area.minY),\(area.width),\(area.height)")
        }
        do {
            try next.run()
            process = next
        } catch {
            Alert.show("Không mở được cửa sổ cài đặt", error.localizedDescription)
        }
    }

    /// The visible area of the screen the mouse is on, counted downwards from the top left of the
    /// main screen (the first), as the window counts. AppKit counts upwards from its bottom left.
    static func areaUnder(_ mouse: NSPoint, _ screens: [(frame: NSRect, visible: NSRect)]) -> NSRect? {
        guard let top = screens.first?.frame.maxY,
              let found = screens.first(where: { NSMouseInRect(mouse, $0.frame, false) })
        else { return nil }
        var area = found.visible
        area.origin.y = top - found.visible.maxY
        return area
    }
}
