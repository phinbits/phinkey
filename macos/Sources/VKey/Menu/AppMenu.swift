import Foundation

/// Which language an app starts in.
enum AppLanguage: CaseIterable {
    case last, vietnamese, english

    fileprivate var title: String {
        switch self {
        case .last: "Dùng ngôn ngữ lần trước"
        case .vietnamese: "Luôn bắt đầu bằng tiếng Việt"
        case .english: "Luôn bắt đầu bằng tiếng Anh"
        }
    }

    fileprivate init(_ settings: MenuSettings, id: String) {
        let vietnamese = settings.value(["apps", id, "vietnamese"]) as? Bool
        guard settings.flag("apps", id, "pinned"), let vietnamese else {
            self = .last
            return
        }
        self = vietnamese ? .vietnamese : .english
    }
}

extension Core {
    func setLanguage(_ language: AppLanguage, app id: String) throws {
        guard language != .last else { return try set(["apps", id, "pinned"], false) }
        try set(["apps", id, "vietnamese"], language == .vietnamese)
        try set(["apps", id, "pinned"], true)
    }
}

func appMenu(_ settings: MenuSettings, id: String, name: String) -> MenuItem {
    let current = AppLanguage(settings, id: id)
    var items = AppLanguage.allCases.map { language in
        MenuItem(title: language.title, command: .appLanguage(language, id: id), checked: language == current)
    }
    var noCapitals = MenuItem(title: "Không tự viết hoa đầu câu")
    noCapitals.checked = settings.flag("apps", id, "no_capitals")
    noCapitals.command = .change(["apps", id, "no_capitals"], !noCapitals.checked)
    noCapitals.enabled = settings.flag("auto_capital")
    items += [.line, methodMenu(settings, id: id), outputMenu(settings, id: id), delayMenu(settings, id: id), noCapitals]
    return .submenu("Thiết lập cho \(name)", items)
}

private func methodMenu(_ settings: MenuSettings, id: String) -> MenuItem {
    let path = ["apps", id, "method"]
    let current = settings.value(path) as? String
    return .submenu("Kiểu gõ", [
        settings.choice("Theo cài đặt chung", path, NSNull(), checked: current == nil),
        settings.choice("VNI", path, "vni", checked: current == "vni"),
        settings.choice("Telex", path, "telex", checked: current == "telex"),
    ])
}

private func outputMenu(_ settings: MenuSettings, id: String) -> MenuItem {
    let outputs = [
        ("auto", "Tự động"), ("backspace", "Xoá lùi rồi ghi"), ("guard", "Sửa lỗi trình duyệt"),
        ("select", "Bôi đen rồi ghi đè"),
    ]
    let path = ["apps", id, "output"]
    let current = settings.value(path) as? String ?? "auto"
    return .submenu("Cách ghi chữ", outputs.map { value, title in
        settings.choice(title, path, value, checked: value == current)
    })
}

private func delayMenu(_ settings: MenuSettings, id: String) -> MenuItem {
    let path = ["apps", id, "delay_ms"]
    let current = settings.value(path) as? Int ?? 0
    // PhinKey takes up to 100.
    let delays = Set([0, 2, 5, 10, 20, 50, 100, current]).sorted()
    return .submenu("Nghỉ giữa các phím", delays.map { delay in
        settings.choice(delay == 0 ? "Không nghỉ" : "\(delay) ms", path, delay, checked: delay == current)
    })
}
