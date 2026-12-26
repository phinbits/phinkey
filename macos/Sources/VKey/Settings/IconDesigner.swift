import SwiftUI
import UniformTypeIdentifiers

/// The user's own icon, one for each language. Every change shows in the menu bar at once.
struct IconDesigner: View {
    @ObservedObject var model: SettingsModel
    @State private var mode = IconMode.vietnamese
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(spacing: 0) {
            Form {
                HStack(spacing: 12) {
                    ForEach(IconMode.allCases, id: \.self) { each in
                        ModeCard(mode: each, style: model.icon(each), isSelected: each == mode) { mode = each }
                    }
                }
                .padding(.vertical, 4)
                IconEditor(mode: mode, style: style)
            }
            .formStyle(.grouped)
            .fixedSize(horizontal: false, vertical: true)
            HStack {
                Spacer()
                Button("Xong") { dismiss() }.keyboardShortcut(.defaultAction)
            }
            .padding([.horizontal, .bottom], 20)
        }
        .frame(width: 560)
    }

    private var style: Binding<IconStyle> {
        Binding(
            get: { model.icon(mode) },
            // The text field also sets its text when it only gains or loses the focus.
            set: { if $0 != model.icon(mode) { model.set(["icon", mode.rawValue], $0.json) } })
    }
}

extension SettingsModel {
    func icon(_ mode: IconMode) -> IconStyle { IconStyle(value("icon", mode.rawValue, default: [String: Any]())) }
}

enum IconMode: String, CaseIterable {
    case vietnamese, english

    var title: String { self == .vietnamese ? "Tiếng Việt" : "Tiếng Anh" }

    /// What a kind starts from, because each kind reads `value` differently.
    func start(_ kind: String) -> String {
        switch (kind, self) {
        case ("symbol", .vietnamese): "star.fill"
        case ("symbol", .english): "globe"
        case (_, .vietnamese): "V"
        case (_, .english): "E"
        }
    }
}

/// The rows stay the same whatever is chosen; one that has no effect is only dimmed.
private struct IconEditor: View {
    let mode: IconMode
    @Binding var style: IconStyle

    var body: some View {
        Picker("Hiển thị", selection: kind) {
            Text("Chữ").tag("text")
            Text("Ký hiệu").tag("symbol")
            Text("Ảnh").tag("image")
        }
        .pickerStyle(.segmented)
        LabeledContent(["symbol": "Ký hiệu", "image": "Tệp"][style.kind] ?? "Chữ") {
            content.frame(width: 200, height: 24, alignment: .trailing)
        }
        Picker("Khung", selection: $style.shape) {
            Text("Không").tag(IconStyle.Shape.none)
            Text("Viền").tag(IconStyle.Shape.outline)
            Text("Đặc").tag(IconStyle.Shape.filled)
        }
        .pickerStyle(.segmented)
        ColourRow(title: "Màu", hex: $style.foreground, automatic: "").disabled(style.kind == "image")
        ColourRow(title: "Màu nền", hex: $style.background, automatic: IconStyle.automatic).disabled(style.shape != .filled)
    }

    @ViewBuilder private var content: some View {
        switch style.kind {
        case "image": Button((style.value as NSString).lastPathComponent, action: chooseImage).lineLimit(1)
        case "symbol": SymbolPicker(name: $style.value)
        default: TextField("Chữ", text: $style.value).labelsHidden().textFieldStyle(.roundedBorder).frame(width: 96)
        }
    }

    private var kind: Binding<String> {
        Binding(
            get: { style.kind },
            set: { kind in
                if kind == "image" { return chooseImage() }
                var next = style
                (next.kind, next.value) = (kind, mode.start(kind))
                style = next
            })
    }

    private func chooseImage() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.image]
        guard panel.runModal() == .OK, let path = panel.url?.path else { return }
        var next = style
        (next.kind, next.value) = ("image", path)
        style = next
    }
}
