import SwiftUI

/// Common symbols to click, and a field for any other SF Symbol.
struct SymbolPicker: View {
    @Binding var name: String
    @State private var isOpen = false
    @State private var other = ""

    private static let common = [
        "v.square.fill", "v.square", "v.circle.fill", "v.circle", "e.square.fill", "e.square", "e.circle.fill", "e.circle",
        "star.fill", "star", "flag.fill", "flag", "globe", "globe.asia.australia.fill", "character.bubble.fill", "character.bubble",
        "keyboard.fill", "keyboard", "textformat", "pencil", "heart.fill", "leaf.fill", "bolt.fill", "moon.fill",
    ]

    var body: some View {
        Button { isOpen = true } label: {
            HStack(spacing: 4) {
                Image(systemName: name)
                Image(systemName: "chevron.down").font(.caption)
            }
        }
        .help(name)
        .accessibilityLabel("Chọn ký hiệu")
        .popover(isPresented: $isOpen, arrowEdge: .bottom) { choices }
    }

    private var choices: some View {
        VStack(alignment: .leading, spacing: 12) {
            LazyVGrid(columns: Array(repeating: GridItem(.fixed(32), spacing: 4), count: 8), spacing: 4) {
                ForEach(SymbolPicker.common, id: \.self) { symbol in
                    Button { choose(symbol) } label: {
                        Image(systemName: symbol).font(.system(size: 16)).frame(width: 32, height: 32)
                            .background(symbol == name ? Color.accentColor.opacity(0.3) : .clear, in: RoundedRectangle(cornerRadius: 6))
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .help(symbol)
                    .accessibilityLabel(symbol)
                }
            }
            HStack {
                TextField("Tên SF Symbol khác", text: $other, prompt: Text("sun.max.fill"))
                    .labelsHidden().textFieldStyle(.roundedBorder).onSubmit(useOther)
                Button("Dùng", action: useOther).disabled(!exists(other))
            }
            Text("Dùng được mọi tên trong ứng dụng SF Symbols của Apple.").font(.callout).foregroundStyle(.secondary)
        }
        .padding(16)
    }

    private func exists(_ symbol: String) -> Bool { NSImage(systemSymbolName: symbol, accessibilityDescription: nil) != nil }

    private func useOther() {
        if exists(other) { choose(other) }
    }

    private func choose(_ symbol: String) {
        name = symbol
        isOpen = false
    }
}
