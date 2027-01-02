import AppKit

/// The icons of the two languages, and the marked ones made from them, each made once.
final class TrayIcons {
    private struct Marked: Hashable {
        var vietnamese: Bool
        var mark: IconRenderer.Badge
    }

    private let vietnamese: NSImage
    private let english: NSImage
    private var marked: [Marked: NSImage] = [:]

    init(vietnamese: NSImage, english: NSImage) {
        (self.vietnamese, self.english) = (vietnamese, english)
    }

    func picture(vietnamese isVietnamese: Bool, mark: IconRenderer.Badge?) -> NSImage {
        let plain = isVietnamese ? vietnamese : english
        guard let mark else { return plain }
        let key = Marked(vietnamese: isVietnamese, mark: mark)
        let picture = marked[key] ?? IconRenderer.badged(plain, mark)
        marked[key] = picture
        return picture
    }
}
