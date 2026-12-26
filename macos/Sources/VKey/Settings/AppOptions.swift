import SwiftUI

/// What an app can have of its own besides the language. Every change applies at once.
struct AppOptions: View {
    @ObservedObject var model: SettingsModel
    let row: AppRow

    private var capitalises: Bool { model.value("auto_capital", default: false) }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Heading(row.name)
            Card {
                CardRow("Kiểu gõ") {
                    Picker("Kiểu gõ", selection: method) {
                        Text("Như cài đặt chung").tag("")
                        Text("VNI").tag("vni")
                        Text("Telex").tag("telex")
                    }
                    .labelsHidden().fixedSize()
                }
                Divider()
                CardRow {
                } name: {
                    Check(
                        "Không tự viết hoa", capitalises ? "" : "Cần bật “Tự viết hoa đầu câu” ở trang Chung.",
                        isOn: rule("no_capitals", false)
                    )
                    .disabled(!capitalises)
                }
                Divider()
                CardRow {
                    Picker("Cách ghi chữ", selection: rule("output", "auto")) {
                        Text("Tự động").tag("auto")
                        Text("Xoá lùi rồi ghi").tag("backspace")
                        Text("Sửa lỗi trình duyệt").tag("guard")
                        Text("Bôi đen rồi ghi đè").tag("select")
                    }
                    .labelsHidden().fixedSize()
                } name: {
                    Explained("Cách ghi chữ", "Chỉ đổi khi bị mất hoặc lặp chữ.")
                }
                Divider()
                CardRow("Nghỉ giữa các phím") {
                    TextField("Nghỉ giữa các phím", value: rule("delay_ms", 0), format: .number)
                        .labelsHidden().textFieldStyle(.roundedBorder).multilineTextAlignment(.trailing).frame(width: 52)
                    Text("ms")
                }
            }
        }
        .padding(16)
        .frame(width: 420)
        .fixedSize(horizontal: false, vertical: true)
    }

    /// Empty stands for no method of its own.
    private var method: Binding<String> {
        let own = rule("method", "")
        return Binding(
            get: { own.wrappedValue },
            set: { model.set(["apps", row.id, "method"], $0.isEmpty ? NSNull() : $0) })
    }

    private func rule<T>(_ key: String, _ fallback: T) -> Binding<T> {
        model.binding("apps", row.id, key, default: fallback)
    }
}
