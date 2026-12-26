import SwiftUI

/// A ready-made pair of icons.
struct IconPreset {
    let name: String
    let vietnamese: IconStyle
    let english: IconStyle

    static let all = [
        IconPreset(name: "Khối", vietnamese: IconStyle("V", shape: .filled), english: IconStyle("E", shape: .outline)),
        IconPreset(name: "Chữ", vietnamese: IconStyle("V"), english: IconStyle("E")),
        IconPreset(name: "Viền", vietnamese: IconStyle("VN", shape: .outline), english: IconStyle("EN", shape: .outline)),
        IconPreset(
            name: "Màu", vietnamese: IconStyle("V", shape: .filled, background: "#D32F2F"),
            english: IconStyle("E", shape: .filled, background: "#1976D2")),
        IconPreset(name: "Cờ", vietnamese: IconStyle("🇻🇳"), english: IconStyle("🇬🇧")),
    ]

    var json: [String: Any] { ["vietnamese": vietnamese.json, "english": english.json] }

    func matches(_ vietnamese: IconStyle, _ english: IconStyle) -> Bool {
        (self.vietnamese, self.english) == (vietnamese, english)
    }
}

struct PresetStrip: View {
    @ObservedObject var model: SettingsModel

    var body: some View {
        HStack(spacing: 10) {
            ForEach(IconPreset.all, id: \.name) { preset in
                PresetTile(preset: preset, isSelected: preset.matches(model.icon(.vietnamese), model.icon(.english))) {
                    model.set(["icon"], preset.json)
                }
            }
        }
    }
}

private struct PresetTile: View {
    let preset: IconPreset
    let isSelected: Bool
    let choose: () -> Void

    var body: some View {
        Button(action: choose) {
            VStack(spacing: 4) {
                HStack(spacing: 8) {
                    Image(nsImage: IconRenderer.image(preset.vietnamese))
                    Image(nsImage: IconRenderer.image(preset.english))
                }
                .frame(maxWidth: .infinity, minHeight: 40)
                .modifier(Choice(isSelected: isSelected))
                Text(preset.name).font(.callout)
            }
        }
        .buttonStyle(.plain)
        .accessibilityLabel(preset.name)
        .accessibilityAddTraits(isSelected ? .isSelected : [])
    }
}

/// One language's icon on a dark and a light menu bar, next to icons of the usual size.
struct ModeCard: View {
    let mode: IconMode
    let style: IconStyle
    let isSelected: Bool
    let choose: () -> Void

    var body: some View {
        Button(action: choose) {
            VStack(spacing: 4) {
                HStack(spacing: 0) {
                    bar(.white, on: Color(white: 0.13))
                    bar(.black, on: Color(white: 0.93))
                }
                .clipShape(RoundedRectangle(cornerRadius: 6))
                .padding(4)
                .modifier(Choice(isSelected: isSelected))
                Text(mode.title).font(.callout)
            }
        }
        .buttonStyle(.plain)
        .accessibilityLabel("Biểu tượng \(mode.title)")
        .accessibilityAddTraits(isSelected ? .isSelected : [])
    }

    private func bar(_ tint: Color, on background: Color) -> some View {
        HStack(spacing: 12) {
            Image(nsImage: IconRenderer.image(style))
            Image(systemName: "wifi").font(.system(size: 14, weight: .medium))
            Image(systemName: "battery.100").font(.system(size: 16))
        }
        .foregroundStyle(tint)
        .frame(maxWidth: .infinity, minHeight: 32)
        .background(background)
    }
}
