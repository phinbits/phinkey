import CVKey
import Foundation

/// A newer version, as the signed list describes its file.
struct Offer: Equatable {
    var version: String
    var size: Int
    var sha256: String
}

enum Found: Equatable {
    /// Also when it couldn't be told.
    case nothing
    case latest
    case newer(Offer)
}

/// Reads a list whose signature was checked. The core reads it for Windows too.
func readList(_ list: Data, running: String, file: String) -> Found {
    let read = list.withUnsafeBytes { bytes in
        vk_read_update(bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count, running, file)
    }
    switch read.status {
    case UInt32(VK_UPDATE_NONE): return .latest
    case UInt32(VK_UPDATE_NEWER):
        var fields = read
        let version = withUnsafeBytes(of: &fields.version, text)
        let sha256 = withUnsafeBytes(of: &fields.sha256, text)
        return .newer(Offer(version: version, size: Int(read.size), sha256: sha256))
    default: return .nothing
    }
}

/// Up to the closing zero.
private func text(_ field: UnsafeRawBufferPointer) -> String {
    String(decoding: field.prefix { $0 != 0 }, as: UTF8.self)
}
