import CVKey
import CoreGraphics

/// A key press in the form the core understands.
struct KeyPress: Equatable {
    var kind: Int
    var char: UInt32 = 0
    var mods = 0

    static let marker: Int64 = 0x564B_6579

    init(_ event: CGEvent, layout: KeyboardLayout) {
        mods = KeyPress.mods(event.flags)
        let code = CGKeyCode(event.getIntegerValueField(.keyboardEventKeycode))
        switch code {
        case 51:
            kind = VK_KIND_BACKSPACE
        case 36, 76:
            (kind, char) = (VK_KIND_CHAR, 13)
        case 48:
            (kind, char) = (VK_KIND_CHAR, 9)
        case 53:
            (kind, char) = (VK_KIND_CHAR, 27)
        default:
            // With Control, Option or Command held the event's own text is a control code or a
            // symbol, and a shortcut such as Ctrl+Space needs the plain key.
            let plain = mods & ~VK_HELD_SHIFT == 0
            let typed = plain ? KeyPress.text(of: event) : layout.character(for: code)
            guard let typed, KeyPress.isText(typed) else {
                kind = VK_KIND_JUMP
                return
            }
            (kind, char) = (VK_KIND_CHAR, typed.value)
        }
    }

    /// Whether it types nothing by itself, so that only a shortcut can consume it.
    var isCommand: Bool { mods & ~VK_HELD_SHIFT != 0 || char == 27 }

    static func mods(_ flags: CGEventFlags) -> Int {
        var mods = 0
        if flags.contains(.maskControl) { mods |= VK_HELD_CTRL }
        if flags.contains(.maskAlternate) { mods |= VK_HELD_ALT }
        if flags.contains(.maskShift) { mods |= VK_HELD_SHIFT }
        if flags.contains(.maskCommand) { mods |= VK_HELD_CMD }
        return mods
    }

    private static func text(of event: CGEvent) -> Unicode.Scalar? {
        var buffer = [UniChar](repeating: 0, count: 4)
        var length = 0
        event.keyboardGetUnicodeString(maxStringLength: 4, actualStringLength: &length, unicodeString: &buffer)
        let scalars = String(decoding: buffer.prefix(length), as: UTF16.self).unicodeScalars
        return scalars.count == 1 ? scalars.first : nil
    }

    /// Arrows and function keys carry control codes or private-use characters.
    private static func isText(_ scalar: Unicode.Scalar) -> Bool {
        scalar.value >= 0x20 && scalar.value != 0x7F && !(0xF700...0xF8FF).contains(scalar.value)
    }
}
