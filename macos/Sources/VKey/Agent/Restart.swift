import AppKit

/// macOS may not tell a running app that it was granted a permission until the app restarts.
enum Restart {
    private static let trustArgument = "--is-trusted"
    private static let restartedArgument = "--restarted"

    static let happened = CommandLine.arguments.contains(restartedArgument)

    /// Ends this process if it was only started to answer `isNewCopyTrusted`.
    static func answerIfAsked() {
        if CommandLine.arguments.contains(trustArgument) { exit(AXIsProcessTrusted() ? 0 : 1) }
    }

    static func isNewCopyTrusted(then answer: @escaping (Bool) -> Void) throws {
        let copy = Process()
        copy.executableURL = Bundle.main.executableURL
        copy.arguments = [trustArgument]
        copy.terminationHandler = { copy in
            let trusted = copy.terminationReason == .exit && copy.terminationStatus == 0
            DispatchQueue.main.async { answer(trusted) }
        }
        try copy.run()
    }

    /// The new copy starts once this one is gone: two would find each other and the new one would quit.
    static func now() throws {
        let starter = Process()
        starter.executableURL = URL(fileURLWithPath: "/bin/sh")
        starter.arguments = [
            "-c", "while kill -0 $0 2>/dev/null; do sleep 0.1; done; exec /usr/bin/open -n \"$1\" --args \"$2\"",
            String(ProcessInfo.processInfo.processIdentifier), Bundle.main.bundlePath, restartedArgument,
        ]
        try starter.run()
        // The new copy opens its own.
        SettingsProcess.close()
        SettingsTrial.close()
        NSApp.terminate(nil)
    }
}
