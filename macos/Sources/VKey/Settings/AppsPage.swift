import SwiftUI

struct AppsPage: View {
    @ObservedObject var model: SettingsModel
    @State private var selection: String?
    @State private var showsRemembered = false
    /// Apps changed while the page is open stay listed, even when nothing of their own is left.
    @State private var touched: Set<String> = []
    @State private var open: String?

    private var apps: [String: Any] { model.value("apps", default: [:]) }

    private var customised: Set<String> {
        touched.union(apps.filter { AppRule.isCustomised($0.value) }.keys).intersection(apps.keys)
    }

    var body: some View {
        let customised = customised
        let rows = apps.keys.filter { showsRemembered || customised.contains($0) }.map(AppRow.init).sorted(by: AppRow.inOrder)
        VStack(alignment: .leading, spacing: 12) {
            Check(
                "Nhớ ngôn ngữ của từng ứng dụng", "Quay lại ứng dụng nào thì dùng lại ngôn ngữ đã gõ lần trước ở đó.",
                isOn: model.binding("per_app_memory", default: true))
            table(rows)
            footer(remembered: apps.count - customised.count)
        }
        .padding(20)
    }

    private func table(_ rows: [AppRow]) -> some View {
        Table(rows, selection: $selection) {
            TableColumn("Ứng dụng") { AppLabel(row: $0, note: AppRule.note(apps[$0.id])) }
            TableColumn("Ngôn ngữ") { AppLanguagePicker(model: model, id: $0.id) { touched.insert($0) } }.width(190)
            TableColumn("Tuỳ chọn") { row in
                Button { edit(row.id) } label: { Image(systemName: "ellipsis") }
                    .help("Tuỳ chọn riêng cho \(row.name)")
                    .accessibilityLabel("Tuỳ chọn riêng cho \(row.name)")
                    .popover(isPresented: isOpen(row.id), arrowEdge: .bottom) { AppOptions(model: model, row: row) }
            }.width(64)
        }
        .tableStyle(.bordered(alternatesRowBackgrounds: false))
        .tableHeight(rows: rows.count, of: 28)
        .placeholder("Chưa có ứng dụng nào có thiết lập riêng.\nBấm + để thêm.", isShown: rows.isEmpty)
    }

    private func footer(remembered: Int) -> some View {
        HStack {
            Button(action: add) { Image(systemName: "plus").frame(width: 12, height: 14) }
                .help("Thêm ứng dụng").accessibilityLabel("Thêm ứng dụng")
            Button(action: remove) { Image(systemName: "minus").frame(width: 12, height: 14) }
                .help("Xoá").accessibilityLabel("Xoá").disabled(selection == nil)
            Spacer()
            if remembered > 0 {
                Button(showsRemembered ? "Ẩn ứng dụng đã nhớ" : "Hiện \(remembered) ứng dụng đã nhớ", action: toggleRemembered)
                    .buttonStyle(.link)
            }
        }
    }

    private func isOpen(_ id: String) -> Binding<Bool> {
        Binding(get: { open == id }, set: { if !$0, open == id { open = nil } })
    }

    private func edit(_ id: String) {
        touched.insert(id)
        open = id
    }

    private func toggleRemembered() {
        showsRemembered.toggle()
        (touched, selection) = ([], nil)
    }

    private func add() {
        let panel = NSOpenPanel()
        panel.directoryURL = URL(fileURLWithPath: "/Applications")
        panel.allowedContentTypes = [.application]
        panel.prompt = "Thêm"
        guard panel.runModal() == .OK, let id = panel.url.flatMap(Bundle.init(url:))?.bundleIdentifier?.lowercased() else { return }
        // An app that is already listed keeps its settings.
        if model.value("apps", id, default: [String: Any]()).isEmpty { model.set(["apps", id], ["vietnamese": true, "pinned": true]) }
        touched.insert(id)
        selection = id
    }

    private func remove() {
        guard let id = selection else { return }
        selection = nil
        touched.remove(id)
        model.set(["apps", id], NSNull())
    }
}
