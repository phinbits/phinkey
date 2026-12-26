import SwiftUI

/// What every tab shares: the notice when VKey can't type, and the page below it.
struct SettingsPage: View {
    @ObservedObject var model: SettingsModel
    let content: AnyView
    static let width: CGFloat = 680
    /// What the screen leaves for a page below the title and the tabs. The window follows the page.
    private static var tallest: CGFloat { (NSScreen.main?.visibleFrame.height ?? 800) - 90 }

    var body: some View {
        VStack(spacing: 0) {
            if !model.problem.isEmpty { notice }
            // Only a screen too short for the page makes it scroll.
            ViewThatFits(in: .vertical) {
                content
                ScrollView { content }
            }
        }
        .frame(width: SettingsPage.width)
        .frame(maxHeight: SettingsPage.tallest, alignment: .top)
    }

    private var notice: some View {
        HStack {
            Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(.yellow)
            Text(model.problem)
            Spacer()
            if !model.isTrusted { Button("Cấp quyền…") { model.askForPermission() } }
        }
        .padding(12)
        .background(.quaternary)
    }
}
