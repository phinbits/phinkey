import SwiftUI

/// Colours to pick from, with "automatic" first and any other colour last.
struct ColourRow: View {
    let title: String
    @Binding var hex: String
    /// The value that leaves the colour to the menu bar.
    let automatic: String
    @Environment(\.isEnabled) private var isEnabled

    private static let colours = [
        ("Trắng", "#FFFFFF"), ("Đen", "#000000"), ("Đỏ", "#D32F2F"), ("Cam", "#F57C00"), ("Vàng", "#FBC02D"),
        ("Xanh lá", "#388E3C"), ("Xanh dương", "#1976D2"), ("Tím", "#7B1FA2"),
    ]

    private var isCustom: Bool { IconRenderer.color(hex) != nil && !ColourRow.colours.contains { $0.1 == hex } }

    var body: some View {
        LabeledContent(title) {
            HStack(spacing: 8) {
                swatch("Tự động", automatic) { Image(systemName: "circle.lefthalf.filled").resizable() }
                ForEach(ColourRow.colours, id: \.1) { name, value in
                    swatch(name, value) {
                        Circle().fill(Color(nsColor: IconRenderer.color(value)!)).overlay(Circle().strokeBorder(.secondary.opacity(0.5)))
                    }
                }
                ColorPicker("Màu khác", selection: custom, supportsOpacity: false)
                    .labelsHidden()
                    .padding(2)
                    .overlay(RoundedRectangle(cornerRadius: 6).strokeBorder(isCustom ? Color.accentColor : .clear, lineWidth: 2))
                    .help("Màu khác")
            }
            .opacity(isEnabled ? 1 : 0.35)
        }
    }

    private var custom: Binding<Color> {
        Binding(
            get: { Color(nsColor: IconRenderer.color(hex) ?? .gray) },
            set: { hex = IconRenderer.hex(NSColor($0)) })
    }

    private func swatch(_ name: String, _ value: String, @ViewBuilder face: () -> some View) -> some View {
        let isSelected = isEnabled && hex == value
        return Button { hex = value } label: {
            face().frame(width: 18, height: 18).padding(3)
                .overlay(Circle().strokeBorder(isSelected ? Color.accentColor : .clear, lineWidth: 2))
                .contentShape(Circle())
        }
        .buttonStyle(.plain)
        .help(name)
        .accessibilityLabel(name)
        .accessibilityAddTraits(isSelected ? .isSelected : [])
    }
}
