/// Where an update is. The menu, the icon and the settings window each show it.
enum UpdateState: Equatable {
    case idle, checking, latest, checkFailed
    /// `ready` is downloaded and waits to take our place, `restarting` does so because the user asked.
    case available(String), installing(String), ready(String), restarting(String), installFailed(String)
    /// The app can't be replaced where it is, so the new version has to be downloaded by hand.
    case cannotReplace(String)

    /// The newer version, while one is known.
    var newer: String? {
        switch self {
        case .idle, .checking, .latest, .checkFailed: nil
        case .available(let version), .installing(let version), .ready(let version),
            .restarting(let version), .installFailed(let version), .cannotReplace(let version):
            version
        }
    }

    /// What the settings window is told, in the words Windows uses too.
    var report: [String: String] {
        let name =
            switch self {
            case .idle: "idle"
            case .checking: "checking"
            case .latest: "latest"
            case .checkFailed: "check_failed"
            case .available: "available"
            case .installing: "installing"
            case .ready: "ready"
            case .restarting: "restarting"
            case .installFailed: "install_failed"
            case .cannotReplace: "cannot_replace"
            }
        var report = ["state": name]
        report["version"] = newer
        return report
    }
}
