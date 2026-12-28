import AppKit
import SwiftUI

/// The settings window's own process. It quits with its window.
final class SettingsApp: NSObject, NSApplicationDelegate {
    static let welcomeArgument = "--welcome"
    private var window: NSWindow!
    private var tabRequests: NSObjectProtocol?

    func applicationDidFinishLaunching(_: Notification) {
        NSApp.setActivationPolicy(.regular)
        NSApp.mainMenu = menu()
        let isWelcome = CommandLine.arguments.contains(SettingsApp.welcomeArgument)
        window = NSWindow(contentViewController: isWelcome ? welcome() : tabs())
        if let tabs = window.contentViewController as? SettingsTabs { followRequests(tabs) }
        window.styleMask = [.titled, .closable, .miniaturizable]
        window.toolbarStyle = .preference
        window.center()
        window.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
    }

    /// Choosing "Cài đặt…" again only activates this app, which leaves a minimised window in the Dock.
    func applicationDidBecomeActive(_: Notification) {
        if let window, window.isMiniaturized { window.deminiaturize(nil) }
    }

    func applicationShouldTerminateAfterLastWindowClosed(_: NSApplication) -> Bool { true }

    /// The menu can ask for a tab when it starts the window, and again while it is open.
    private func followRequests(_ tabs: SettingsTabs) {
        let asked = CommandLine.arguments.first { $0.hasPrefix(SettingsTab.argument) }
        tabs.show(asked.map { String($0.dropFirst(SettingsTab.argument.count)) })
        tabRequests = DistributedNotificationCenter.default().addObserver(
            forName: SettingsTab.request, object: nil, queue: .main
        ) { [weak tabs] in tabs?.show($0.object as? String) }
    }

    private func welcome() -> NSViewController {
        let host = NSHostingController(rootView: WelcomePage(model: SettingsModel()))
        host.title = "Chào mừng đến với \(appName)"
        return host
    }

    private func tabs() -> NSTabViewController {
        let model = SettingsModel()
        let tabs = SettingsTabs()
        tabs.tabStyle = .toolbar
        tabs.canPropagateSelectedChildViewControllerTitle = false
        tabs.title = "Cài đặt \(appName)"
        let add = { (title: String, symbol: String, page: AnyView) in
            let host = NSHostingController(rootView: SettingsPage(model: model, content: page))
            host.sizingOptions = .preferredContentSize
            let item = NSTabViewItem(viewController: host)
            item.label = title
            item.image = NSImage(systemSymbolName: symbol, accessibilityDescription: nil)
            tabs.addTabViewItem(item)
        }
        for tab in SettingsTab.allCases {
            switch tab {
            case .general: add("Chung", "gearshape", AnyView(GeneralPage(model: model)))
            case .apps: add("Ứng dụng", "square.grid.2x2", AnyView(AppsPage(model: model)))
            case .macros: add("Gõ tắt", "text.badge.plus", AnyView(MacrosPage(model: model)))
            case .advanced: add("Nâng cao", "slider.horizontal.3", AnyView(AdvancedPage(model: model)))
            }
        }
        return tabs
    }

    /// Without an Edit menu, copy and paste shortcuts do nothing in text fields.
    private func menu() -> NSMenu {
        let bar = NSMenu()
        let add = { (title: String, items: [(String, Selector, String)]) in
            let menu = NSMenu(title: title)
            for (name, action, key) in items { menu.addItem(withTitle: name, action: action, keyEquivalent: key) }
            let item = NSMenuItem()
            item.submenu = menu
            bar.addItem(item)
        }
        add(appName, [("Đóng", #selector(NSWindow.performClose), "w"), ("Đóng Cài đặt", #selector(NSApplication.terminate), "q")])
        add("Sửa", [
            ("Hoàn tác", Selector(("undo:")), "z"), ("Cắt", #selector(NSText.cut), "x"), ("Sao chép", #selector(NSText.copy(_:)), "c"),
            ("Dán", #selector(NSText.paste), "v"), ("Chọn tất cả", #selector(NSText.selectAll), "a"),
        ])
        return bar
    }
}
