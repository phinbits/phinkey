import AppKit

struct TrialError: LocalizedError {
    var errorDescription: String?
}

/// Presses keys the way a real keyboard does: at the bottom of the event stream, by key code.
struct Keyboard {
    let target: pid_t
    /// Time between key presses.
    let gap: useconds_t

    private static let codes: [Character: CGKeyCode] = [
        "a": 0, "s": 1, "d": 2, "f": 3, "h": 4, "g": 5, "z": 6, "x": 7, "c": 8, "v": 9, "b": 11, "q": 12, "w": 13,
        "e": 14, "r": 15, "y": 16, "t": 17, "1": 18, "2": 19, "3": 20, "4": 21, "6": 22, "5": 23, "9": 25, "7": 26,
        "-": 27, "8": 28, "0": 29, "o": 31, "u": 32, "i": 34, "p": 35, "\n": 36, "l": 37, "j": 38, ";": 41, ",": 43,
        "/": 44, "n": 45, "m": 46, ".": 47, " ": 49, "<": 51,
    ]
    private static let shifted: [Character: Character] = [":": ";", ">": "."]
    /// The modifier key pressed or let go at each step, and what is held after it.
    private static let taps: [Character: [(CGKeyCode, CGEventFlags)]] = [
        "~": [(55, .maskCommand), (55, [])],
        "^": [(59, .maskControl), (56, [.maskControl, .maskShift]), (56, .maskControl), (59, [])],
    ]

    /// Types text; `<` presses Backspace, `~` taps Command alone and `^` taps Ctrl+Shift.
    func type(_ text: String) throws {
        for character in text {
            if let steps = Keyboard.taps[character] {
                try tap(steps)
                continue
            }
            let plain = Keyboard.shifted[character] ?? Character(character.lowercased())
            guard let code = Keyboard.codes[plain] else { throw TrialError(errorDescription: "no key for \(character)") }
            try press(code, plain == character ? [] : .maskShift)
        }
    }

    private func tap(_ steps: [(CGKeyCode, CGEventFlags)]) throws {
        try checkFront()
        for (code, flags) in steps {
            guard let event = CGEvent(keyboardEventSource: nil, virtualKey: code, keyDown: true) else { continue }
            event.type = .flagsChanged
            event.flags = flags
            event.post(tap: .cghidEventTap)
            usleep(gap)
        }
    }

    /// Never type into whatever the person at the Mac switched to.
    private func checkFront() throws {
        guard NSWorkspace.shared.frontmostApplication?.processIdentifier == target else {
            let front = NSWorkspace.shared.frontmostApplication?.localizedName ?? "nothing"
            throw TrialError(errorDescription: "\(front) came to the front, stopped")
        }
    }

    func press(_ code: CGKeyCode, _ flags: CGEventFlags = []) throws {
        try checkFront()
        for down in [true, false] {
            guard let event = CGEvent(keyboardEventSource: nil, virtualKey: code, keyDown: down) else { continue }
            event.flags = flags
            event.post(tap: .cghidEventTap)
        }
        usleep(gap)
        RunLoop.current.run(until: Date())
    }

    func command(_ code: CGKeyCode) throws {
        try press(code, .maskCommand)
        usleep(80_000)
    }
}
