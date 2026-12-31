import AppKit
import CVKey

extension NSImage {
    /// The user's picture from an icon's value, or nothing when it holds none that the core takes.
    static func own(_ value: String) -> NSImage? {
        var png = [UInt8](repeating: 0, count: Int(VK_PICTURE_MAX))
        let length = vk_picture_png(value, &png)
        return length > 0 ? NSImage(data: Data(png.prefix(length))) : nil
    }

    /// The pixels for the settings window: straight RGBA, row by row from the top, in hex.
    func picture(height: Int) -> [String: Any]? {
        guard size.height > 0, height > 0 else { return nil }
        let width = Int((size.width * CGFloat(height) / size.height).rounded(.up))
        guard let space = CGColorSpace(name: CGColorSpace.sRGB),
            let context = CGContext(
                data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4, space: space,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue),
            let data = context.data
        else { return nil }
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: false)
        draw(in: NSRect(x: 0, y: 0, width: width, height: height))
        NSGraphicsContext.restoreGraphicsState()
        let pixels = UnsafeRawBufferPointer(start: data, count: width * height * 4)
        return ["width": width, "height": height, "rgba": NSImage.straightHex(pixels)]
    }

    private static func straightHex(_ pixels: UnsafeRawBufferPointer) -> String {
        let digits = Array("0123456789abcdef".utf8)
        var hex: [UInt8] = []
        hex.reserveCapacity(pixels.count * 2)
        for start in stride(from: 0, to: pixels.count, by: 4) {
            let alpha = Int(pixels[start + 3])
            for part in 0..<4 {
                let value = Int(pixels[start + part])
                let straight = part == 3 || alpha == 0 ? value : min(255, (value * 255 + alpha / 2) / alpha)
                hex.append(digits[straight >> 4])
                hex.append(digits[straight & 15])
            }
        }
        return String(decoding: hex, as: UTF8.self)
    }
}
