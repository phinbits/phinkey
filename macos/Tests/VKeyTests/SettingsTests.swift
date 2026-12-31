import AppKit
import Testing

@testable import VKey

@Test func aWideIconIsMadeToFit() {
    let icon = IconRenderer.image(IconStyle(["kind": "text", "value": String(repeating: "W", count: 500)]))
    #expect(icon.size.width < 100)
    #expect(icon.size.height == 18)
}

@Test func aBadgeKeepsTheIconRecognisable() {
    let styles = [["kind": "text", "value": "V", "background": "auto"], ["kind": "text", "value": "V", "background": "#C62828"]]
    for icon in styles.map({ IconRenderer.image(IconStyle($0)) }) {
        for badge in [IconRenderer.Badge.locked, .warning] {
            let badged = IconRenderer.badged(icon, badge)
            #expect(badged.size.height == icon.size.height && badged.size.width > icon.size.width)
            #expect(badged.isTemplate == icon.isTemplate)
        }
    }
}

/// The pixel of the icon as a screen of this scale shows it, counted from the top left of the key.
private func pixel(_ icon: NSImage, scale: Int, _ x: Int, _ y: Int) -> [Int] {
    let picture = icon.picture(height: 18 * scale)
    let hex = Array(picture?["rgba"] as? String ?? "")
    let start = ((y + scale) * (picture?["width"] as? Int ?? 0) + x + scale) * 8
    return stride(from: start, to: start + 8, by: 2).map { Int(String(hex[$0..<$0 + 2]), radix: 16) ?? -1 }
}

@Test func aKeyIsDrawnInItsOwnColoursForEachScreen() {
    let key = { (value: String, background: String) in
        IconRenderer.image(IconStyle(["kind": "text", "value": value, "background": background]))
    }
    let (v, e) = (key("V", "key-red"), key("E", "key-blue"))
    #expect(!v.isTemplate && !e.isTemplate && v.size == NSSize(width: 18, height: 18))
    // Inside a stroke of each letter, and the side of the key below it.
    for scale in [1, 2] {
        #expect(pixel(e, scale: scale, 6 * scale - (scale == 2 ? 1 : 0), 7 * scale) == [0x1F, 0x5F, 0xBF, 255], "\(scale)x")
        #expect(pixel(v, scale: scale, 8 * scale - 1, 9 * scale) == [0xCB, 0x2B, 0x28, 255], "\(scale)x")
        #expect(pixel(v, scale: scale, 8 * scale, 15 * scale)[0] < 0xE0, "\(scale)x")
    }
    let badged = IconRenderer.badged(v, .warning)
    #expect(!badged.isTemplate && badged.size.width > v.size.width)
    #expect(key("VN", "key-red").picture(height: 36)?["rgba"] as? String != key("", "key-red").picture(height: 36)?["rgba"] as? String)
}

@Test func aLockedKeyboardSaysWhoLockedItAndWhatToDo() {
    let named = Health.State.blocked(by: "Vivaldi")
    #expect(named.explanation?.contains("Vivaldi") == true && named.advice?.contains("Vivaldi") == true)
    let unnamed = Health.State.blocked(by: nil)
    #expect(unnamed.explanation != nil && unnamed.advice != nil)
    #expect(Health.State.working.advice == nil && Health.State.needsPermission.advice == nil)
}

@Test func aPictureKeepsItsColoursOrTakesTheBars() {
    // A red dot, 2 points each way.
    let dot = "iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII="
    let icon = { (value: String, foreground: String) in
        IconRenderer.image(IconStyle(["kind": "image", "value": value, "foreground": foreground]))
    }
    let colours = { (icon: NSImage) in String((icon.picture(height: 18)?["rgba"] as? String ?? "").prefix(8)) }
    #expect(!icon(dot, "").isTemplate && icon(dot, "auto").isTemplate && !icon(dot, "#00FF00").isTemplate)
    #expect(colours(icon(dot, "")) == "00000000" && icon(dot, "").size.width == 18)
    let middle = { (icon: NSImage) -> String in
        let hex = Array(icon.picture(height: 18)?["rgba"] as? String ?? "")
        return String(hex[(9 * 18 + 9) * 8..<(9 * 18 + 10) * 8])
    }
    #expect(middle(icon(dot, "")) == "ff0000ff" && middle(icon(dot, "#00FF00")) == "00ff00ff")
    // An automatic box can't be cut around several colours, so it is white.
    let boxed = IconRenderer.image(IconStyle(["kind": "image", "value": dot, "background": "auto"]))
    let edge = Array(boxed.picture(height: 18)?["rgba"] as? String ?? "")
    let at = (9 * Int(boxed.size.width) + 1) * 8
    #expect(!boxed.isTemplate && String(edge[at..<at + 8]) == "ffffffff")
    // What holds no picture, an old path included, still leaves something to click.
    #expect(icon("/Users/a/b.png", "").size.width == 18)
}

@Test func voiceOverIsToldTheLanguageAndNotTheValue() {
    let styles = [
        ["kind": "text", "value": "V"], ["kind": "text", "value": "V", "background": "key-red"],
        ["kind": "symbol", "value": "star.fill"], ["kind": "image", "value": String(repeating: "A", count: 4000)],
    ]
    for style in styles.map({ IconStyle($0) }) {
        for (vietnamese, language) in [(true, "Tiếng Việt"), (false, "Tiếng Anh")] {
            let said = IconRenderer.barIcon(style, vietnamese: vietnamese).accessibilityDescription
            #expect(said == "\(appName): \(language)", "\(style.kind)")
        }
    }
}

@Test func aPictureHoldsStraightColours() {
    let half = NSImage(size: NSSize(width: 2, height: 1), flipped: false) { bounds in
        NSColor(srgbRed: 1, green: 0, blue: 0, alpha: 0.5).setFill()
        NSRect(x: 0, y: 0, width: 1, height: 1).fill()
        return true
    }
    let picture = half.picture(height: 1)
    #expect(picture?["width"] as? Int == 2 && picture?["height"] as? Int == 1)
    let rgba = picture?["rgba"] as? String ?? ""
    #expect(rgba.hasPrefix("ff0000") && rgba.hasSuffix("00000000") && rgba.count == 16)
}
