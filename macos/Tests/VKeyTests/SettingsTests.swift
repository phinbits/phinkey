import Testing

@testable import VKey

@Test func onlyAppsWithAChoiceOfTheirOwnAreCustomised() {
    let remembered: [String: Any] = ["vietnamese": true, "pinned": false, "no_capitals": false, "output": "auto", "delay_ms": 0]
    #expect(!AppRule.isCustomised(remembered))
    let choices: [(String, Any)] = [("pinned", true), ("method", "telex"), ("no_capitals", true), ("output", "guard"), ("delay_ms", 5)]
    for (key, value) in choices {
        #expect(AppRule.isCustomised(remembered.merging([key: value]) { $1 }), "\(key)")
    }
}

@Test func searchFindsMacrosWithoutMarks() {
    let macros = ["cty": "Công ty", "ko": "không", "sdt": "số Điện thoại"]
    #expect(Macro.list(macros, matching: "cong").map(\.key) == ["cty"])
    #expect(Macro.list(macros, matching: "dien").map(\.key) == ["sdt"])
    #expect(Macro.list(macros, matching: "KO").map(\.key) == ["ko"])
    #expect(Macro.list(macros, matching: "").count == 3)
}

@Test func aMacroNeverReplacesAnotherOne() {
    let original = Macro(key: "vn", text: "Việt Nam")
    let problem = { (key: String, text: String) in Macro(key: key, text: text).problem(original: original, taken: ["vn", "ko"]) }
    #expect(problem("vn", "Việt Nam mới") == nil)
    #expect(problem("vnn", "Việt Nam") == nil)
    #expect(problem("ko", "Việt Nam") != nil)
    #expect(problem("v n", "Việt Nam") != nil)
    #expect(problem("vn", "") != nil)
}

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
