import AppKit
import UniformTypeIdentifiers

/// Settings written to a file of the user's choice and read back from one.
enum Backup {
    /// The settings window and Windows stop at the same size.
    private static let largest = 16 << 20

    static let skippedMessage = "Một số thiết lập không đọc được nên được bỏ qua."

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
            data = try FileHandle(forReadingFrom: file).read(upToCount: largest + 1) ?? Data()
        } catch {
            throw CoreError(errorDescription: "Không đọc được tệp: \(error.localizedDescription)")
        }
        guard data.count <= largest else { throw CoreError(errorDescription: "Tệp này quá lớn để đọc.") }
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
            Alert.show("Chưa xuất được cài đặt", error.localizedDescription)
        }
    }

    static func restore(_ core: Core, then changed: () -> Void) {
        let panel = NSOpenPanel()
        panel.message = "Chọn tệp cài đặt đã xuất từ \(appName)"
        guard let file = pick(panel) else { return }
        do {
            let settings = try read(file)
            guard confirmsReplacing() else { return }
            let skipped = try core.importSettings(settings)
            changed()
            if skipped { Alert.show("Đã nhập cài đặt", skippedMessage) }
        } catch {
            Alert.show("Chưa nhập được cài đặt", error.localizedDescription)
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
        alert.messageText = "Thay toàn bộ cài đặt hiện tại?"
        alert.informativeText = "Gõ tắt và thiết lập ứng dụng đang có sẽ mất. Hãy xuất ra tệp trước nếu bạn muốn giữ lại."
        // AppKit gives Escape only to a button named "Cancel". Return presses neither.
        alert.addButton(withTitle: "Huỷ").keyEquivalent = "\u{1b}"
        alert.addButton(withTitle: "Thay")
        NSApp.activate(ignoringOtherApps: true)
        return alert.runModal() == .alertSecondButtonReturn
    }
}
