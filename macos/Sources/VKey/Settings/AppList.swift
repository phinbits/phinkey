import SwiftUI

/// Reads an app's entry in the settings.
enum AppRule {
    /// VKey adds an entry for every app you type in; only some hold a choice of yours.
    static func isCustomised(_ entry: Any) -> Bool {
        guard let rule = entry as? [String: Any] else { return false }
        return rule["pinned"] as? Bool == true || rule["method"] is String || rule["no_capitals"] as? Bool == true
            || rule["output"] as? String ?? "auto" != "auto" || rule["delay_ms"] as? Int ?? 0 != 0
    }

    /// What the app has of its own besides the language, in a few words.
    static func note(_ entry: Any?) -> String {
        let rule = entry as? [String: Any] ?? [:]
        var parts: [String] = []
        if let method = rule["method"] as? String { parts.append(method == "telex" ? "Telex" : "VNI") }
        if rule["no_capitals"] as? Bool == true { parts.append("không viết hoa") }
        if rule["output"] as? String ?? "auto" != "auto" || rule["delay_ms"] as? Int ?? 0 != 0 { parts.append("cách ghi riêng") }
        return parts.joined(separator: ", ")
    }
}

struct AppRow: Identifiable {
    let id: String
    let name: String
    let path: String?
    var isInstalled: Bool { path != nil }

    init(_ id: String) {
        self.id = id
        let url = NSWorkspace.shared.urlForApplication(withBundleIdentifier: id)
        path = url?.path
        name = url?.deletingPathExtension().lastPathComponent ?? id
    }

    static func inOrder(_ a: AppRow, _ b: AppRow) -> Bool {
        a.isInstalled != b.isInstalled ? a.isInstalled : a.name.localizedCaseInsensitiveCompare(b.name) == .orderedAscending
    }
}

struct AppLabel: View {
    let row: AppRow
    let note: String

    var body: some View {
        HStack(spacing: 8) {
            Group {
                if let path = row.path {
                    Image(nsImage: NSWorkspace.shared.icon(forFile: path)).resizable()
                } else {
                    Image(systemName: "questionmark.app.dashed").resizable().foregroundStyle(.secondary)
                }
            }
            .frame(width: 20, height: 20)
            Text(row.name).lineLimit(1).truncationMode(.middle).foregroundStyle(row.isInstalled ? .primary : .secondary)
            Text(row.isInstalled ? note : "Chưa cài").font(.callout).foregroundStyle(.secondary).lineLimit(1)
        }
        .help(row.id)
    }
}

struct AppLanguagePicker: View {
    @ObservedObject var model: SettingsModel
    let id: String
    let onChange: (String) -> Void

    private enum Language { case last, vietnamese, english }

    private var rule: [String: Any] { model.value("apps", id, default: [:]) }

    var body: some View {
        Picker("Ngôn ngữ", selection: language) {
            Text(lastUsed).tag(Language.last)
            Divider()
            Text("Luôn là tiếng Việt").tag(Language.vietnamese)
            Text("Luôn là tiếng Anh").tag(Language.english)
        }
        .labelsHidden()
    }

    private var lastUsed: String {
        guard model.value("per_app_memory", default: true) else { return "Như các ứng dụng khác" }
        return (rule["vietnamese"] as? Bool).map { "Lần trước: \($0 ? "Tiếng Việt" : "Tiếng Anh")" } ?? "Lần trước"
    }

    private var language: Binding<Language> {
        Binding(
            get: {
                guard rule["pinned"] as? Bool == true, let vietnamese = rule["vietnamese"] as? Bool else { return .last }
                return vietnamese ? .vietnamese : .english
            },
            set: { language in
                onChange(id)
                var next = rule
                next["pinned"] = language != .last
                if language != .last { next["vietnamese"] = language == .vietnamese }
                model.set(["apps", id], next)
            })
    }
}
