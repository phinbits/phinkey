/// One line of the menu, apart from how AppKit draws it.
struct MenuItem {
    /// Empty stands for a line between items.
    var title = ""
    /// What choosing it does. An item without one and without a submenu is disabled.
    var command: MenuCommand?
    var checked = false
    var enabled = true
    var items: [MenuItem] = []

    static let line = MenuItem()
    var isLine: Bool { title.isEmpty }

    static func submenu(_ title: String, _ items: [MenuItem]) -> MenuItem {
        MenuItem(title: title, items: items)
    }
}

enum MenuCommand {
    case language(vietnamese: Bool)
    case appLanguage(AppLanguage, id: String)
    /// Writes one setting.
    case change([String], Any)
    case macroTable, settings, exportSettings, importSettings, showLog, quit
    case checkUpdate, installUpdate, openReleases
}
