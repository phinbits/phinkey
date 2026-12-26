import Carbon
import Foundation
import os

/// The active keyboard layout, read on the main thread (macOS insists) and used on the tap's.
final class KeyboardLayout: @unchecked Sendable {
    private struct State {
        var layout: Data?
        var isInputMethod = false
    }

    private let state = OSAllocatedUnfairLock(initialState: State())
    private var observer: NSObjectProtocol?

    init() {
        refresh()
        observer = DistributedNotificationCenter.default().addObserver(
            forName: .init(kTISNotifySelectedKeyboardInputSourceChanged as String), object: nil, queue: .main
        ) { [weak self] _ in self?.refresh() }
    }

    /// An input method such as Japanese, or Apple's own Vietnamese one, does its own composing.
    var isInputMethod: Bool { state.withLock { $0.isInputMethod } }

    private func refresh() {
        let source = TISCopyCurrentKeyboardInputSource().takeRetainedValue()
        let layoutSource = TISCopyCurrentKeyboardLayoutInputSource().takeRetainedValue()
        let type = property(source, kTISPropertyInputSourceType) as? String
        let next = State(
            layout: property(layoutSource, kTISPropertyUnicodeKeyLayoutData) as? Data,
            isInputMethod: type != kTISTypeKeyboardLayout as String)
        state.withLock { $0 = next }
    }

    private func property(_ source: TISInputSource, _ key: CFString) -> AnyObject? {
        guard let pointer = TISGetInputSourceProperty(source, key) else { return nil }
        return Unmanaged<AnyObject>.fromOpaque(pointer).takeUnretainedValue()
    }

    /// What the key types with no modifier held.
    func character(for code: CGKeyCode) -> Unicode.Scalar? {
        guard let data = state.withLock({ $0.layout }) else { return nil }
        var deadKeys: UInt32 = 0
        var length = 0
        var buffer = [UniChar](repeating: 0, count: 4)
        let status = data.withUnsafeBytes { bytes in
            UCKeyTranslate(
                bytes.bindMemory(to: UCKeyboardLayout.self).baseAddress, code, UInt16(kUCKeyActionDown), 0,
                UInt32(LMGetKbdType()), OptionBits(kUCKeyTranslateNoDeadKeysMask), &deadKeys, 4, &length, &buffer)
        }
        guard status == noErr, length == 1 else { return nil }
        return Unicode.Scalar(buffer[0])
    }
}
