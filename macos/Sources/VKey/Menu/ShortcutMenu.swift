private struct ShortcutChoices {
    var title: String
    var setting: String
    /// An empty one is none. Windows also offers ctrl+space, which macOS uses to switch input sources.
    var offered: [String]
    /// Shortcuts the core refuses here.
    var taken: [String]
}

func shortcutMenu(_ settings: MenuSettings) -> MenuItem {
    let first = settings.text("switch_hotkey")
    let second = settings.text("switch_hotkey_2")
    let undo = settings.text("undo_hotkey")
    let groups = [
        ShortcutChoices(title: "Chuyển Việt – Anh", setting: "switch_hotkey", offered: ["ctrl+shift", "alt+z"], taken: [undo]),
        ShortcutChoices(title: "Phím chuyển thứ hai", setting: "switch_hotkey_2", offered: ["", "ctrl+shift", "alt+z"], taken: [undo]),
        ShortcutChoices(title: "Khôi phục từ đang gõ", setting: "undo_hotkey", offered: ["", "esc", "ctrl"], taken: [first, second]),
    ]
    return .submenu("Phím tắt", Array(groups.map { group(settings, $0) }.joined(separator: [.line])))
}

/// A heading, which can't be chosen, and the shortcuts under it.
private func group(_ settings: MenuSettings, _ choices: ShortcutChoices) -> [MenuItem] {
    let current = settings.text(choices.setting)
    var values = choices.offered
    // One recorded in the settings window.
    if !values.contains(where: { sameKeys($0, current) }) { values.append(current) }
    let items = values.map { value in
        var item = settings.choice(shortcutLabel(value), [choices.setting], value, checked: sameKeys(value, current))
        item.enabled = value.isEmpty || !choices.taken.contains { sameKeys(value, $0) }
        return item
    }
    return [MenuItem(title: choices.title, enabled: false)] + items
}

/// The core doesn't mind the order of the keys either.
private func sameKeys(_ one: String, _ other: String) -> Bool {
    Set(one.split(separator: "+")) == Set(other.split(separator: "+"))
}

/// As the settings window shows it: see `label` in settings/src/shortcut.rs.
func shortcutLabel(_ shortcut: String) -> String {
    // One modifier alone is hard to read as a symbol only.
    let spelled = ["": "Không dùng", "ctrl": "⌃ Ctrl", "alt": "⌥ Option", "shift": "⇧ Shift", "cmd": "⌘ Command"]
    if let label = spelled[shortcut] { return label }
    let names = ["ctrl": "⌃", "alt": "⌥", "shift": "⇧", "cmd": "⌘", "space": "Dấu cách", "esc": "Esc", "plus": "+"]
    return shortcut.split(separator: "+").map { names[String($0)] ?? $0.uppercased() }.joined(separator: " ")
}
