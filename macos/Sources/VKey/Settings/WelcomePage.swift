import SwiftUI

/// Shown at the first start: what macOS needs, the typing method, and a place to try it.
struct WelcomePage: View {
    @ObservedObject var model: SettingsModel
    @State private var sample = ""

    var body: some View {
        VStack(spacing: 0) {
            Form {
                Section("1. Cho phép \(appName) gõ") {
                    LabeledContent {
                        if model.isTrusted {
                            Label("Đã cho phép", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
                        } else {
                            Button("Cấp quyền…") { model.askForPermission() }
                        }
                    } label: {
                        Explained("Quyền Trợ năng", "Bật \(appName) trong Cài đặt hệ thống, mục Quyền riêng tư & Bảo mật, Trợ năng.")
                    }
                }
                Section("2. Chọn kiểu gõ") {
                    LabeledContent("Kiểu gõ") { MethodPicker(model: model) }
                }
                Section("3. Gõ thử") {
                    TextField("Gõ thử", text: $sample, prompt: Text(model.method == "telex" ? "tieengs vieetj" : "tie6ng1 vie6t5"))
                        .labelsHidden().disabled(!model.isTrusted)
                    Text("Nhấn Ctrl + Shift hoặc bấm biểu tượng V trên thanh menu để chuyển tiếng Việt và tiếng Anh.")
                        .font(.callout).foregroundStyle(.secondary)
                }
            }
            .formStyle(.grouped)
            .fixedSize(horizontal: false, vertical: true)
            Button("Bắt đầu dùng", action: finish).keyboardShortcut(.defaultAction).padding(.bottom, 20)
        }
        .frame(width: 520)
    }

    /// Saving any setting writes the file, and that is how VKey knows the first start is over.
    private func finish() {
        model.set(["method"], model.method)
        NSApp.terminate(nil)
    }
}
