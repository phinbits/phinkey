import SwiftUI

/// What most people set: the main choices on top, then the options, then the icon.
struct GeneralPage: View {
    @ObservedObject var model: SettingsModel
    @State private var isDesigningIcon = false
    @State private var sample = ""

    private var isTelex: Bool { model.method == "telex" }

    var body: some View {
        VStack(alignment: .leading, spacing: 20) {
            VStack(alignment: .leading, spacing: 10) { method }
            Columns { typing } right: { SpellingOptions(model: model) }
            VStack(alignment: .leading, spacing: 10) { system }
            icon
            VStack(alignment: .leading, spacing: 10) { trial }
        }
        .padding(20)
    }

    @ViewBuilder private var method: some View {
        Heading("Cách gõ")
        Card {
            CardRow("Kiểu gõ") { MethodPicker(model: model) }
            Divider()
            CardRow {
                HotkeyField(hotkey: model.binding("switch_hotkey", default: ""))
            } name: {
                Text("Chuyển Việt – Anh").help("Bấm vào biểu tượng trên thanh menu cũng chuyển được.")
            }
            Divider()
            CardRow {
                HotkeyField(hotkey: model.binding("undo_hotkey", default: ""), allowsEscape: true)
            } name: {
                Text("Khôi phục từ đang gõ").help("Trả lại các phím đã gõ. Chỉ dùng riêng Ctrl, Option hoặc Command cũng được.")
            }
        }
    }

    @ViewBuilder private var system: some View {
        Heading("Hệ thống")
        Columns {
            Check("Khởi động cùng máy", isOn: model.binding("start_at_login", default: false))
            Check("Hiện ổ khoá khi bàn phím bị khoá", isOn: model.binding("lock_badge", default: true))
                .help("Ứng dụng khác khoá bàn phím khi bạn nhập mật khẩu. Lúc đó \(appName) không gõ được, dù có hiện ổ khoá hay không.")
        } right: {
            Check("Âm thanh khi chuyển ngôn ngữ", isOn: model.binding("switch_sound", default: false))
        }
    }

    @ViewBuilder private var typing: some View {
        Heading("Khi gõ")
        Check("Đặt dấu tự do", isOn: model.binding("free_marking", default: true))
            .help("\(isTelex ? "nguoiwf" : "nguoi72") ra người.")
        Check("Tự viết hoa đầu câu", isOn: model.binding("auto_capital", default: false))
        Check("Tự chuyển sang tiếng Việt", isOn: model.binding("auto_switch", default: false))
            .help(
                "Khi gõ \(isTelex ? "vieetj" : "vie6t5") mà đang để tiếng Anh, từ vừa gõ được sửa luôn. Phím tắt khôi phục trả lại cả từ và tiếng Anh.")
    }

    /// A place to try the settings above without leaving the window.
    @ViewBuilder private var trial: some View {
        Heading("Gõ thử")
        TextField("Gõ thử", text: $sample, prompt: Text("Ví dụ: \(isTelex ? "tieengs vieetj" : "tie6ng1 vie6t5")"))
            .textFieldStyle(.roundedBorder).controlSize(.large).labelsHidden()
    }

    private var icon: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Heading("Biểu tượng trên thanh menu")
                Spacer()
                Button("Tuỳ chỉnh…") { isDesigningIcon = true }
            }
            PresetStrip(model: model)
        }
        .sheet(isPresented: $isDesigningIcon) { IconDesigner(model: model) }
    }
}

/// Everything that needs the spelling check sits under it and is dimmed while it is off.
private struct SpellingOptions: View {
    @ObservedObject var model: SettingsModel

    private var isOn: Bool { model.value("spell_check", default: true) }
    private var restores: Bool { model.value("restore_misspelt", default: false) }

    var body: some View {
        Heading("Chính tả")
        Check("Kiểm tra chính tả", isOn: model.binding("spell_check", default: true))
            .help("\(model.method == "telex" ? "class" : "mp3, web3") được giữ nguyên.")
        VStack(alignment: .leading, spacing: 10) {
            Check("Tự động khôi phục với từ sai", isOn: model.binding("restore_misspelt", default: false))
                .help("Gõ xong một từ không phải tiếng Việt thì trả lại đúng các phím đã gõ.")
            if model.usesTelex {
                Check("Cả từ tiếng Anh hay gặp", isOn: model.binding("restore_english", default: false))
                    .help("Với Telex: test, office được giữ nguyên.")
                    .disabled(!restores)
                    .padding(.leading, 20)
            }
            Check("Cho phép phụ âm đầu ngoại lai", isOn: model.binding("foreign_initials", default: false))
                .help("Như dzô, krông, fá.")
        }
        .disabled(!isOn)
        .padding(.leading, 20)
    }
}
