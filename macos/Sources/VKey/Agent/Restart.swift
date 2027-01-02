import AppKit

/// macOS may not tell a running app that it was granted a permission until the app restarts.
enum Restart {
    static let trustArgument = "--is-trusted"
    private static let restartedArgument = "--restarted"

    static let happened = CommandLine.arguments.contains(restartedArgument)

    private static let replacedArgument = "--replaced="
    /// Where the app that this one replaced waits to be removed, after an update.
    static let replacedName = CommandLine.arguments.first { $0.hasPrefix(replacedArgument) }
        .map { String($0.dropFirst(replacedArgument.count)) }

    private static let updateAskedArgument = "--update-asked"
    /// The user asked for the restart that followed an update, so they want to see how it went.
    static let updateAsked = CommandLine.arguments.contains(updateAskedArgument)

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
    static func now(replaced: String? = nil, asked: Bool = false) throws {
        // An update nobody asked for goes on quietly, without the settings window.
        var arguments = [replaced.map { replacedArgument + $0 } ?? restartedArgument]
        if asked { arguments.append(updateAskedArgument) }
        let starter = Process()
        starter.executableURL = URL(fileURLWithPath: "/bin/sh")
        starter.arguments = [
            "-c", "while kill -0 $0 2>/dev/null; do sleep 0.1; done; exec /usr/bin/open -n \"$@\"",
            String(ProcessInfo.processInfo.processIdentifier), Bundle.main.bundlePath,
            "--args",
        ] + arguments
        try starter.run()
        // The new copy opens its own.
        SettingsProcess.close()
        NSApp.terminate(nil)
    }
}
