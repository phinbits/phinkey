import AppKit
import UniformTypeIdentifiers

/// Settings written to a file of the user's choice and read back from one.
enum Backup {
    /// The core gives what is missing its default, so a file of another kind would reset everything.
    static func checked(_ settings: Any?) throws -> [String: Any] {
        guard let settings = settings as? [String: Any], settings["macros"] is [String: Any] else {
            throw CoreError(errorDescription: "Tệp này không phải là cài đặt của \(appName).")
        }
        return settings
    }

    static func read(_ file: URL) throws -> [String: Any] {
        let data: Data
        do {
            data = try Data(contentsOf: file)
        } catch {
            throw CoreError(errorDescription: "Không đọc được tệp: \(error.localizedDescription)")
        }
        // Reads UTF-8 and UTF-16, with or without a byte order mark.
        return try checked(try? JSONSerialization.jsonObject(with: data))
    }

    static func export(_ core: Core) {
        let panel = NSSavePanel()
        panel.nameFieldStringValue = "Cài đặt \(appName).json"
        guard let file = pick(panel) else { return }
        do {
            try core.export(to: file.path)
        } catch {
            Alert.show(appName, "Chưa xuất được cài đặt: \(error.localizedDescription)")
        }
    }

    static func restore(_ core: Core, then changed: () -> Void) {
        let panel = NSOpenPanel()
        panel.message = "Chọn tệp cài đặt đã xuất từ \(appName)"
        guard let file = pick(panel) else { return }
        do {
            let settings = try read(file)
            guard confirmsReplacing() else { return }
            try core.set([], settings)
            changed()
        } catch {
            Alert.show(appName, error.localizedDescription)
        }
    }

    /// Nil when cancelled, or while another of our panels or alerts is open.
    private static func pick(_ panel: NSSavePanel) -> URL? {
        guard NSApp.modalWindow == nil else { return nil }
        panel.allowedContentTypes = [.json]
        // We are never the app in front, so the panel would open behind it.
        NSApp.activate(ignoringOtherApps: true)
        return panel.runModal() == .OK ? panel.url : nil
    }

    private static func confirmsReplacing() -> Bool {
        let alert = NSAlert()
        alert.alertStyle = .warning
        alert.messageText = "Thay toàn bộ cài đặt hiện tại? Gõ tắt và thiết lập ứng dụng đang có sẽ mất. Hãy xuất ra tệp trước nếu bạn muốn giữ lại."
        // The first button is the one Return presses.
        alert.addButton(withTitle: "Huỷ")
        alert.addButton(withTitle: "Thay")
        NSApp.activate(ignoringOtherApps: true)
        return alert.runModal() == .alertSecondButtonReturn
    }
}
