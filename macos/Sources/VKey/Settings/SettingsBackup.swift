import AppKit
import UniformTypeIdentifiers

/// Saves all settings to a file the user keeps, and puts such a file back.
extension SettingsModel {
    func exportSettings() {
        let panel = NSSavePanel()
        panel.nameFieldStringValue = "Cài đặt \(appName).json"
        panel.allowedContentTypes = [.json]
        guard panel.runModal() == .OK, let url = panel.url else { return }
        reload()
        attempt {
            let options: JSONSerialization.WritingOptions = [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes]
            try JSONSerialization.data(withJSONObject: root, options: options).write(to: url, options: .atomic)
        }
    }

    func importSettings() {
        let panel = NSOpenPanel()
        panel.message = "Chọn tệp cài đặt đã xuất từ \(appName)"
        panel.allowedContentTypes = [.json]
        guard panel.runModal() == .OK, let url = panel.url else { return }
        attempt {
            // The core gives what is missing its default, so a file of another kind would reset everything.
            guard let settings = JSON.value(String(decoding: try Data(contentsOf: url), as: UTF8.self)) as? [String: Any],
                settings["macros"] is [String: Any]
            else { throw CoreError(errorDescription: "Tệp này không phải là cài đặt của \(appName).") }
            if confirmReplacing() { set([], settings) }
        }
    }

    private func confirmReplacing() -> Bool {
        let alert = NSAlert()
        alert.messageText = "Thay toàn bộ cài đặt hiện tại?"
        alert.informativeText = "Gõ tắt và thiết lập ứng dụng đang có sẽ mất. Hãy xuất ra tệp trước nếu bạn muốn giữ lại."
        alert.addButton(withTitle: "Thay")
        alert.addButton(withTitle: "Huỷ")
        return alert.runModal() == .alertFirstButtonReturn
    }
}
