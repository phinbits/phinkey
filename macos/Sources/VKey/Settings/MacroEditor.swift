import SwiftUI

struct Macro: Identifiable, Equatable {
    var key: String
    var text: String
    var id: String { key }

    /// Case and marks don't matter to the search, so "dien" finds "điện".
    static func list(_ macros: [String: String], matching search: String) -> [Macro] {
        let wanted = plain(search)
        return macros.map { Macro(key: $0.key, text: $0.value) }
            .filter { wanted.isEmpty || plain($0.key).contains(wanted) || plain($0.text).contains(wanted) }
            .sorted { $0.key < $1.key }
    }

    /// `đ` is a letter of its own, not a `d` with a mark, so it has to be replaced.
    private static func plain(_ text: String) -> String {
        text.folding(options: [.caseInsensitive, .diacriticInsensitive], locale: nil).replacingOccurrences(of: "đ", with: "d")
    }

    /// Why this can't be saved, or nil. Empty fields need no words: they are plain to see.
    func problem(original: Macro, taken: Set<String>) -> String? {
        // A macro runs when a space is typed, so its name can't hold one.
        if key.contains(where: \.isWhitespace) { return "Từ viết tắt không được có dấu cách." }
        if key != original.key, taken.contains(key) { return "“\(key)” đã có trong danh sách." }
        return key.isEmpty || text.isEmpty ? "" : nil
    }
}

/// Adds a macro, or changes the one it is given.
struct MacroEditor: View {
    let original: Macro
    let taken: Set<String>
    let onSave: (Macro) -> Void
    @State private var macro: Macro
    @Environment(\.dismiss) private var dismiss

    init(original: Macro, taken: Set<String>, onSave: @escaping (Macro) -> Void) {
        (self.original, self.taken, self.onSave) = (original, taken, onSave)
        _macro = State(initialValue: original)
    }

    var body: some View {
        let problem = macro.problem(original: original, taken: taken)
        VStack(alignment: .leading, spacing: 12) {
            Heading(original.key.isEmpty ? "Thêm gõ tắt" : "Sửa “\(original.key)”")
            field("Viết tắt") { TextField("Viết tắt", text: $macro.key, prompt: Text("vn")).textFieldStyle(.roundedBorder).frame(width: 160) }
            field("Nội dung") {
                // The bordered style keeps the field at one line, so the border is drawn here.
                TextField("Nội dung", text: $macro.text, prompt: Text("Việt Nam"), axis: .vertical)
                    .textFieldStyle(.plain).lineLimit(3, reservesSpace: true).padding(6)
                    .background(Color(nsColor: .textBackgroundColor), in: RoundedRectangle(cornerRadius: 5))
                    .overlay(RoundedRectangle(cornerRadius: 5).strokeBorder(.tertiary))
            }
            HStack {
                Text(problem ?? "").font(.callout).foregroundStyle(.red)
                Spacer()
                Button("Huỷ") { dismiss() }.keyboardShortcut(.cancelAction)
                Button("Lưu", action: save).keyboardShortcut(.defaultAction).disabled(problem != nil)
            }
        }
        .padding(20)
        .frame(width: 440)
    }

    private func field(_ title: String, @ViewBuilder content: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title).font(.callout).foregroundStyle(.secondary)
            content().labelsHidden()
        }
    }

    private func save() {
        onSave(macro)
        dismiss()
    }
}
