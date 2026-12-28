import AppKit

protocol TrayActions: AnyObject {
    func languageSwitched()
    func openSettings()
    func changeRule(_ path: [String], _ value: Any)
}

/// The menu bar icon and its menu.
final class Tray: NSObject, NSMenuDelegate {
    private let core: Core
    private let apps: AppTracker
    private let health: Health
    private unowned let actions: TrayActions
    private let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    private let menu = NSMenu()
    private var icons: (vietnamese: NSImage, english: NSImage)?

    init(core: Core, apps: AppTracker, health: Health, actions: TrayActions) {
        (self.core, self.apps, self.health, self.actions) = (core, apps, health, actions)
        super.init()
        item.autosaveName = "vkey"
        menu.delegate = self
        item.button?.target = self
        item.button?.action = #selector(clicked)
        item.button?.sendAction(on: [.leftMouseDown, .rightMouseDown])
    }

    /// Left click switches the language; right click or Control-click opens the menu. While the icon
    /// has a badge, every click opens the menu, which says why.
    @objc private func clicked() {
        let event = NSApp.currentEvent
        let wantsMenu = event?.type == .rightMouseDown || event?.modifierFlags.contains(.control) == true
        guard wantsMenu || badge != nil else { return setVietnamese(!core.vietnamese) }
        // The button only opens a menu that is attached, and an attached menu takes every click.
        item.menu = menu
        item.button?.performClick(nil)
        item.menu = nil
    }

    /// Icons are drawn when the settings change, never while typing.
    func reloadIcons() {
        let draw = { [core] mode in IconRenderer.image(IconStyle(core.get(["icon", mode]))) }
        icons = (draw("vietnamese"), draw("english"))
        refresh()
    }

    /// The lock is optional, because it comes with every password. A missing permission always shows.
    private var badge: IconRenderer.Badge? {
        switch health.state {
        case .working: nil
        case .needsPermission: .warning
        case .blocked: core.get(["lock_badge"]) as? Bool == true ? .locked : nil
        }
    }

    func refresh() {
        guard let button = item.button else { return }
        let vietnamese = core.vietnamese
        let icon = vietnamese ? icons?.vietnamese : icons?.english
        button.image = badge.flatMap { badge in icon.map { IconRenderer.badged($0, badge) } } ?? icon
        button.toolTip = health.state.explanation ?? (vietnamese ? "\(appName): Tiếng Việt. Bấm chuột phải để mở menu" : "\(appName): Tiếng Anh. Bấm chuột phải để mở menu")
    }

    // MARK: Menu

    func menuNeedsUpdate(_ menu: NSMenu) {
        menu.removeAllItems()
        addProblems(to: menu)
        let vietnamese = core.vietnamese
        add(to: menu, "Tiếng Việt", checked: vietnamese) { [weak self] in self?.setVietnamese(true) }
        add(to: menu, "Tiếng Anh", checked: !vietnamese) { [weak self] in self?.setVietnamese(false) }
        menu.addItem(.separator())
        let (path, method) = currentMethod()
        for (title, value) in [("VNI", "vni"), ("Telex", "telex")] {
            add(to: menu, title, checked: method == value) { [weak self] in
                self?.actions.changeRule(path, value)
            }
        }
        menu.addItem(.separator())
        addTypingOptions(to: menu)
        menu.addItem(.separator())
        addAppRule(to: menu)
        add(to: menu, "Cài đặt…") { [weak self] in self?.actions.openSettings() }
        menu.addItem(.separator())
        add(to: menu, "Thoát \(appName)") { NSApp.terminate(nil) }
    }

    /// The typing method in use, and the setting it comes from: an app can have its own.
    private func currentMethod() -> (path: [String], method: String?) {
        let own = apps.current.map { ["apps", $0.id.lowercased(), "method"] }
        if let own, let method = core.get(own) as? String { return (own, method) }
        return (["method"], core.get(["method"]) as? String)
    }

    private func addTypingOptions(to menu: NSMenu) {
        let isOn = { [core] name in core.get([name]) as? Bool == true }
        let addOption = { [self] (title: String, name: String, isEnabled: Bool) in
            let wasOn = isOn(name)
            add(to: menu, title, checked: wasOn, action: isEnabled ? { [weak self] in self?.actions.changeRule([name], !wasOn) } : nil)
        }
        addOption("Kiểm tra chính tả", "spell_check", true)
        addOption("Tự động khôi phục với từ sai", "restore_misspelt", isOn("spell_check"))
        addOption("Bật gõ tắt", "macros_enabled", true)
    }

    private func setVietnamese(_ vietnamese: Bool) {
        guard vietnamese != core.vietnamese else { return }
        core.vietnamese = vietnamese
        actions.languageSwitched()
    }

    private func addProblems(to menu: NSMenu) {
        if let explanation = health.state.explanation {
            let isPermission = health.state == .needsPermission
            add(to: menu, explanation, action: isPermission ? { [health] in health.askForPermission() } : nil)
            if let advice = health.state.advice { add(to: menu, advice, action: nil) }
        }
        for app in OtherKeyboards.running() {
            add(to: menu, "\(app.localizedName ?? "Một bộ gõ khác") cũng đang sửa chữ bạn gõ. Thoát ứng dụng đó") {
                app.terminate()
            }
        }
        if menu.numberOfItems > 0 { menu.addItem(.separator()) }
    }

    private func addAppRule(to menu: NSMenu) {
        guard let app = apps.current else { return }
        let id = app.id.lowercased()
        let rule = core.get(["apps", id]) as? [String: Any]
        let pinned = rule?["pinned"] as? Bool ?? false
        // The language now can be a temporary one, or that of our own settings window.
        let remembers = pinned || core.get(["per_app_memory"]) as? Bool == true
        let vietnamese = (remembers ? rule?["vietnamese"] as? Bool : nil) ?? core.vietnamese
        let language = vietnamese ? "tiếng Việt" : "tiếng Anh"
        add(to: menu, "\(app.name): luôn bắt đầu bằng \(language)", checked: pinned) { [weak self] in
            var next = rule ?? [:]
            next["vietnamese"] = vietnamese
            next["pinned"] = !pinned
            self?.actions.changeRule(["apps", id], next)
        }
        menu.addItem(.separator())
    }

    private func add(to menu: NSMenu, _ title: String, checked: Bool = false, action: (() -> Void)?) {
        let item = ActionItem(title: title, run: action)
        item.state = checked ? .on : .off
        menu.addItem(item)
    }
}

/// A menu item that runs a closure. Without one it is only text.
private final class ActionItem: NSMenuItem {
    private let run: (() -> Void)?

    init(title: String, run: (() -> Void)?) {
        self.run = run
        super.init(title: title, action: run == nil ? nil : #selector(fire), keyEquivalent: "")
        target = self
    }

    @available(*, unavailable) required init(coder _: NSCoder) { fatalError("not used") }

    @objc private func fire() { run?() }
}

/// Two Vietnamese keyboards at once would both edit the same keys.
enum OtherKeyboards {
    private static let known = [
        "com.lamquangminh.evkey", "com.tuyenmai.openkey", "org.gonhanh", "com.codetay.xkey", "app.funput",
    ]

    static func running() -> [NSRunningApplication] {
        NSWorkspace.shared.runningApplications.filter { app in
            known.contains { app.bundleIdentifier?.lowercased().hasPrefix($0) == true }
        }
    }
}
