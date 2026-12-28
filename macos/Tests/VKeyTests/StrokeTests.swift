import CoreGraphics
import Testing

@testable import VKey

private func edit(_ backspaces: Int, _ text: String) -> Edit {
    Edit(backspaces: backspaces, text: Array(text.utf16))
}

private func text(_ value: String) -> Stroke { .text(Array(value.utf16)) }

@Test func backspaceThenText() {
    #expect(Stroke.plan(edit(2, "đư"), method: .backspace) == [.backspace, .backspace, text("đư")])
}

@Test func guardTypesOneInvisibleCharacterAndRemovesIt() {
    #expect(
        Stroke.plan(edit(1, "đ"), method: .guarded) == [text("\u{202F}"), .backspace, .backspace, text("đ")])
    #expect(Stroke.plan(edit(0, "ư"), method: .guarded) == [text("ư")], "typing alone replaces a suggestion")
}

@Test func selectTypesOverTheLetters() {
    #expect(Stroke.plan(edit(2, "á"), method: .select) == [.selectLeft, .selectLeft, text("á")])
    #expect(Stroke.plan(edit(1, ""), method: .select) == [.selectLeft, .backspace])
}

@Test func longTextIsSplitWithoutBreakingAnEmoji() {
    let value = String(repeating: "a", count: 19) + "😀b"
    #expect(
        Stroke.plan(edit(0, value), method: .backspace)
            == [text(String(repeating: "a", count: 19)), text("😀b")])
}

@Test func newLinesPressEnter() {
    #expect(Stroke.plan(edit(0, "a\n\nb"), method: .backspace) == [text("a"), .enter, .enter, text("b")])
}

@Test func aHeldKeyIsLetGoBeforeItIsSimulated() {
    let plan = { (backspaces: Int, value: String, method: OutputRule.Method, held: Set<Int64>) in
        Stroke.plan(edit(backspaces, value), method: method, held: held)
    }
    let (a, enter, three, backspace, left): (Int64, Int64, Int64, Int64, Int64) = (0, 36, 20, 51, 123)
    #expect(plan(1, "ả", .backspace, [a, three]) == [.release(a), .backspace, text("ả")])
    #expect(plan(1, "ả", .guarded, [a]) == [.release(a), text("\u{202F}"), .backspace, .backspace, text("ả")])
    #expect(plan(0, "x\ny", .backspace, [enter]) == [.release(enter), text("x"), .enter, text("y")])
    #expect(plan(1, "ả", .backspace, [backspace]) == [.release(backspace), .backspace, text("ả")])
    #expect(plan(1, "ả", .select, [left]) == [.release(left), .selectLeft, text("ả")])
    #expect(plan(1, "ủ", .backspace, [three]) == [.backspace, text("ủ")], "other keys stay down")
}

@Test func readsKeys() throws {
    let layout = KeyboardLayout()
    let key = { (code: CGKeyCode, flags: CGEventFlags, typed: String) throws -> KeyPress in
        let event = try #require(CGEvent(keyboardEventSource: nil, virtualKey: code, keyDown: true))
        event.flags = flags
        if !typed.isEmpty { event.keyboardSetUnicodeString(stringLength: typed.utf16.count, unicodeString: Array(typed.utf16)) }
        return KeyPress(event, layout: layout)
    }
    let char = try key(2, [], "d")
    #expect(char.kind == 0 && char.char == 100 && char.mods == 0)
    #expect(try key(36, [], "").char == 13)
    #expect(try key(51, [], "").kind == 1)
    #expect(try key(123, [], "\u{F702}").kind == 2, "arrows only move the caret")
    let shortcut = try key(49, .maskControl, "")
    #expect(shortcut.char == 32 && shortcut.mods == 1)
}
