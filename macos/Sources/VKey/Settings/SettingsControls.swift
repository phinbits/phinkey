import SwiftUI

/// The parts every page is built from, so that the same kind of setting looks the same everywhere.

struct Heading: View {
    let title: String

    init(_ title: String) { self.title = title }

    var body: some View {
        Text(title).font(.headline).accessibilityAddTraits(.isHeader)
    }
}

/// An on/off setting, with an example or a short explanation when the name isn't enough.
struct Check: View {
    let title: String
    let detail: String
    @Binding var isOn: Bool

    init(_ title: String, _ detail: String = "", isOn: Binding<Bool>) {
        (self.title, self.detail, _isOn) = (title, detail, isOn)
    }

    var body: some View {
        Toggle(isOn: $isOn) {
            if detail.isEmpty { Text(title) } else { Explained(title, detail) }
        }
        .toggleStyle(.checkbox)
    }
}

/// A setting's name with a line under it that says what it does.
struct Explained: View {
    let title: String
    let detail: String

    init(_ title: String, _ detail: String) { (self.title, self.detail) = (title, detail) }

    var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(title)
            Text(detail).font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
    }
}

/// Rows in a box. Put a `Divider` between them.
struct Card<Rows: View>: View {
    @ViewBuilder let rows: Rows

    var body: some View {
        let shape = RoundedRectangle(cornerRadius: 8)
        VStack(spacing: 0) { rows }
            .background(.quaternary.opacity(0.5), in: shape)
            .overlay(shape.strokeBorder(.quaternary))
    }
}

/// A name on the left and its control on the right.
struct CardRow<Name: View, Control: View>: View {
    @ViewBuilder let control: Control
    @ViewBuilder let name: Name

    var body: some View {
        HStack(spacing: 8) {
            name
            Spacer(minLength: 8)
            control
        }
        .padding(.horizontal, 12)
        .padding(.vertical, 8)
        .frame(minHeight: 40)
    }
}

extension CardRow where Name == Text {
    init(_ title: String, @ViewBuilder control: () -> Control) {
        self.init(control: control) { Text(title) }
    }
}

/// Two halves of the same width, side by side.
struct Columns<Left: View, Right: View>: View {
    @ViewBuilder let left: Left
    @ViewBuilder let right: Right

    var body: some View {
        HStack(alignment: .top, spacing: 28) {
            VStack(alignment: .leading, spacing: 10) { left }.frame(maxWidth: .infinity, alignment: .leading)
            VStack(alignment: .leading, spacing: 10) { right }.frame(maxWidth: .infinity, alignment: .leading)
        }
    }
}

/// The frame of something you pick one of.
struct Choice: ViewModifier {
    let isSelected: Bool

    func body(content: Content) -> some View {
        let shape = RoundedRectangle(cornerRadius: 8)
        content
            .background(isSelected ? AnyShapeStyle(Color.accentColor.opacity(0.15)) : AnyShapeStyle(.quaternary.opacity(0.5)), in: shape)
            .overlay(shape.strokeBorder(isSelected ? Color.accentColor : Color.secondary.opacity(0.3), lineWidth: isSelected ? 2 : 1))
            .contentShape(shape)
    }
}

extension View {
    /// A table takes any height it is given, so it asks for what its rows need, within reason.
    func tableHeight(rows: Int, of height: CGFloat) -> some View {
        frame(height: 48 + height * CGFloat(min(max(rows, 5), 12)))
    }

    /// Says why a list is empty, in its place.
    func placeholder(_ text: String, isShown: Bool) -> some View {
        overlay {
            if isShown { Text(text).foregroundStyle(.secondary).multilineTextAlignment(.center).padding(.top, 28) }
        }
    }
}
