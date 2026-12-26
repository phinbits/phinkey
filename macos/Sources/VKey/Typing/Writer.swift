import CoreGraphics
import Foundation

/// One simulated key.
enum Stroke: Equatable {
    case backspace
    case selectLeft
    case enter
    case text([UniChar])

    private static let invisible: UniChar = 0x202F
    /// macOS drops what doesn't fit in one event.
    private static let maxUnits = 20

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
    func write(_ edit: Edit, method: OutputRule.Method, proxy: CGEventTapProxy) {
        for stroke in Stroke.plan(edit, method: method) {
            for event in events(stroke) { event.tapPostEvent(proxy) }
        }
    }

    /// For apps that lose keys sent at once. Every key of such an app goes through here, so a key
    /// typed while an edit is still being written waits its turn.
    ///
    /// What is left when the user moves to another app is dropped: it would edit the wrong text.
    func writePaced(_ edit: Edit?, rule: OutputRule, then original: CGEvent?) {
        let target = currentPid()
        queue.async { [self] in
            for stroke in edit.map({ Stroke.plan($0, method: rule.method) }) ?? [] {
                guard currentPid() == target else { return }
                for event in events(stroke) { event.post(tap: .cgSessionEventTap) }
                usleep(rule.delay)
            }
            guard currentPid() == target else { return }
            original?.setIntegerValueField(.eventSourceUserData, value: KeyPress.marker)
            original?.post(tap: .cgSessionEventTap)
        }
    }

    private func events(_ stroke: Stroke) -> [CGEvent] {
        switch stroke {
        case .backspace: return press(51)
        case .enter: return press(36)
        case .selectLeft: return press(123, flags: [.maskShift, .maskNumericPad, .maskSecondaryFn])
        case .text(let units): return press(0, text: units)
        }
    }

    private func press(_ code: CGKeyCode, flags: CGEventFlags = [], text: [UniChar]? = nil) -> [CGEvent] {
        [true, false].compactMap { down in
            guard let event = CGEvent(keyboardEventSource: source, virtualKey: code, keyDown: down) else { return nil }
            // Set even when empty: a Shift the user still holds must not reach this key.
            event.flags = flags
            event.setIntegerValueField(.eventSourceUserData, value: KeyPress.marker)
            if let text { event.keyboardSetUnicodeString(stringLength: text.count, unicodeString: text) }
            return event
        }
    }
}
