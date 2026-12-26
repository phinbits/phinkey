import AppKit

/// A different short sound for each language, so the change is clear without looking.
enum SwitchSound {
    static func play(vietnamese: Bool) {
        NSSound(named: vietnamese ? "Tink" : "Pop")?.play()
    }
}
