import AppKit

/// Lets the settings window read and change what the agent owns, over a local message port.
final class SettingsServer {
    static let portName = "com.phinbits.phinkey.settings"

    private let core: Core
    private let health: Health
    private let tap: EventTap
    private let onChange: () -> Void
    /// Nil in a build that can't update itself.
    private let updater: Updater?
    private var port: CFMessagePort?

    init(core: Core, health: Health, tap: EventTap, updater: Updater?, onChange: @escaping () -> Void) {
        (self.core, self.health, self.tap, self.onChange) = (core, health, tap, onChange)
        self.updater = updater
        var context = CFMessagePortContext()
        context.info = Unmanaged.passUnretained(self).toOpaque()
        port = CFMessagePortCreateLocal(
            nil, SettingsServer.portName as CFString,
            { _, _, data, info in
                let server = Unmanaged<SettingsServer>.fromOpaque(info!).takeUnretainedValue()
                let reply = server.reply(to: data.map { $0 as Data } ?? Data())
                return Unmanaged.passRetained(Data(JSON.text(reply).utf8) as CFData)
            }, &context, nil)
        guard let port else {
            Log.write("the settings port could not be opened")
            return
        }
        let source = CFMessagePortCreateRunLoopSource(nil, port, 0)
        CFRunLoopAddSource(CFRunLoopGetMain(), source, .commonModes)
    }

    private func reply(to data: Data) -> [String: Any] {
        guard let message = JSON.value(String(decoding: data, as: UTF8.self)) as? [String: Any],
            let command = message["command"] as? String
        else { return ["error": "Cửa sổ cài đặt gửi dữ liệu không đọc được."] }
        do {
            return ["value": try run(command, message)]
        } catch {
            return ["error": error.localizedDescription]
        }
    }

    private func run(_ command: String, _ message: [String: Any]) throws -> Any {
        switch command {
        case "get":
            return core.get([]) ?? NSNull()
        case "set":
            try core.set(part(message, "path"), part(message, "value"))
        case "import_macros":
            let count = core.importMacros(try part(message, "value"))
            onChange()
            return count
        case "recording":
            tap.setPaused(try part(message, "value"))
            return true
        case "status":
            return status()
        case "ask_permission":
            health.askForPermission()
            return true
        case "show":
            SettingsProcess.show()
            return true
        case "import_settings":
            let skipped = try core.importSettings(Backup.checked(message["value"]))
            onChange()
            return ["skipped": skipped]
        case "check_update":
            return afterAnswering { $0.check(asked: true) }
        case "install_update":
            return afterAnswering { $0.install() }
        case "restart_update":
            return afterAnswering { $0.restartNow() }
        case "open_releases":
            return afterAnswering { $0.openReleases() }
        case "show_log":
            Log.reveal()
            return true
        case "draw_icon":
            return try drawIcon(try part(message, "value"))
        case "describe_apps":
            return InstalledApp.describe(try part(message, "value"))
        case "app_id":
            return try InstalledApp.id(at: try part(message, "value"))
        default:
            throw CoreError(errorDescription: "Lệnh lạ: \(command).")
        }
        onChange()
        return true
    }

    /// The window gets its answer first: what follows can take long, or end this process.
    private func afterAnswering(_ act: @escaping (Updater) -> Void) -> Bool {
        if let updater { DispatchQueue.main.async { act(updater) } }
        return true
    }

    private func status() -> [String: Any] {
        var status: [String: Any] = [
            "trusted": health.isTrusted, "problem": health.state.explanation ?? "",
            "has_log": Log.exists, "version": appVersion,
        ]
        // Left out in a build that can't update itself.
        status["update"] = updater?.state.report
        status["tab"] = SettingsProcess.takeRequest()
        return status
    }

    private func drawIcon(_ request: [String: Any]) throws -> Any {
        let isLight = request["light"] as? Bool ?? false
        let icon = IconRenderer.preview(IconStyle(request["style"]), onLight: isLight)
        guard let picture = icon.picture(height: request["size"] as? Int ?? 36) else {
            throw CoreError(errorDescription: "Không vẽ được biểu tượng.")
        }
        return picture
    }

    private func part<T>(_ message: [String: Any], _ name: String) throws -> T {
        guard let part = message[name] as? T else { throw CoreError(errorDescription: "Cửa sổ cài đặt gửi thiếu '\(name)'.") }
        return part
    }
}

/// The other end, used by a second copy of the app.
struct SettingsClient {
    static var isAgentRunning: Bool {
        CFMessagePortCreateRemote(nil, SettingsServer.portName as CFString) != nil
    }

    @discardableResult
    func call(_ command: String) throws -> Any {
        guard let port = CFMessagePortCreateRemote(nil, SettingsServer.portName as CFString) else {
            throw CoreError(errorDescription: "\(appName) chưa chạy. Hãy mở lại \(appName).")
        }
        let message = JSON.text(["command": command])
        var reply: Unmanaged<CFData>?
        let status = CFMessagePortSendRequest(
            port, 0, Data(message.utf8) as CFData, 2, 5, CFRunLoopMode.defaultMode.rawValue, &reply)
        guard status == kCFMessagePortSuccess, let data = reply?.takeRetainedValue() as Data?,
            let answer = JSON.value(String(decoding: data, as: UTF8.self)) as? [String: Any]
        else { throw CoreError(errorDescription: "\(appName) không trả lời (mã \(status)).") }
        if let problem = answer["error"] as? String { throw CoreError(errorDescription: problem) }
        return answer["value"] ?? NSNull()
    }
}
