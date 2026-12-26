import AppKit
import SwiftUI

/// Click, then press the new shortcut. Modifiers alone count too, as in Ctrl+Shift, once let go.
struct HotkeyField: View {
    @Binding var hotkey: String
    /// Otherwise Escape alone cancels.
    var allowsEscape = false
    @State private var isRecording = false
    @State private var monitor: Any?
    @State private var held: NSEvent.ModifierFlags = []
    /// Two fields recording at once would both take the next key.
    private static var stopOther: (() -> Void)?

    var body: some View {
        HStack(spacing: 4) {
            if !hotkey.isEmpty && !isRecording {
                Button { hotkey = "" } label: { Image(systemName: "xmark.circle.fill").foregroundStyle(.secondary) }
                    .buttonStyle(.plain).help("Bỏ phím tắt").accessibilityLabel("Bỏ phím tắt")
            }
            Button { isRecording ? stop() : start() } label: {
                Text(isRecording ? "Nhấn phím…" : label).frame(minWidth: 72).foregroundStyle(hotkey.isEmpty ? .secondary : .primary)
            }
        }
        .onDisappear(perform: stop)
    }

    private var label: String {
        let symbols = ["ctrl": "⌃", "alt": "⌥", "shift": "⇧", "cmd": "⌘", "space": " Dấu cách", "esc": " Esc", "plus": "+"]
        // One modifier alone is hard to read as a symbol only.
        let names = ["ctrl": "⌃ Ctrl", "alt": "⌥ Option", "shift": "⇧ Shift", "cmd": "⌘ Command"]
        let parts = hotkey.split(separator: "+").map(String.init)
        if parts.isEmpty { return "Chưa đặt" }
        return names[hotkey] ?? parts.map { symbols[$0] ?? $0.uppercased() }.joined().trimmingCharacters(in: .whitespaces)
    }

    private func start() {
        HotkeyField.stopOther?()
        HotkeyField.stopOther = stop
        // Without VKey running there is nothing to pause.
        _ = try? SettingsClient().call("recording", value: true)
        isRecording = true
        held = []
        monitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .flagsChanged]) { event in
            record(event)
            return nil
        }
    }

    private func stop() {
        guard isRecording else { return }
        HotkeyField.stopOther = nil
        _ = try? SettingsClient().call("recording", value: false)
        monitor.map(NSEvent.removeMonitor)
        (monitor, isRecording) = (nil, false)
    }

    private func record(_ event: NSEvent) {
        let flags = event.modifierFlags.intersection([.control, .option, .shift, .command])
        if event.type == .flagsChanged {
            if flags.isSuperset(of: held) {
                held = flags
            } else {
                finish(HotkeyField.names(held))
            }
        } else if event.keyCode == 53 {
            flags.isEmpty && !allowsEscape ? stop() : finish(HotkeyField.names(flags) + ["esc"])
        } else if let key = event.characters(byApplyingModifiers: [])?.lowercased(), !key.isEmpty {
            finish(HotkeyField.names(flags) + [[" ": "space", "+": "plus"][key] ?? key])
        }
    }

    private func finish(_ parts: [String]) {
        stop()
        hotkey = parts.joined(separator: "+")
    }

    private static func names(_ flags: NSEvent.ModifierFlags) -> [String] {
        [(NSEvent.ModifierFlags.control, "ctrl"), (.option, "alt"), (.shift, "shift"), (.command, "cmd")]
            .filter { flags.contains($0.0) }.map(\.1)
    }
}
