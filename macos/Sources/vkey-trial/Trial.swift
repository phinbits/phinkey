import AppKit

/// How to reach an empty field in the app, and how to read it back.
enum Field: String {
    /// A browser's address bar. Use a history with sites starting in "d" so that it suggests one.
    case address
    /// The text field the cursor is already in. Its content is replaced.
    case focused
    /// A terminal running `cat > file`: the file is the result.
    case file
}

struct Trial {
    let keyboard: Keyboard
    let field: Field
    let file: String?

    /// Typed keys and the text they must give, in VNI. Only what an app can get wrong: a suggestion
    /// in the way, several words, Backspace and undo. The spelling itself is tested in the core.
    static let cases = [
        ("d9", "đ"), ("tie6ng1 vie6t5", "tiếng việt"), ("toan1<<a", "toa"),
        // trial.sh makes Command alone the undo shortcut.
        ("vie6t5~", "vie6t5"),
        // The switch shortcut in the middle of a word, then automatic switch and its undo. Each
        // case ends in Vietnamese, where the next one starts.
        ("^vie6t5^", "việt"), ("la2^ an^", "la2 an"), ("^vie6t5 nam1", "việt nám"), ("^vie6t5 ~na^", "vie6t5 na"),
    ]

    func run(_ keys: String) throws -> String {
        switch field {
        case .address:
            try keyboard.command(37)
            try keyboard.press(51)
            usleep(150_000)
            try keyboard.type(keys)
            return try copyAll()
        case .focused:
            try keyboard.command(0)
            try keyboard.press(51)
            try keyboard.type(keys)
            return try copyAll()
        case .file:
            let before = try lines().count
            try keyboard.type(keys + "\n")
            for _ in 0..<40 where try lines().count == before { usleep(25_000) }
            return try lines().last ?? ""
        }
    }

    private func lines() throws -> [String] {
        let content = try String(contentsOfFile: file ?? "", encoding: .utf8)
        return content.split(separator: "\n", omittingEmptySubsequences: false).dropLast().map(String.init)
    }

    private func copyAll() throws -> String {
        usleep(150_000)
        let pasteboard = NSPasteboard.general
        pasteboard.clearContents()
        try keyboard.command(0)
        try keyboard.command(8)
        for _ in 0..<40 where pasteboard.string(forType: .string) == nil { usleep(25_000) }
        return pasteboard.string(forType: .string)?.trimmingCharacters(in: .newlines) ?? ""
    }
}
