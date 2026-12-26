import SwiftUI

/// A copy of the settings for the window. Every change goes to the agent, which owns the file. The menu
/// and typing change settings too, so the copy is renewed every second.
final class SettingsModel: ObservableObject {
    @Published private(set) var root: [String: Any] = [:]
    @Published private(set) var problem = ""
    @Published private(set) var isTrusted = true

    private let client = SettingsClient()
    private var timer: Timer?

    init() {
        reload()
        timer = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in self?.renew() }
    }

    func reload() {
        attempt(fetch)
    }

    private func renew() {
        do { try fetch() } catch { problem = error.localizedDescription }
    }

    /// Publishing the same values would redraw the window every second.
    private func fetch() throws {
        let settings = try client.call("get") as? [String: Any] ?? [:]
        if !(settings as NSDictionary).isEqual(to: root) { root = settings }
        let status = try client.call("status") as? [String: Any] ?? [:]
        let next = (status["trusted"] as? Bool ?? true, status["problem"] as? String ?? "")
        if next != (isTrusted, problem) { (isTrusted, problem) = next }
    }

    func value<T>(_ path: String..., default fallback: T) -> T { read(path) ?? fallback }

    private func read<T>(_ path: [String]) -> T? {
        path.reduce(root as Any?) { ($0 as? [String: Any])?[$1] } as? T
    }

    var method: String { value("method", default: "vni") }

    /// For all apps or for one of them. The Telex options are hidden from everyone else.
    var usesTelex: Bool {
        method == "telex" || value("apps", default: [String: [String: Any]]()).values.contains { $0["method"] as? String == "telex" }
    }

    func set(_ path: [String], _ value: Any) {
        attempt { try client.call("set", path: path, value: value) }
        reload()
    }

    func binding<T>(_ path: String..., default fallback: T) -> Binding<T> {
        Binding(
            get: { self.read(path) ?? fallback },
            set: { self.set(path, $0) })
    }

    func importMacros(from url: URL) {
        attempt {
            let count = try client.call("import_macros", value: String(contentsOf: url, encoding: .utf8)) as? Int ?? 0
            show(count == 0 ? "Không tìm thấy gõ tắt nào trong tệp này." : "Đã nhập \(count) gõ tắt.")
        }
        reload()
    }

    func askForPermission() {
        attempt { try client.call("ask_permission") }
    }

    func attempt(_ work: () throws -> Void) {
        do { try work() } catch { show(error.localizedDescription) }
    }

    private func show(_ message: String) {
        let alert = NSAlert()
        alert.messageText = message
        if let window = NSApp.keyWindow ?? NSApp.windows.first { alert.beginSheetModal(for: window) } else { alert.runModal() }
    }
}
