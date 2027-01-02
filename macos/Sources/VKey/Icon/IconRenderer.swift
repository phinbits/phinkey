import AppKit

/// Draws the menu bar icon.
enum IconRenderer {
    private static let height: CGFloat = 18
    private static let boxHeight: CGFloat = 16
    private static let padding: CGFloat = 4
    /// A letter or symbol without a box. As high as the box, it would look larger than other icons.
    private static let bareHeight: CGFloat = 14
    /// A long text or a wide picture must not push the other icons off the menu bar.
    private static let maxWidth: CGFloat = 72

    /// Why typing doesn't work, or that there is a newer version.
    enum Badge {
        case locked, warning, update

        fileprivate var symbol: String {
            switch self {
            case .locked: "lock.fill"
            case .warning: "exclamationmark.triangle.fill"
            case .update: "circle.fill"
            }
        }

        /// A dot says less than a sign, so it is smaller.
        fileprivate var pointSize: CGFloat { self == .update ? 6 : 9 }

        fileprivate func description(of icon: NSImage) -> String {
            guard self == .update else { return "\(appName) chưa gõ được" }
            return "\(icon.accessibilityDescription ?? appName), có bản mới"
        }
    }

    /// Adds a badge in the bottom right corner. The icon gets wider, so that its letter stays readable.
    static func badged(_ icon: NSImage, _ badge: Badge) -> NSImage {
        let configuration = NSImage.SymbolConfiguration(pointSize: badge.pointSize, weight: .bold)
        let symbol = NSImage(systemSymbolName: badge.symbol, accessibilityDescription: nil)!.withSymbolConfiguration(configuration)!
        // An icon with its own colours can't follow the menu bar, so its badge has to stand out on any.
        let mark = icon.isTemplate ? symbol : tinted(symbol, .systemYellow)
        let edge = tinted(symbol, .black)
        let size = NSSize(width: icon.size.width + ceil(symbol.size.width / 2), height: height)
        let image = NSImage(size: size, flipped: false) { bounds in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            context.beginTransparencyLayer(auxiliaryInfo: nil)
            icon.draw(in: NSRect(origin: .zero, size: icon.size))
            let corner = NSRect(origin: NSPoint(x: bounds.maxX - symbol.size.width - 1, y: 0), size: symbol.size)
            for angle in stride(from: 0, to: 2 * CGFloat.pi, by: .pi / 8) {
                let place = corner.offsetBy(dx: cos(angle), dy: sin(angle))
                edge.draw(in: place, from: .zero, operation: icon.isTemplate ? .destinationOut : .sourceOver, fraction: 1)
            }
            mark.draw(in: corner)
            context.endTransparencyLayer()
            return true
        }
        image.isTemplate = icon.isTemplate
        image.accessibilityDescription = badge.description(of: icon)
        return image
    }

    /// What the menu bar shows for a language. VoiceOver reads the language, which is what the icon
    /// tells: the value can be a symbol's name or a whole picture as text.
    static func barIcon(_ style: IconStyle, vietnamese: Bool) -> NSImage {
        let icon = image(style)
        icon.accessibilityDescription = "\(appName): \(vietnamese ? "Tiếng Việt" : "Tiếng Anh")"
        return icon
    }

    static func image(_ style: IconStyle) -> NSImage {
        if KeySign.of(style, size: boxHeight) != nil { return keyImage(style) }
        let foreground = color(style.foreground)
        let isAutomatic = style.background == IconStyle.automatic
        let hasOwn = hasOwnColours(style)
        let cutsOut = isAutomatic && !hasOwn
        // What has its own colours can't follow the menu bar, so its box and line have to suit any.
        let fill = color(isAutomatic && hasOwn ? "#FFFFFF" : style.background)
        let tint = foreground ?? fill.map(contrast) ?? (hasOwn ? .gray : .black)
        let content = content(style, tint: tint)
        let shrink = min(1, maxWidth / max(content.size.width, 1))
        let size = NSSize(width: content.size.width * shrink, height: content.size.height * shrink)
        let width = max(height, ceil(size.width) + (style.shape == .none ? 0 : padding * 2))
        let image = NSImage(size: NSSize(width: width, height: height), flipped: false) { bounds in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            context.beginTransparencyLayer(auxiliaryInfo: nil)
            drawBox(style, in: bounds, fill: cutsOut ? tint : fill, line: tint)
            // An automatic badge is one colour, so its letter is a hole that shows the menu bar.
            if cutsOut { context.setBlendMode(.destinationOut) }
            let origin = NSPoint(x: bounds.midX - size.width / 2, y: bounds.midY - size.height / 2)
            context.beginTransparencyLayer(auxiliaryInfo: nil)
            content.draw(in: NSRect(origin: origin, size: size))
            context.endTransparencyLayer()
            context.endTransparencyLayer()
            return true
        }
        // A template image is recoloured by macOS to suit the menu bar. Any chosen colour rules that out.
        image.isTemplate = foreground == nil && fill == nil && !hasOwn
        return image
    }

    /// A keyboard key in its own colours, so never a template.
    private static func keyImage(_ style: IconStyle) -> NSImage {
        let image = NSImage(size: NSSize(width: height, height: height), flipped: false) { bounds in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            // Asked for here, so that each screen gets the drawing for its own pixels.
            let scale = abs(context.convertToDeviceSpace(CGSize(width: 1, height: 1)).width)
            guard let sign = KeySign.of(style, size: boxHeight * scale) else { return false }
            let box = bounds.insetBy(dx: (height - boxHeight) / 2, dy: (height - boxHeight) / 2)
            let ink = color(style.foreground) ?? sign.ink
            context.saveGState()
            context.translateBy(x: box.minX, y: box.maxY)
            context.scaleBy(x: 1 / scale, y: -1 / scale)
            sign.draw(in: context, ink: ink)
            context.restoreGState()
            if sign.letter.isEmpty {
                drawOnFace(style, box: box, lip: sign.lip / scale, ink: ink)
            }
            return true
        }
        image.isTemplate = false
        return image
    }

    /// What has no drawing of its own, centred on the key's face.
    private static func drawOnFace(_ style: IconStyle, box: NSRect, lip: CGFloat, ink: NSColor) {
        let content = content(style, tint: ink)
        let shrink = min(1, 12 / max(content.size.width, 1), 10 / max(content.size.height, 1))
        let size = NSSize(width: content.size.width * shrink, height: content.size.height * shrink)
        let origin = NSPoint(x: box.midX - size.width / 2, y: box.maxY - (box.height - lip + size.height) / 2)
        content.draw(in: NSRect(origin: origin, size: size))
    }

    /// The icon as the menu bar shows it. macOS colours a template only there.
    static func preview(_ style: IconStyle, onLight isLight: Bool) -> NSImage {
        let icon = image(style)
        return icon.isTemplate ? tinted(icon, isLight ? .black : .white) : icon
    }

    private static func drawBox(_ style: IconStyle, in bounds: NSRect, fill: NSColor?, line: NSColor) {
        let lineWidth: CGFloat = style.outline ? 1.5 : 0
        let margin = (height - boxHeight) / 2
        let box = bounds.insetBy(dx: lineWidth / 2, dy: margin + lineWidth / 2)
        let path = NSBezierPath(roundedRect: box, xRadius: 4, yRadius: 4)
        if let fill {
            fill.setFill()
            path.fill()
        }
        if style.outline {
            line.setStroke()
            path.lineWidth = lineWidth
            path.stroke()
        }
    }

    private static func hasOwnColours(_ style: IconStyle) -> Bool {
        // A picture with a foreground is its shape in one colour, as a symbol is.
        style.kind == "image" && style.foreground.isEmpty || style.kind == "text" && isEmoji(style.value)
    }

    private static func isEmoji(_ text: String) -> Bool {
        text.unicodeScalars.contains { $0.properties.isEmojiPresentation }
    }

    private static func content(_ style: IconStyle, tint: NSColor) -> NSImage {
        let isBoxed = style.shape != .none
        switch style.kind {
        case "image":
            guard let image = NSImage.own(style.value), image.size.height > 0 else { break }
            let tall = isBoxed ? boxHeight - 4 : boxHeight
            image.size = NSSize(width: image.size.width * tall / image.size.height, height: tall)
            return style.foreground.isEmpty ? image : tinted(image, tint)
        case "symbol":
            let configuration = NSImage.SymbolConfiguration(pointSize: isBoxed ? 11 : bareHeight, weight: .medium)
            guard let image = NSImage(systemSymbolName: style.value, accessibilityDescription: nil) else { break }
            return tinted(image.withSymbolConfiguration(configuration) ?? image, tint)
        default:
            let bare = isEmoji(style.value) ? boxHeight : bareHeight
            return text(style.value, tint, tall: isBoxed ? 10 : bare)
        }
        // A missing file or an unknown symbol name still has to leave something to click.
        return text("?", tint, tall: 10)
    }

    /// Colours what is drawn and leaves the holes open, such as the letter in `v.square.fill`.
    private static func tinted(_ image: NSImage, _ tint: NSColor) -> NSImage {
        NSImage(size: image.size, flipped: false) { bounds in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            context.beginTransparencyLayer(auxiliaryInfo: nil)
            image.draw(in: bounds)
            tint.set()
            bounds.fill(using: .sourceAtop)
            context.endTransparencyLayer()
            return true
        }
    }

    /// Capital letters come out `tall` points high, and smaller only when marks or tails would not fit.
    /// The image is as large as the letters themselves, so that centring it centres them.
    private static func text(_ value: String, _ tint: NSColor, tall: CGFloat) -> NSImage {
        let value = value.isEmpty ? "?" : value
        let size = isEmoji(value) ? tall : tall / font(100).capHeight * 100
        var (line, letters) = measure(value, tint, size)
        if letters.height > height { (line, letters) = measure(value, tint, size * height / letters.height) }
        return NSImage(size: letters.size, flipped: false) { _ in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            context.textPosition = CGPoint(x: -letters.minX, y: -letters.minY)
            CTLineDraw(line, context)
            return true
        }
    }

    private static func font(_ size: CGFloat) -> NSFont { .systemFont(ofSize: size, weight: .heavy) }

    private static func measure(_ value: String, _ tint: NSColor, _ size: CGFloat) -> (CTLine, CGRect) {
        let attributes: [NSAttributedString.Key: Any] = [
            .font: font(size), .foregroundColor: tint,
        ]
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: value, attributes: attributes))
        let letters = CTLineGetBoundsWithOptions(line, .useGlyphPathBounds)
        // An emoji has no outline to measure.
        return (line, letters.isEmpty ? CTLineGetBoundsWithOptions(line, []) : letters)
    }

    /// Reads `#RRGGBB`.
    static func color(_ hex: String) -> NSColor? {
        guard hex.hasPrefix("#"), hex.count == 7, let value = Int(hex.dropFirst(), radix: 16) else { return nil }
        let part = { (shift: Int) in CGFloat((value >> shift) & 0xFF) / 255 }
        return NSColor(srgbRed: part(16), green: part(8), blue: part(0), alpha: 1)
    }

    private static func contrast(to color: NSColor) -> NSColor {
        let luminance = 0.299 * color.redComponent + 0.587 * color.greenComponent + 0.114 * color.blueComponent
        return luminance > 0.6 ? .black : .white
    }
}
