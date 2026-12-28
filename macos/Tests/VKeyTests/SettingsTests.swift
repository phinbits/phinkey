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

@Test func aLockedKeyboardSaysWhoLockedItAndWhatToDo() {
    let named = Health.State.blocked(by: "Vivaldi")
    #expect(named.explanation?.contains("Vivaldi") == true && named.advice?.contains("Vivaldi") == true)
    let unnamed = Health.State.blocked(by: nil)
    #expect(unnamed.explanation != nil && unnamed.advice != nil)
    #expect(Health.State.working.advice == nil && Health.State.needsPermission.advice == nil)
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
