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

    enum Shape { case none, outline, filled }

    var shape: Shape {
        get { !background.isEmpty ? .filled : outline ? .outline : .none }
        set {
            outline = newValue == .outline
            background = newValue == .filled ? IconStyle.automatic : ""
        }
    }

    init(_ json: Any?) {
        guard let json = json as? [String: Any] else { return }
        kind = json["kind"] as? String ?? kind
        value = json["value"] as? String ?? value
        foreground = json["foreground"] as? String ?? foreground
        background = json["background"] as? String ?? background
        outline = json["outline"] as? Bool ?? outline
    }

    init(kind: String = "text", _ value: String, shape: Shape = .none, background: String? = nil) {
        (self.kind, self.value) = (kind, value)
        self.shape = shape
        if let background { self.background = background }
    }

    var json: [String: Any] {
        ["kind": kind, "value": value, "foreground": foreground, "background": background, "outline": outline]
    }
}
