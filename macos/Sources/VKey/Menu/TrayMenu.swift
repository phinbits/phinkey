/// What the menu offers below the problems, in the same order and words as on Windows.
struct MenuState {
    /// The app the per-app items are about. No rule is offered without one.
    var app: (id: String, name: String)?
    var vietnamese = false
    var hasLog = false
    var version = appVersion
    /// Nil in a build that can't update itself: the menu then says nothing about updates.
    var update: UpdateState?
}

func trayMenu(_ settings: MenuSettings, _ state: MenuState) -> [MenuItem] {
    let telex = settings.usesTelex
    var items = languageItems(state.vietnamese)
    items.append(.line)
    items += methodItems(settings, app: state.app?.id)
    items += [.line, typingMenu(settings, telex: telex), spellingMenu(settings, telex: telex)]
    items += [macroMenu(settings), shortcutMenu(settings), .line]
    if let app = state.app { items.append(appMenu(settings, id: app.id, name: app.name)) }
    items += [systemMenu(settings, hasLog: state.hasLog, canUpdate: state.update != nil), .line]
    items += [MenuItem(title: "Cài đặt…", command: .settings)]
    items += state.update.map(updateItems) ?? []
    items.append(.line)
    items.append(MenuItem(title: "\(appName) \(state.version)", enabled: false))
    items.append(MenuItem(title: "Thoát \(appName)", command: .quit))
    return items
}

private func languageItems(_ vietnamese: Bool) -> [MenuItem] {
    [
        MenuItem(title: "Tiếng Việt", command: .language(vietnamese: true), checked: vietnamese),
        MenuItem(title: "Tiếng Anh", command: .language(vietnamese: false), checked: !vietnamese),
    ]
}

/// The method in use, written where it comes from: an app can have its own.
private func methodItems(_ settings: MenuSettings, app: String?) -> [MenuItem] {
    let own = app.map { ["apps", $0, "method"] }
    let path = own.flatMap { settings.value($0) is String ? $0 : nil } ?? ["method"]
    let telex = settings.value(path) as? String == "telex"
    return [
        settings.choice("VNI", path, "vni", checked: !telex),
        settings.choice("Telex", path, "telex", checked: telex),
    ]
}
