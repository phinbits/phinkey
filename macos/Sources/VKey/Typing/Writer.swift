import CoreGraphics
import Foundation

/// One simulated key.
enum Stroke: Equatable {
    case backspace
    case selectLeft
    case enter
    case text([UniChar])
    case release(Int64)

    private static let invisible: UniChar = 0x202F
    /// macOS drops what doesn't fit in one event.
    private static let maxUnits = 20

    /// The key it presses. Text needs one too, and borrows `A`.
    var code: Int64 {
        switch self {
        case .backspace: return 51
        case .enter: return 36
        case .selectLeft: return 123
        case .text: return 0
        case .release(let code): return code
        }
    }

    /// A simulated press is lost while the user holds the same key, as `A` often still is when the
    /// `3` of `a3` comes, so those keys are let go first.
    static func plan(_ edit: Edit, method: OutputRule.Method, held: Set<Int64>) -> [Stroke] {
        let strokes = plan(edit, method: method)
        return held.intersection(strokes.map(\.code)).sorted().map(Stroke.release) + strokes
    }

    static func plan(_ edit: Edit, method: OutputRule.Method) -> [Stroke] {
        let text = lines(edit.text)
        // Typed text already replaces a selected suggestion; only Backspace needs help.
        guard edit.backspaces > 0 else { return text }
        switch method {
        case .backspace:
            return Array(repeating: .backspace, count: edit.backspaces) + text
        case .guarded:
            return [.text([invisible])] + Array(repeating: .backspace, count: edit.backspaces + 1) + text
        case .select:
            return Array(repeating: .selectLeft, count: edit.backspaces) + (text.isEmpty ? [.backspace] : text)
        }
    }

    private static func lines(_ units: [UniChar]) -> [Stroke] {
        let lines = units.split(separator: 10, omittingEmptySubsequences: false)
        return Array(lines.map(chunks).joined(separator: [.enter]))
    }

    private static func chunks(_ line: ArraySlice<UniChar>) -> [Stroke] {
        var rest = line
        var strokes: [Stroke] = []
        while !rest.isEmpty {
            var chunk = rest.prefix(maxUnits)
            if chunk.count < rest.count, UTF16.isLeadSurrogate(chunk.last!) { chunk = chunk.dropLast() }
            strokes.append(.text(Array(chunk)))
            rest = rest.dropFirst(chunk.count)
        }
        return strokes
    }
}

/// Posts simulated keys, marked so that our own tap lets them through.
final class Writer: @unchecked Sendable {
    private let source = CGEventSource(stateID: .privateState)
    private let queue = DispatchQueue(label: "vkey.paced", qos: .userInteractive)
    private let currentPid: () -> pid_t

    init(currentPid: @escaping () -> pid_t) { self.currentPid = currentPid }

    /// Posts from inside the tap callback: macOS delivers these before the event being handled.
    func write(_ strokes: [Stroke], proxy: CGEventTapProxy) {
        for stroke in strokes {
            for event in events(stroke) { event.tapPostEvent(proxy) }
        }
    }

    /// For apps that lose keys sent at once. Every key of such an app goes through here, so a key
    /// typed while an edit is still being written waits its turn.
    ///
    /// What is left when the user moves to another app is dropped: it would edit the wrong text.
    func writePaced(_ strokes: [Stroke], delay: useconds_t, then original: CGEvent?) {
        let target = currentPid()
        queue.async { [self] in
            for stroke in strokes {
                guard currentPid() == target else { return }
                for event in events(stroke) { event.post(tap: .cgSessionEventTap) }
                usleep(delay)
            }
            guard currentPid() == target else { return }
            original?.setIntegerValueField(.eventSourceUserData, value: KeyPress.marker)
            original?.post(tap: .cgSessionEventTap)
        }
    }

    private func events(_ stroke: Stroke) -> [CGEvent] {
        switch stroke {
        case .backspace, .enter: return press(stroke)
        case .selectLeft: return press(stroke, flags: [.maskShift, .maskNumericPad, .maskSecondaryFn])
        case .text(let units): return press(stroke, text: units)
        case .release: return [event(stroke, down: false)].compactMap { $0 }
        }
    }

    private func press(_ stroke: Stroke, flags: CGEventFlags = [], text: [UniChar]? = nil) -> [CGEvent] {
        [true, false].compactMap { down in
            let event = event(stroke, down: down, flags: flags)
            if let text { event?.keyboardSetUnicodeString(stringLength: text.count, unicodeString: text) }
            return event
        }
    }

    private func event(_ stroke: Stroke, down: Bool, flags: CGEventFlags = []) -> CGEvent? {
        let event = CGEvent(keyboardEventSource: source, virtualKey: CGKeyCode(stroke.code), keyDown: down)
        // Set even when empty: a Shift the user still holds must not reach this key.
        event?.flags = flags
        event?.setIntegerValueField(.eventSourceUserData, value: KeyPress.marker)
        return event
    }
}
