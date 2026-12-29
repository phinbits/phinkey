func typingMenu(_ settings: MenuSettings, telex: Bool) -> MenuItem {
    var items = [
        settings.toggle("Đặt dấu tự do", "free_marking"),
        settings.toggle("Đặt dấu kiểu hoà, thuý", "modern_tone"),
        settings.toggle("Tự viết hoa đầu câu", "auto_capital"),
        .line,
        settings.toggle("Tự chuyển sang tiếng Việt", "auto_switch"),
        settings.toggle("Nhớ ngôn ngữ của từng ứng dụng", "per_app_memory"),
        startLanguageMenu(settings),
    ]
    if telex {
        items += [
            .line,
            settings.toggle("Phím w ra ư", "telex_w"),
            settings.toggle("Phím [ và ] ra ơ và ư", "telex_brackets"),
        ]
    }
    return .submenu("Khi gõ", items)
}

private func startLanguageMenu(_ settings: MenuSettings) -> MenuItem {
    let vietnamese = settings.flag("start_vietnamese")
    return .submenu("Ngôn ngữ ban đầu", [
        settings.choice("Tiếng Việt", ["start_vietnamese"], true, checked: vietnamese),
        settings.choice("Tiếng Anh", ["start_vietnamese"], false, checked: !vietnamese),
    ])
}

func spellingMenu(_ settings: MenuSettings, telex: Bool) -> MenuItem {
    let spelling = settings.flag("spell_check")
    let restores = spelling && settings.flag("restore_misspelt")
    var items = [
        settings.toggle("Kiểm tra chính tả", "spell_check"),
        settings.toggle("Tự động khôi phục với từ sai", "restore_misspelt", enabled: spelling),
    ]
    if telex { items.append(settings.toggle("Cả từ tiếng Anh hay gặp", "restore_english", enabled: restores)) }
    items.append(settings.toggle("Cho phép dzô, krông, fá", "foreign_initials", enabled: spelling))
    return .submenu("Chính tả", items)
}

func macroMenu(_ settings: MenuSettings) -> MenuItem {
    let enabled = settings.flag("macros_enabled")
    return .submenu("Gõ tắt", [
        settings.toggle("Bật gõ tắt", "macros_enabled"),
        settings.toggle("Vẫn gõ tắt khi tắt tiếng Việt", "macros_in_english", enabled: enabled),
        .line,
        MenuItem(title: "Bảng gõ tắt…", command: .macroTable),
    ])
}
