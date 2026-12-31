import AppKit

protocol TrayActions: AnyObject {
    func languageSwitched()
    func settingsChanged()
    func changeRule(_ path: [String], _ value: Any)
}

/// The menu bar icon and its menu.
final class Tray: NSObject, NSMenuDelegate {
    private let core: Core
    private let apps: AppTracker
    private let health: Health
    private let runner: MenuRunner
    private let updater: Updater?
    private let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    private let menu = NSMenu()
    private var isMenuOpen = false
    private var clicks: IconClicks!
    private var icons: (vietnamese: NSImage, english: NSImage)?

    init(core: Core, apps: AppTracker, health: Health, updater: Updater?, actions: TrayActions) {
        (self.core, self.apps, self.health, self.updater) = (core, apps, health, updater)
        runner = MenuRunner(core: core, apps: apps, actions: actions, updater: updater)
        super.init()
        item.autosaveName = "vkey"
        menu.delegate = self
        clicks = IconClicks(item: item) { [weak self] wantsMenu in self?.clicked(wantsMenu: wantsMenu) }
        // Only VoiceOver and the keyboard still press the button itself.
        item.button?.target = self
        item.button?.action = #selector(pressed)
        updater?.showMenu = { [weak self] in self?.showMenuAgain() }
        updater?.isBusy = { [weak self] in
            self?.isMenuOpen == true || NSApp.modalWindow != nil || SettingsProcess.isOpen
        }
    }

    private func showMenuAgain() {
        // Not from the main queue, which would stand still while the menu is open.
        RunLoop.main.perform { [weak self] in
            guard let self, !isMenuOpen, NSApp.modalWindow == nil else { return }
            clicks.open(menu)
        }
    }

    func menuWillOpen(_: NSMenu) { isMenuOpen = true }

    func menuDidClose(_: NSMenu) { isMenuOpen = false }

    @objc private func pressed() { clicked(wantsMenu: false) }

    /// Left click switches the language; right click or Control-click opens the menu. While the icon
    /// has a badge, every click opens the menu, which says why.
    private func clicked(wantsMenu: Bool) {
        guard wantsMenu || badge != nil else { return runner.setVietnamese(!core.vietnamese) }
        clicks.open(menu)
    }

    /// Icons are drawn when the settings change, never while typing.
    func reloadIcons() {
        let draw = { [core] mode, vietnamese in
            IconRenderer.barIcon(IconStyle(core.get(["icon", mode])), vietnamese: vietnamese)
        }
        icons = (draw("vietnamese", true), draw("english", false))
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
        let settings = MenuSettings(core)
        menu.add(trayMenu(settings, menuState)) { [runner] in runner.run($0) }
        // After the menu is made, so that it says nothing about a look nobody asked for.
        updater?.menuShown(automatic: settings.flag("check_updates"))
    }

    private var menuState: MenuState {
        MenuState(
            app: apps.current.map { ($0.id.lowercased(), $0.name) }, vietnamese: core.vietnamese,
            hasLog: Log.exists, update: updater?.state)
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

    private func add(to menu: NSMenu, _ title: String, action: (() -> Void)?) {
        menu.addItem(ActionItem(title: title, run: action))
    }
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
