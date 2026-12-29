import AppKit
import os

/// What VKey did, to find bugs with. Never what was typed.
enum Log {
    static let file = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Logs/VKey/vkey.log")

    private static let maxBytes: UInt64 = 1_000_000
    private static let isOn = OSAllocatedUnfairLock(initialState: false)
    /// Keeps the disk away from the thread that handles keys.
    private static let queue = DispatchQueue(label: "vkey.log", qos: .utility)

    static var exists: Bool { FileManager.default.fileExists(atPath: file.path) }

    static func reveal() {
        NSWorkspace.shared.activateFileViewerSelecting([file])
    }

    static func turn(on: Bool) {
        let wasOn = isOn.withLock { state in
            defer { state = on }
            return state
        }
        guard on, !wasOn else { return }
        let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "?"
        write("\(appName) \(version), macOS \(ProcessInfo.processInfo.operatingSystemVersionString)")
    }

    static func write(_ message: @autoclosure () -> String) {
        guard isOn.withLock({ $0 }) else { return }
        let line = "\(Date().formatted(.iso8601)) \(message())\n"
        queue.async {
            do { try append(line) } catch { NSLog("\(appName) log: %@", error.localizedDescription) }
        }
    }

    private static func append(_ line: String) throws {
        let files = FileManager.default
        try files.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        if !files.fileExists(atPath: file.path) { try Data().write(to: file) }
        let handle = try FileHandle(forWritingTo: file)
        defer { try? handle.close() }
        // Starts over instead of growing for months.
        if try handle.seekToEnd() > maxBytes { try handle.truncate(atOffset: 0) }
        try handle.write(contentsOf: Data(line.utf8))
    }
}
