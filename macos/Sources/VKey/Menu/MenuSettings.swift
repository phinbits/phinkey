/// The settings as they were when the menu opened.
struct MenuSettings {
    private let root: [String: Any]

    init(_ core: Core) {
        root = core.get([]) as? [String: Any] ?? [:]
    }

    func value(_ path: [String]) -> Any? {
        path.reduce(root as Any?) { node, key in (node as? [String: Any])?[key] }
    }

    func flag(_ path: String...) -> Bool { value(path) as? Bool ?? false }

    func text(_ path: String...) -> String { value(path) as? String ?? "" }

    /// Whether anything types in Telex: the settings, or an app with a method of its own.
    var usesTelex: Bool {
        let apps = value(["apps"]) as? [String: Any] ?? [:]
        return text("method") == "telex" || apps.values.contains { ($0 as? [String: Any])?["method"] as? String == "telex" }
    }

    /// An item that writes `value`, one of a set.
    func choice(_ title: String, _ path: [String], _ value: Any, checked: Bool) -> MenuItem {
        MenuItem(title: title, command: .change(path, value), checked: checked)
    }

    /// A setting that is on or off.
    func toggle(_ title: String, _ name: String, enabled: Bool = true) -> MenuItem {
        let on = flag(name)
        return MenuItem(title: title, command: .change([name], !on), checked: on, enabled: enabled)
    }
}
