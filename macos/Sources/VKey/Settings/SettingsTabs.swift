import AppKit

/// Makes the window as tall as the page it shows, but no taller than the screen.
final class SettingsTabs: NSTabViewController {
    override func viewDidAppear() {
        super.viewDidAppear()
        fit(animated: false)
    }

    override func tabView(_ tabView: NSTabView, didSelect item: NSTabViewItem?) {
        super.tabView(tabView, didSelect: item)
        fit(animated: true)
    }

    override func preferredContentSizeDidChange(for page: NSViewController) {
        super.preferredContentSizeDidChange(for: page)
        if page === selectedPage { fit(animated: true) }
    }

    /// A sheet belongs to the page under it, so while one is open the tab stays.
    func show(_ name: String?) {
        guard let tab = name.flatMap(SettingsTab.init), let index = SettingsTab.allCases.firstIndex(of: tab),
            view.window?.attachedSheet == nil
        else { return }
        selectedTabViewItemIndex = index
    }

    private var selectedPage: NSViewController? {
        tabViewItems.indices.contains(selectedTabViewItemIndex) ? tabViewItems[selectedTabViewItemIndex].viewController : nil
    }

    private func fit(animated: Bool) {
        guard let window = view.window, let wanted = selectedPage?.preferredContentSize, wanted.height > 0 else { return }
        var frame = window.frame
        let bars = frame.height - window.contentLayoutRect.height
        let space = window.screen?.visibleFrame ?? frame
        frame.size.height = min(wanted.height + bars, space.height)
        // The top stays where it is, unless the bottom would leave the screen.
        frame.origin.y = max(window.frame.maxY - frame.height, space.minY)
        window.setFrame(frame, display: true, animate: animated)
    }
}
