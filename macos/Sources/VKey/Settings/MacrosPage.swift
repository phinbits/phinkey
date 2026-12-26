import SwiftUI

struct MacrosPage: View {
    @ObservedObject var model: SettingsModel
    @State private var selection: String?
    @State private var search = ""
    @State private var editing: Macro?
    @State private var deleting: String?

    private var macros: [String: String] { model.value("macros", default: [:]) }

    var body: some View {
        let rows = Macro.list(macros, matching: search)
        VStack(alignment: .leading, spacing: 12) {
            Columns {
                Check("Bật gõ tắt", isOn: model.binding("macros_enabled", default: true))
                    .help("Gõ từ viết tắt rồi gõ dấu cách hoặc dấu câu để ra nội dung đầy đủ.")
            } right: {
                Check("Vẫn gõ tắt khi tắt tiếng Việt", isOn: model.binding("macros_in_english", default: true))
                    .disabled(!model.value("macros_enabled", default: true))
            }
            TextField("Tìm", text: $search, prompt: Text("Tìm từ viết tắt hoặc nội dung")).textFieldStyle(.roundedBorder)
            table(rows)
            footer
        }
        .padding(20)
        .sheet(item: $editing) { macro in
            MacroEditor(original: macro, taken: Set(macros.keys)) { save($0, replacing: macro.key) }
        }
        .confirmationDialog(
            "Xoá gõ tắt “\(deleting ?? "")”?", isPresented: Binding(get: { deleting != nil }, set: { if !$0 { deleting = nil } }),
            presenting: deleting
        ) { key in
            Button("Xoá", role: .destructive) { delete(key) }
            Button("Huỷ", role: .cancel) {}
        }
    }

    private func table(_ rows: [Macro]) -> some View {
        Table(rows, selection: $selection) {
            TableColumn("Viết tắt", value: \.key).width(140)
            TableColumn("Nội dung") { Text($0.text.replacingOccurrences(of: "\n", with: " ⏎ ")).lineLimit(1).help($0.text) }
        }
        .contextMenu(forSelectionType: String.self) { keys in
            if let key = keys.first {
                Button("Sửa…") { edit(key) }
                Button("Xoá") { deleting = key }
            }
        } primaryAction: { keys in
            keys.first.map(edit)
        }
        .tableStyle(.bordered(alternatesRowBackgrounds: false))
        // The height of the whole list, so that searching doesn't resize the window.
        .tableHeight(rows: macros.count, of: 24)
        .placeholder(macros.isEmpty ? "Chưa có gõ tắt nào.\nBấm + để thêm." : "Không tìm thấy.", isShown: rows.isEmpty)
        .onChange(of: search) { _ in selection = nil }
    }

    private var footer: some View {
        HStack {
            Button { editing = Macro(key: "", text: "") } label: { Image(systemName: "plus").frame(width: 12, height: 14) }
                .help("Thêm gõ tắt").accessibilityLabel("Thêm gõ tắt")
            Button { deleting = selection } label: { Image(systemName: "minus").frame(width: 12, height: 14) }
                .help("Xoá").accessibilityLabel("Xoá").disabled(selection == nil)
            Button("Sửa…") { selection.map(edit) }.disabled(selection == nil)
            Spacer()
            Button("Nhập từ tệp…", action: importFile)
        }
    }

    private func edit(_ key: String) { editing = Macro(key: key, text: macros[key] ?? "") }

    private func save(_ macro: Macro, replacing old: String) {
        model.set(["macros", macro.key], macro.text)
        // Saving can fail, and then the old one must stay.
        if !old.isEmpty, old != macro.key, macros[macro.key] == macro.text { model.set(["macros", old], NSNull()) }
        (search, selection) = ("", macro.key)
    }

    private func delete(_ key: String) {
        selection = nil
        model.set(["macros", key], NSNull())
    }

    private func importFile() {
        let panel = NSOpenPanel()
        panel.message = "Chọn tệp gõ tắt của EVKey hoặc UniKey"
        if panel.runModal() == .OK, let url = panel.url { model.importMacros(from: url) }
    }
}
