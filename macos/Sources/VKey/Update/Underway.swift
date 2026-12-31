import Foundation

/// What an update under way has on disk and running, so that quitting leaves none of it. A process
/// that is killed leaves it to `AppSwap.removeLeftovers`.
final class Underway {
    private let lock = NSRecursiveLock()
    private var paths: Set<URL> = []
    private var processes: Set<Process> = []
    private(set) var isOver = false

    /// Refuses once we are quitting, so that nothing new appears.
    func unlessOver<T>(_ work: () throws -> T) throws -> T {
        try lock.withLock {
            if isOver { throw AppSwap.Failure(step: "quitting") }
            return try work()
        }
    }

    func add(_ path: URL) throws {
        try unlessOver { _ = paths.insert(path) }
    }

    /// No longer ours to remove.
    func release(_ path: URL) {
        lock.withLock { _ = paths.remove(path) }
    }

    func remove(_ path: URL) {
        lock.withLock {
            try? FileManager.default.removeItem(at: path)
            paths.remove(path)
        }
    }

    func run(_ process: Process) throws {
        try unlessOver {
            try process.run()
            processes.insert(process)
        }
    }

    func ended(_ process: Process) {
        lock.withLock { _ = processes.remove(process) }
    }

    func end() {
        lock.withLock {
            isOver = true
            for process in processes where process.isRunning {
                kill(process.processIdentifier, SIGKILL)
                process.waitUntilExit()
            }
            for path in paths {
                let mount = path.appendingPathComponent("volume")
                if FileManager.default.fileExists(atPath: mount.path) { detach(mount) }
                try? FileManager.default.removeItem(at: path)
            }
            paths = []
        }
    }

    private func detach(_ mount: URL) {
        let hdiutil = Process()
        hdiutil.executableURL = URL(fileURLWithPath: "/usr/bin/hdiutil")
        hdiutil.arguments = ["detach", "-force", mount.path]
        hdiutil.standardOutput = FileHandle.nullDevice
        hdiutil.standardError = FileHandle.nullDevice
        if (try? hdiutil.run()) != nil { hdiutil.waitUntilExit() }
    }
}
