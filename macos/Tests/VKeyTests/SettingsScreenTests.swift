import AppKit
import Testing

@testable import VKey

@Test func theSettingsWindowOpensOnTheScreenUnderTheMouse() {
    let screens = [
        (frame: NSRect(x: 0, y: 0, width: 1512, height: 982), visible: NSRect(x: 60, y: 0, width: 1452, height: 944)),
        (frame: NSRect(x: -410, y: 982, width: 2304, height: 1296), visible: NSRect(x: -410, y: 982, width: 2304, height: 1296)),
        (frame: NSRect(x: 1512, y: -500, width: 1920, height: 1080), visible: NSRect(x: 1512, y: -500, width: 1920, height: 1055)),
    ]
    func area(_ x: CGFloat, _ y: CGFloat) -> NSRect? { SettingsProcess.areaUnder(NSPoint(x: x, y: y), screens) }

    #expect(area(700, 400) == NSRect(x: 60, y: 38, width: 1452, height: 944))
    // Above the main screen, and the top edge of the main screen, where the menu bar is clicked.
    #expect(area(-200, 1500) == NSRect(x: -410, y: -1296, width: 2304, height: 1296))
    #expect(area(700, 982) == NSRect(x: 60, y: 38, width: 1452, height: 944))
    // To the right and partly below.
    #expect(area(2000, -300) == NSRect(x: 1512, y: 427, width: 1920, height: 1055))
    #expect(area(5000, 5000) == nil)
}
