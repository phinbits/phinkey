import CVKey
import Foundation
import os

struct Edit: Equatable {
    var backspaces: Int
    var text: [UniChar]
}

struct KeyResult {
    var edit: Edit?
    var consumed: Bool
    var switched: Bool

    /// Copies the text, which the core overwrites with the next result.
    fileprivate init(_ result: vk_result) {
        edit = result.has_edit
            ? Edit(
                backspaces: Int(result.backspaces),
                text: Array(UnsafeBufferPointer(start: result.text, count: Int(result.text_len))))
            : nil
        (consumed, switched) = (result.consumed, result.switched)
    }
}

struct OutputRule: Equatable {
    enum Method: UInt32 { case backspace, guarded, select }
    var method: Method
    var delay: useconds_t
}

struct CoreError: LocalizedError {
    var errorDescription: String?
}

/// The Rust typing core. Safe to call from any thread.
final class Core: @unchecked Sendable {
    private let handle: OpaquePointer
    private let lock = OSAllocatedUnfairLock()
    private let settingsPath: String
    /// The core gives each change out once, so it is kept here until it is on the disk.
    private var unsaved: String?
    /// What to say about the settings file as it was read at start, if anything.
    let startNotice: StartNotice?

    init(settingsPath: String) {
        self.settingsPath = settingsPath
        var problem: UnsafeMutablePointer<CChar>?
        handle = vk_open(settingsPath, &problem)
        startNotice = StartNotice(opened: vk_opened(handle), detail: Core.take(problem))
    }

    // MARK: Typing

    func key(_ press: KeyPress) -> KeyResult {
        lock.withLock {
            KeyResult(vk_key(handle, UInt32(press.kind), press.char, UInt32(press.mods)))
        }
    }

    func modifiers(_ mods: Int) -> KeyResult {
        lock.withLock { KeyResult(vk_modifiers(handle, UInt32(mods))) }
    }

    func jump() {
        lock.withLock { vk_jump(handle) }
    }

    func switchApp(_ app: AppInfo) -> Bool {
        lock.withLock { vk_app(handle, app.id, app.isBrowser) }
    }

    var outputRule: OutputRule {
        let rule = lock.withLock { vk_output(handle) }
        return OutputRule(method: .init(rawValue: rule.method) ?? .backspace, delay: rule.delay_ms * 1000)
    }

    var vietnamese: Bool {
        get { lock.withLock { vk_vietnamese(handle) } }
        set { lock.withLock { vk_set_vietnamese(handle, newValue) } }
    }

    // MARK: Settings

    func get(_ path: [String]) -> Any? {
        guard let json = lock.withLock({ Core.take(vk_get(handle, JSON.text(path))) }) else { return nil }
        return JSON.value(json)
    }

    func set(_ path: [String], _ value: Any) throws {
        try check(lock.withLock { Core.take(vk_set(handle, JSON.text(path), JSON.text(value))) })
    }

    /// Writes every setting to a file of the user's choice.
    func export(to path: String) throws {
        guard let text = lock.withLock({ Core.take(vk_get(handle, "[]")) }) else {
            throw CoreError(errorDescription: "Không đọc được cài đặt.")
        }
        // Not `vk_write`, whose second file could replace one of the user's in this folder.
        try Data(text.utf8).write(to: URL(fileURLWithPath: path), options: .atomic)
    }

    /// Replaces every setting with those of an exported file. Returns whether some were left out,
    /// being from a newer version.
    func importSettings(_ settings: Any) throws -> Bool {
        let (problem, skipped) = lock.withLock {
            var skipped = false
            let problem = Core.take(vk_import_settings(handle, JSON.text(settings), &skipped))
            return (problem, skipped)
        }
        try check(problem)
        return skipped
    }

    func importMacros(_ content: String) -> Int {
        Int(lock.withLock { vk_import_macros(handle, content) })
    }

    /// Writes outside the lock, so a slow disk never holds up a key. Only for the main thread.
    func save() throws {
        unsaved = lock.withLock { Core.take(vk_take_unsaved(handle)) } ?? unsaved
        guard let text = unsaved else { return }
        try check(Core.take(vk_write(settingsPath, text)))
        unsaved = nil
    }

    private func check(_ problem: String?) throws {
        if let problem { throw CoreError(errorDescription: problem) }
    }

    private static func take(_ string: UnsafeMutablePointer<CChar>?) -> String? {
        guard let string else { return nil }
        defer { vk_free(string) }
        return String(cString: string)
    }
}

enum JSON {
    static func text(_ value: Any) -> String {
        let data = try? JSONSerialization.data(withJSONObject: value, options: .fragmentsAllowed)
        return data.flatMap { String(data: $0, encoding: .utf8) } ?? "null"
    }

    static func value(_ text: String) -> Any? {
        try? JSONSerialization.jsonObject(with: Data(text.utf8), options: .fragmentsAllowed)
    }
}
