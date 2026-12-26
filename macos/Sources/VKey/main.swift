import AppKit

Restart.answerIfAsked()
let app = NSApplication.shared
// The settings window runs as its own process: SwiftUI keeps tens of megabytes after its window
// closes, and the part that stays running all day should not carry that.
let delegate: NSApplicationDelegate = CommandLine.arguments.contains("--settings") ? SettingsApp() : Agent()
app.delegate = delegate
app.run()
