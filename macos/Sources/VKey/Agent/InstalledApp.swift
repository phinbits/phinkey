import AppKit

/// What the settings window shows of the apps it lists.
enum InstalledApp {
    private static let iconHeight = 40

    /// The name and icon of each app that is installed.
    static func describe(_ ids: [String]) -> [String: Any] {
        Dictionary(uniqueKeysWithValues: Set(ids).compactMap { id in
            guard let url = NSWorkspace.shared.urlForApplication(withBundleIdentifier: id) else { return nil }
            var app: [String: Any] = ["name": url.deletingPathExtension().lastPathComponent]
            app["icon"] = NSWorkspace.shared.icon(forFile: url.path).picture(height: iconHeight)
            return (id, app)
        })
    }

    static func id(at path: String) throws -> String {
        guard let id = Bundle(path: path)?.bundleIdentifier else {
            throw CoreError(errorDescription: "Không đọc được ứng dụng này.")
        }
        return id.lowercased()
    }
}
