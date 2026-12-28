/// Remembers what became of each press, so that a key the app saw go down is always seen to go up.
struct KeyLedger {
    enum Release {
        case pass
        /// The press was sent after an edit, so the release has to wait its turn as well.
        case sendLater
        case drop
    }

    private var releases: [Int64: Release] = [:]
    /// The keys the user holds, whether or not the app knows.
    private(set) var held: Set<Int64> = []

    mutating func pressed(_ code: Int64, isRepeat: Bool) {
        held.insert(code)
        if !isRepeat {
            releases[code] = nil
        } else if releases[code] == nil {
            // The key went down while the tap was off, so the app got the press.
            releases[code] = .pass
        }
    }

    mutating func delivered(_ code: Int64, later: Bool = false) {
        held.insert(code)
        releases[code] = later ? .sendLater : .pass
    }

    /// A repeat can be swallowed after the app got the press itself, and then the release is still due.
    mutating func swallowed(_ code: Int64) {
        if releases[code] == nil { releases[code] = .drop }
    }

    mutating func released(_ code: Int64) -> Release {
        held.remove(code)
        return releases.removeValue(forKey: code) ?? .pass
    }
}
