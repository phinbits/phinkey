import AppKit
import CVKey

/// The key the core describes, in pixels from the top left of its box.
struct KeySign {
    private let tile: [CGPoint]
    let letter: [CGPoint]
    let lip: CGFloat
    private let size: CGFloat
    private let face: (top: NSColor, bottom: NSColor)
    private let side: NSColor
    private let edge: NSColor
    let ink: NSColor

    static func of(_ style: IconStyle, size: CGFloat) -> KeySign? {
        var sign = vk_key_sign()
        let letter = style.kind == "text" ? style.value : ""
        guard vk_key_sign_of(style.background, Float(size), letter, &sign) else { return nil }
        let points = { (bytes: UnsafeRawBufferPointer, count: Int) in
            let numbers = bytes.bindMemory(to: Float.self)
            return (0..<count).map { CGPoint(x: CGFloat(numbers[$0 * 2]), y: CGFloat(numbers[$0 * 2 + 1])) }
        }
        let colour = { (rgb: UInt32) in
            NSColor(
                srgbRed: CGFloat(rgb >> 16) / 255, green: CGFloat(rgb >> 8 & 0xFF) / 255,
                blue: CGFloat(rgb & 0xFF) / 255, alpha: 1)
        }
        return KeySign(
            tile: withUnsafeBytes(of: sign.tile) { points($0, $0.count / 8) },
            letter: withUnsafeBytes(of: sign.letter) { points($0, Int(sign.letter_points)) },
            lip: CGFloat(sign.lip), size: size,
            face: (colour(sign.face_top), colour(sign.face_bottom)),
            side: colour(sign.side), edge: colour(sign.edge), ink: colour(sign.ink))
    }

    private var outline: CGPath {
        let path = CGMutablePath()
        path.move(to: tile[0])
        for at in stride(from: 1, to: tile.count, by: 3) {
            path.addCurve(to: tile[at + 2], control1: tile[at], control2: tile[at + 1])
        }
        path.closeSubpath()
        return path
    }

    /// The context counts pixels downwards from the box's top left.
    func draw(in context: CGContext, ink: NSColor) {
        let outline = outline
        context.saveGState()
        context.addPath(outline)
        context.clip()
        context.addPath(outline)
        context.setFillColor(side.cgColor)
        context.fillPath()
        // The face is the same tile, moved up.
        var up = CGAffineTransform(translationX: 0, y: -lip)
        context.saveGState()
        context.addPath(outline.copy(using: &up) ?? outline)
        context.clip()
        let colours = [face.top.cgColor, face.bottom.cgColor] as CFArray
        if let gradient = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB), colors: colours, locations: nil) {
            context.drawLinearGradient(
                gradient, start: CGPoint(x: 0, y: -lip), end: CGPoint(x: 0, y: size - lip), options: [])
        }
        context.restoreGState()
        context.addPath(outline)
        context.setStrokeColor(edge.withAlphaComponent(0.5).cgColor)
        context.setLineWidth(size * 50 / 824)
        context.strokePath()
        context.restoreGState()
        guard !letter.isEmpty else { return }
        context.addLines(between: letter)
        context.closePath()
        context.setFillColor(ink.cgColor)
        context.fillPath()
    }
}
