import AppKit
import Testing

@testable import VKey

/// A core on a settings file of its own, never the user's.
private final class TempCore {
    let folder = FileManager.default.temporaryDirectory.appendingPathComponent("phinkey-menu-\(UUID().uuidString)")
    let core: Core

    init() {
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        core = Core(settingsPath: folder.appendingPathComponent("settings.json").path)
    }

    deinit { try? FileManager.default.removeItem(at: folder) }

    func menu(_ state: MenuState = MenuState()) -> [MenuItem] {
        trayMenu(MenuSettings(core), state)
    }

    func everything() -> String {
        JSON.text(core.get([]) ?? NSNull())
    }
}

private func find(_ items: [MenuItem], _ title: String) -> MenuItem? {
    for item in items {
        if item.title == title { return item }
        if let inside = find(item.items, title) { return inside }
    }
    return nil
}

private func titles(_ items: [MenuItem]) -> [String] {
    items.map { $0.isLine ? "---" : $0.title }
}

/// Chooses every item as the program does, and puts the settings back after each.
private func expectAllAccepted(_ temp: TempCore, _ items: [MenuItem]) throws {
    for item in items {
        try expectAllAccepted(temp, item.items)
        guard item.enabled, case .change(let path, let value) = item.command else { continue }
        let before = try #require(temp.core.get([]))
        try temp.core.set(path, value)
        _ = try temp.core.importSettings(before)
    }
}

private let someApp = (id: "a.b", name: "Some App")

@Test func everyItemWritesASettingTheCoreTakes() throws {
    let temp = TempCore()
    try temp.core.set(["method"], "telex")
    try temp.core.set(["undo_hotkey"], "esc")
    try expectAllAccepted(temp, temp.menu(MenuState(app: someApp)))
}

@Test func theMenuIsGroupedAsOnWindows() {
    let temp = TempCore()
    let menu = temp.menu(MenuState(app: someApp))
    #expect(titles(menu) == [
        "Tiếng Việt", "Tiếng Anh", "---", "VNI", "Telex", "---", "Khi gõ", "Chính tả", "Gõ tắt", "Phím tắt", "---",
        "Thiết lập cho Some App", "Hệ thống", "---", "Cài đặt…", "---", "VKey ", "Thoát VKey",
    ])
    #expect(titles(find(menu, "Hệ thống")?.items ?? []) == [
        "Khởi động cùng máy", "---", "Âm thanh khi chuyển ngôn ngữ", "Hiện ổ khoá khi bàn phím bị khoá",
        "Biểu tượng", "---", "Xuất cài đặt…", "Nhập cài đặt…",
        "---", "Ghi nhật ký để tìm lỗi", "Mở nhật ký",
    ])
    #expect(titles(find(menu, "Khi gõ")?.items ?? []) == [
        "Đặt dấu tự do", "Đặt dấu kiểu hoà, thuý", "Tự viết hoa đầu câu", "---", "Tự chuyển sang tiếng Việt",
        "Nhớ ngôn ngữ của từng ứng dụng", "Mặc định tiếng Việt", "---", "Phím w ra ư", "Phím [ và ] ra ơ và ư",
    ])
    #expect(titles(find(menu, "Phím tắt")?.items ?? []) == [
        "Chuyển Việt – Anh", "Control + Shift", "Option + Z", "---",
        "Phím chuyển thứ hai", "Không dùng", "Control + Shift", "Option + Z", "---",
        "Khôi phục từ đang gõ", "Không dùng", "Esc", "Control",
    ])
    #expect(titles(find(menu, "Biểu tượng")?.items ?? []) == ["Khối", "Phím", "Chữ", "Viền", "Màu", "Cờ"])
    #expect(find(menu, "Khối")?.checked == true)
    #expect(find(temp.menu(), "Thiết lập cho Some App") == nil)
}

@Test func updatesAreOfferedOnlyByABuildThatCanUpdate() {
    let temp = TempCore()
    let without = temp.menu()
    #expect(find(without, "Tự kiểm tra bản mới") == nil && find(without, "Kiểm tra bản mới") == nil)
    let menu = temp.menu(MenuState(version: "0.2.0", update: .idle))
    #expect(titles(menu).suffix(5) == ["Cài đặt…", "Kiểm tra bản mới", "---", "VKey 0.2.0", "Thoát VKey"])
    #expect(find(menu, "VKey 0.2.0")?.enabled == false)
    #expect(find(temp.menu(MenuState(version: "0.2.0")), "VKey 0.2.0") != nil)
    #expect(find(menu, "Tự kiểm tra bản mới")?.checked == false)
    #expect(titles(find(menu, "Hệ thống")?.items ?? []).prefix(3) == ["Khởi động cùng máy", "Tự kiểm tra bản mới", "---"])
}

@Test func theMenuFollowsTheSettings() throws {
    let temp = TempCore()
    try temp.core.set(["method"], "vni")
    var menu = temp.menu()
    #expect(find(menu, "Phím w ra ư") == nil && find(menu, "Cả từ tiếng Anh hay gặp") == nil)
    #expect(find(menu, "Nghỉ giữa các phím") == nil)
    #expect(find(menu, "Tự động khôi phục với từ sai")?.enabled == true)
    #expect(find(menu, "Mở nhật ký")?.enabled == false)
    try temp.core.set(["spell_check"], false)
    try temp.core.set(["macros_enabled"], false)
    try temp.core.set(["apps", "a.b", "method"], "telex")
    try temp.core.set(["apps", "a.b", "delay_ms"], 7)
    menu = temp.menu(MenuState(app: someApp, hasLog: true))
    #expect(find(menu, "Phím w ra ư") != nil && find(menu, "Telex")?.checked == true)
    #expect(find(menu, "Tự động khôi phục với từ sai")?.enabled == false)
    #expect(find(menu, "Cho phép dzô, krông, fá")?.enabled == false)
    #expect(find(menu, "Vẫn gõ tắt khi tắt tiếng Việt")?.enabled == false)
    #expect(find(menu, "Không tự viết hoa đầu câu")?.enabled == false)
    #expect(find(menu, "7 ms")?.checked == true)
    #expect(find(menu, "Mở nhật ký")?.enabled == true)
    // Its Telex options stay when another app is in front.
    #expect(find(temp.menu(), "Phím w ra ư") != nil)
}

@Test func theDefaultLanguageIsOneSwitch() throws {
    let temp = TempCore()
    let item = try #require(find(temp.menu(), "Mặc định tiếng Việt"))
    #expect(item.checked && item.items.isEmpty)
    guard case .change(let path, let value) = item.command else {
        Issue.record("writes no setting")
        return
    }
    try temp.core.set(path, value)
    #expect(temp.core.get(["start_vietnamese"]) as? Bool == false)
    #expect(find(temp.menu(), "Mặc định tiếng Việt")?.checked == false)
}

@Test func theMethodIsWrittenWhereItComesFrom() throws {
    let temp = TempCore()
    let pathOfTelex = { (menu: [MenuItem]) -> [String] in
        guard case .change(let path, _) = find(menu, "Telex")?.command else { return [] }
        return path
    }
    #expect(pathOfTelex(temp.menu(MenuState(app: someApp))) == ["method"])
    try temp.core.set(["apps", "a.b", "method"], "vni")
    #expect(pathOfTelex(temp.menu(MenuState(app: someApp))) == ["apps", "a.b", "method"])
}

@Test func anAppKeepsTheLanguageItStartsIn() throws {
    let temp = TempCore()
    let chosen = {
        let items = find(temp.menu(MenuState(app: someApp)), "Thiết lập cho Some App")?.items ?? []
        return items.prefix(3).filter(\.checked).map(\.title)
    }
    #expect(chosen() == ["Dùng ngôn ngữ lần trước"])
    try temp.core.setLanguage(.english, app: "a.b")
    #expect(chosen() == ["Luôn bắt đầu bằng tiếng Anh"])
    try temp.core.setLanguage(.vietnamese, app: "a.b")
    #expect(chosen() == ["Luôn bắt đầu bằng tiếng Việt"])
    try temp.core.setLanguage(.last, app: "a.b")
    #expect(chosen() == ["Dùng ngôn ngữ lần trước"])
}

/// The shortcuts under a heading, up to the next line.
private func group(_ menu: [MenuItem], _ heading: String) throws -> [MenuItem] {
    let items = try #require(find(menu, "Phím tắt")).items
    let at = try #require(items.firstIndex { $0.title == heading })
    #expect(!items[at].enabled && items[at].command == nil)
    return Array(items[(at + 1)...].prefix { !$0.isLine })
}

@Test func shortcutsShowTheirKeysAndAvoidEachOther() throws {
    let temp = TempCore()
    try temp.core.set(["switch_hotkey"], "cmd+shift+z")
    try temp.core.set(["undo_hotkey"], "ctrl")
    var menu = temp.menu()
    #expect(find(try group(menu, "Chuyển Việt – Anh"), "Command + Shift + Z")?.checked == true)
    // One mark in each group.
    for heading in ["Chuyển Việt – Anh", "Phím chuyển thứ hai", "Khôi phục từ đang gõ"] {
        #expect(try group(menu, heading).filter(\.checked).count == 1)
    }
    let undo = try group(menu, "Khôi phục từ đang gõ")
    #expect(find(undo, "Control")?.checked == true && find(undo, "Esc")?.enabled == true)

    try temp.core.set(["undo_hotkey"], "shift+ctrl")
    menu = temp.menu()
    for heading in ["Chuyển Việt – Anh", "Phím chuyển thứ hai"] {
        let items = try group(menu, heading)
        #expect(find(items, "Control + Shift")?.enabled == false)
        #expect(find(items, "Option + Z")?.enabled == true)
        #expect(find(items, "Control + Dấu cách") == nil)
    }
}

@Test func onlyExportedSettingsAreReadBack() throws {
    let temp = TempCore()
    try temp.core.set(["macros", "vn"], "Việt Nam")
    let file = temp.folder.appendingPathComponent("export.json")
    try temp.core.export(to: file.path)
    let exported = temp.everything()
    try temp.core.set(["macros", "vn"], NSNull())
    #expect(try temp.core.importSettings(Backup.read(file)) == false)
    #expect(temp.everything().contains("Việt Nam") && temp.everything().count == exported.count)

    for bad in ["", "[]", "{}", "{\"macros\":1}"] {
        try Data(bad.utf8).write(to: file)
        #expect(throws: CoreError.self) { try Backup.read(file) }
    }
    #expect(throws: CoreError.self) { try Backup.read(temp.folder.appendingPathComponent("missing.json")) }

    // Settings as such, but too large.
    try Data(("{\"macros\":{}}" + String(repeating: " ", count: 16 << 20)).utf8).write(to: file)
    #expect(throws: CoreError.self) { try Backup.read(file) }
}

@Test func settingsOfANewerVersionAreImportedAndSaidSo() throws {
    let temp = TempCore()
    try temp.core.set(["modern_tone"], false)
    #expect(try temp.core.importSettings(["macros": ["vn": "Việt Nam"]]) == false)
    #expect(try temp.core.importSettings(["macros": ["vn": "Việt Nam"], "modern_tone": "new", "a_new_setting": 1]))
    #expect(temp.everything().contains("Việt Nam"))
    #expect(throws: CoreError.self) { try temp.core.importSettings([1]) }
}

@Test func theStartSaysWhatHappenedToTheSettingsFile() throws {
    let temp = TempCore()
    #expect(temp.core.startNotice == nil)
    let file = temp.folder.appendingPathComponent("newer.json")
    try Data("{\"a_new_setting\":1}".utf8).write(to: file)
    let first = Core(settingsPath: file.path)
    #expect(first.startNotice?.text.contains("newer.json.broken1") == true)
    #expect(Core(settingsPath: file.path).startNotice == nil)
    try Data("{\"another_one\":1}".utf8).write(to: file)
    let files = FileManager.default
    try files.setAttributes([.posixPermissions: 0o500], ofItemAtPath: temp.folder.path)
    let kept = Core(settingsPath: file.path)
    try files.setAttributes([.posixPermissions: 0o700], ofItemAtPath: temp.folder.path)
    #expect(kept.startNotice?.title == "Thay đổi sẽ không được lưu")
}

@Test func exportingLeavesOtherFilesAlone() throws {
    let temp = TempCore()
    try temp.core.set(["macros", "vn"], "Việt Nam")
    let neighbour = temp.folder.appendingPathComponent("export.json.new")
    try Data("mine".utf8).write(to: neighbour)
    try temp.core.export(to: temp.folder.appendingPathComponent("export.json").path)
    #expect(try String(contentsOf: neighbour, encoding: .utf8) == "mine")
}

@Test func onlyEnabledItemsCanBeChosen() {
    let menu = NSMenu()
    menu.add([MenuItem(title: "on", command: .quit), MenuItem(title: "off", command: .quit, enabled: false)]) { _ in }
    #expect(menu.items.map { $0.action != nil } == [true, false])
}
