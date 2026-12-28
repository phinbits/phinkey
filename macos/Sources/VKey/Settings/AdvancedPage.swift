import SwiftUI

/// What few people need, and what is done once.
struct AdvancedPage: View {
    @ObservedObject var model: SettingsModel

    var body: some View {
        VStack(alignment: .leading, spacing: 20) {
            Columns { switching } right: {
                tone
                if model.usesTelex { telex }
            }
            VStack(alignment: .leading, spacing: 10) { data }
        }
        .padding(20)
    }

    @ViewBuilder private var switching: some View {
        Heading("Chuyển ngôn ngữ")
        Card {
            CardRow("Phím tắt thứ hai") { HotkeyField(hotkey: model.binding("switch_hotkey_2", default: "")) }
            Divider()
            CardRow("Ngôn ngữ ban đầu") {
                Picker("Ngôn ngữ ban đầu", selection: model.binding("start_vietnamese", default: true)) {
                    Text("Tiếng Việt").tag(true)
                    Text("Tiếng Anh").tag(false)
                }
                .labelsHidden().fixedSize()
            }
            .help("Dùng khi đăng nhập và trong ứng dụng bạn chưa gõ lần nào.")
        }
    }

    @ViewBuilder private var tone: some View {
        Heading("Đặt dấu")
        Card {
            CardRow("Vị trí dấu") {
                Picker("Vị trí dấu", selection: model.binding("modern_tone", default: true)) {
                    Text("hoà, thuý").tag(true)
                    Text("hòa, thúy").tag(false)
                }
                .pickerStyle(.segmented).labelsHidden().fixedSize()
            }
        }
    }

    @ViewBuilder private var telex: some View {
        Heading("Telex").padding(.top, 10)
        Check("Phím w ra ư", isOn: model.binding("telex_w", default: true))
        Check("Phím [ và ] ra ơ và ư", isOn: model.binding("telex_brackets", default: false))
    }

    @ViewBuilder private var data: some View {
        Heading("Dữ liệu")
        Card {
            CardRow {
                Button("Xuất…") { model.exportSettings() }
                Button("Nhập…") { model.importSettings() }
            } name: {
                Explained("Cài đặt của \(appName)", "Giữ lại hoặc mang sang máy khác.")
            }
            Divider()
            CardRow {
                Button("Hiện trong Finder") { NSWorkspace.shared.activateFileViewerSelecting([Log.file]) }
                    .disabled(!model.value("debug_log", default: false) && !FileManager.default.fileExists(atPath: Log.file.path))
            } name: {
                Check("Ghi nhật ký để tìm lỗi", "Không ghi nội dung bạn gõ.", isOn: model.binding("debug_log", default: false))
            }
        }
    }
}
