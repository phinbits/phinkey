import AppKit

extension NSMenu {
    func add(_ items: [MenuItem], run: @escaping (MenuCommand) -> Void) {
        for item in items {
            guard !item.isLine else {
                addItem(.separator())
                continue
            }
            let command = item.enabled ? item.command : nil
            let drawn = ActionItem(title: item.title, run: command.map { command in { run(command) } })
            drawn.state = item.checked ? .on : .off
            if !item.items.isEmpty {
                let inside = NSMenu()
                inside.add(item.items, run: run)
                drawn.submenu = inside
            }
            addItem(drawn)
        }
    }
}

/// A menu item that runs a closure. Without one it is only text.
final class ActionItem: NSMenuItem {
    private let run: (() -> Void)?

    init(title: String, run: (() -> Void)?) {
        self.run = run
        super.init(title: title, action: run == nil ? nil : #selector(fire), keyEquivalent: "")
        target = self
    }

    @available(*, unavailable) required init(coder _: NSCoder) { fatalError("not used") }

    @objc private func fire() { run?() }
}
