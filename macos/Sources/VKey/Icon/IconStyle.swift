import Foundation

/// How one language's icon looks. Mirrors `IconStyle` in the core.
struct IconStyle: Equatable {
    var kind = "text"
    var value = ""
    var foreground = ""
    var background = ""
    var outline = false

    /// A background that takes the menu bar's own colour.
    static let automatic = "auto"
    /// Backgrounds that make the icon a keyboard key.
    static let redKey = "key-red"
    static let blueKey = "key-blue"

    enum Shape { case none, outline, filled }

    var shape: Shape { !background.isEmpty ? .filled : outline ? .outline : .none }

    init(_ json: Any?) {
        guard let json = json as? [String: Any] else { return }
        kind = json["kind"] as? String ?? kind
        value = json["value"] as? String ?? value
        foreground = json["foreground"] as? String ?? foreground
        background = json["background"] as? String ?? background
        outline = json["outline"] as? Bool ?? outline
    }
}
