import AppKit

Restart.answerIfAsked()
let app = NSApplication.shared
let delegate = Agent()
app.delegate = delegate
app.run()
