func systemMenu(_ settings: MenuSettings, hasLog: Bool, canUpdate: Bool) -> MenuItem {
    var start = [settings.toggle("Khởi động cùng máy", "start_at_login")]
    if canUpdate { start.append(settings.toggle("Tự kiểm tra bản mới", "check_updates")) }
    return .submenu("Hệ thống", start + [
        .line,
        settings.toggle("Âm thanh khi chuyển ngôn ngữ", "switch_sound"),
        settings.toggle("Hiện ổ khoá khi bàn phím bị khoá", "lock_badge"),
        iconMenu(settings),
        .line,
        MenuItem(title: "Xuất cài đặt…", command: .exportSettings),
        MenuItem(title: "Nhập cài đặt…", command: .importSettings),
        .line,
        settings.toggle("Ghi nhật ký để tìm lỗi", "debug_log"),
        MenuItem(title: "Mở nhật ký", command: .showLog, enabled: hasLog || settings.flag("debug_log")),
    ])
}

/// The same pairs as the settings window offers on the Mac: see settings/src/icons.rs.
private func iconMenu(_ settings: MenuSettings) -> MenuItem {
    let presets = [
        ("Khối", icon("V", background: IconStyle.automatic), icon("E", outline: true)),
        ("Phím", icon("V", background: IconStyle.redKey), icon("E", background: IconStyle.blueKey)),
        ("Chữ", icon("V"), icon("E")),
        ("Viền", icon("VN", outline: true), icon("EN", outline: true)),
        ("Màu", icon("V", background: "#D32F2F"), icon("E", background: "#1976D2")),
        ("Cờ", icon("🇻🇳"), icon("🇬🇧")),
    ]
    let current = ["vietnamese", "english"].map { IconStyle(settings.value(["icon", $0])) }
    return .submenu("Biểu tượng", presets.map { name, vietnamese, english in
        let checked = current == [IconStyle(vietnamese), IconStyle(english)]
        return settings.choice(name, ["icon"], ["vietnamese": vietnamese, "english": english], checked: checked)
    })
}

private func icon(_ value: String, background: String = "", outline: Bool = false) -> [String: Any] {
    ["kind": "text", "value": value, "foreground": "", "background": background, "outline": outline]
}
