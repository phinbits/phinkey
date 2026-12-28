import AppKit

/// The mouse clicks on the menu bar icon, taken before its button sees them. The button drops a click
/// made while another display is in use, and the click after a menu it was made to open.
final class IconClicks {
    private let item: NSStatusItem
    private var monitor: Any?

    init(item: NSStatusItem, onClick: @escaping (_ wantsMenu: Bool) -> Void) {
        self.item = item
        let types: NSEvent.EventTypeMask = [.leftMouseDown, .leftMouseUp, .rightMouseDown, .rightMouseUp]
        monitor = NSEvent.addLocalMonitorForEvents(matching: types) { event in
            // Command-drag moves the icon, which macOS does itself.
            guard let window = event.window, window === item.button?.window, !event.modifierFlags.contains(.command)
            else { return event }
            // On release: a menu opened by the press can close again while macOS changes displays.
            let isRight = event.type == .rightMouseUp
            if isRight || event.type == .leftMouseUp {
                let wantsMenu = isRight || event.modifierFlags.contains(.control)
                // Not on the main queue, which would stand still while a menu is open.
                RunLoop.main.perform { onClick(wantsMenu) }
            }
            return nil
        }
    }

    deinit { monitor.map(NSEvent.removeMonitor) }

    func open(_ menu: NSMenu) {
        guard let button = item.button, let window = button.window else { return }
        button.highlight(true)
        menu.popUp(positioning: nil, at: NSPoint(x: window.frame.minX, y: window.frame.minY - 5), in: nil)
        button.highlight(false)
    }
}
