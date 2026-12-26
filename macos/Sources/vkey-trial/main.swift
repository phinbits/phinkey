import AppKit

// vkey-trial <pid> <address|focused|file> [runs] [gap ms] [file]
//
// Types into the app with that process ID, which must be in front, and checks what arrives.
// Works with whichever keyboard app is running, so EVKey can be measured the same way.

func fail(_ message: String) -> Never {
    FileHandle.standardError.write(Data((message + "\n").utf8))
    exit(1)
}

let arguments = CommandLine.arguments
guard arguments.count >= 3, let pid = pid_t(arguments[1]), let field = Field(rawValue: arguments[2]) else {
    fail("usage: vkey-trial <pid> <address|focused|file> [runs] [gap ms] [file]")
}
let runs = arguments.count > 3 ? Int(arguments[3]) ?? 100 : 100
let gap = arguments.count > 4 ? useconds_t(arguments[4]) ?? 40 : 40
let session = CGSessionCopyCurrentDictionary() as? [String: Any]
guard session?["CGSSessionScreenIsLocked"] == nil else { fail("the screen is locked") }
guard AXIsProcessTrusted() else { fail("this terminal needs the Accessibility permission") }

let trial = Trial(
    keyboard: Keyboard(target: pid, gap: gap * 1000), field: field, file: arguments.count > 5 ? arguments[5] : nil)
let clipboard = NSPasteboard.general.string(forType: .string)
func restoreClipboard() {
    guard let clipboard, field != .file else { return }
    NSPasteboard.general.clearContents()
    NSPasteboard.general.setString(clipboard, forType: .string)
}
var failures = 0
do {
    for (keys, want) in Trial.cases {
        var wrong: [String: Int] = [:]
        for _ in 0..<runs {
            let got = try trial.run(keys)
            if got != want { wrong[got, default: 0] += 1 }
        }
        let count = wrong.values.reduce(0, +)
        failures += count
        print("\(keys) -> \(want): \(runs - count)/\(runs)", wrong.isEmpty ? "" : "wrong: \(wrong)")
    }
} catch {
    restoreClipboard()
    fail(error.localizedDescription)
}
restoreClipboard()
exit(failures == 0 ? 0 : 1)
