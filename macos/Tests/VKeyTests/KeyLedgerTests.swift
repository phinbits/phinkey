import Testing

@testable import VKey

@Test func aSwallowedPressHidesItsRelease() {
    var ledger = KeyLedger()
    ledger.pressed(0, isRepeat: false)
    ledger.swallowed(0)
    #expect(ledger.released(0) == .drop)
    #expect(ledger.released(0) == .pass, "each press counts once")
}

@Test func aKeyTheAppSawGoDownGoesUp() {
    for later in [false, true] {
        var ledger = KeyLedger()
        ledger.pressed(0, isRepeat: false)
        ledger.delivered(0, later: later)
        // Held down, the second `a` of Telex makes `â`.
        ledger.pressed(0, isRepeat: true)
        ledger.swallowed(0)
        #expect(ledger.released(0) == (later ? .sendLater : .pass))
    }
}

@Test func aRepeatThatGetsThroughIsReleased() {
    var ledger = KeyLedger()
    ledger.pressed(0, isRepeat: false)
    ledger.swallowed(0)
    ledger.pressed(0, isRepeat: true)
    ledger.delivered(0)
    #expect(ledger.released(0) == .pass)
}

@Test func aRepeatOfAPressWeNeverSawIsReleased() {
    var ledger = KeyLedger()
    ledger.pressed(0, isRepeat: true)
    ledger.swallowed(0)
    #expect(ledger.released(0) == .pass)
}

@Test func aKeyIsHeldUntilItsRelease() {
    var ledger = KeyLedger()
    ledger.pressed(0, isRepeat: false)
    ledger.delivered(0)
    ledger.pressed(20, isRepeat: false)
    ledger.swallowed(20)
    #expect(ledger.held == [0, 20])
    _ = ledger.released(0)
    #expect(ledger.held == [20])
}

@Test func aNewPressForgetsTheLastOne() {
    var ledger = KeyLedger()
    ledger.delivered(0)
    ledger.pressed(0, isRepeat: false)
    ledger.swallowed(0)
    #expect(ledger.released(0) == .drop)
}
