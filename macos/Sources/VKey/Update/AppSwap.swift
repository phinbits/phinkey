import CryptoKit
import Foundation
import Security

/// Puts the app of a downloaded disk image where the running one is.
struct AppSwap {
    var app: URL
    var bundleID: String
    var requirement: String
    /// How long each program we run may take.
    var limit: TimeInterval = 60
    /// How long the new app's trial run may take.
    var startLimit: TimeInterval = 60
    /// Whether two names on the app's volume can be swapped in one step.
    var canSwapNames: (URL) -> Bool = {
        (try? $0.resourceValues(forKeys: [.volumeSupportsSwapRenamingKey]))?.volumeSupportsSwapRenaming == true
    }

    /// Where the image is unpacked.
    var temporary = FileManager.default.temporaryDirectory

    var underway = Underway()

    struct Failure: Error {
        var step: String
    }

    /// The volume turned out not to swap names, whatever it said.
    static let cannotSwap = "volume"

    /// What an update that was cut off can leave behind, by the start of its name.
    private static let staging = ".phinkey-update-"
    private static let working = "phinkey-update-"

    /// Not from a disk image, from the copy macOS runs a downloaded app from, in a folder we can't
    /// write to, or on a volume where the app's name would be empty for a moment.
    var isPossible: Bool {
        let readOnly = (try? app.resourceValues(forKeys: [.volumeIsReadOnlyKey]))?.volumeIsReadOnly
        return readOnly != true && !app.path.contains("/AppTranslocation/")
            && FileManager.default.isWritableFile(atPath: app.deletingLastPathComponent().path)
            && canSwapNames(app)
    }

    /// Puts the checked new app beside the running one, under a name of its own, and returns where.
    /// The running app is not touched.
    func stage(_ image: Data, offer: Offer) throws -> URL {
        guard image.count == offer.size,
            SHA256.hash(data: image).map({ String(format: "%02x", $0) }).joined() == offer.sha256
        else { throw Failure(step: "checksum") }
        removeLeftovers(now: Date())
        // Beside the app, so that the swap only renames.
        let staged = app.deletingLastPathComponent().appendingPathComponent("\(AppSwap.staging)\(UUID().uuidString).app")
        do {
            try underway.add(staged)
            try copyApp(from: image, to: staged)
            try check(staged, version: offer.version)
        } catch {
            underway.remove(staged)
            throw error
        }
        return staged
    }

    private func copyApp(from image: Data, to staged: URL) throws {
        let files = FileManager.default
        let work = temporary.appendingPathComponent("\(AppSwap.working)\(UUID().uuidString)")
        let mount = work.appendingPathComponent("volume")
        let dmg = work.appendingPathComponent("update.dmg")
        defer { underway.remove(work) }
        try underway.add(work)
        try files.createDirectory(at: mount, withIntermediateDirectories: true)
        try image.write(to: dmg)
        try run("/usr/bin/hdiutil", ["attach", "-nobrowse", "-readonly", "-noautoopen", "-mountpoint", mount.path, dmg.path])
        // Before the swap, so that an image that won't let go can't hold up what comes after it.
        defer { detach(mount) }
        let apps = try files.contentsOfDirectory(at: mount, includingPropertiesForKeys: nil)
            .filter { $0.pathExtension == "app" }
        guard apps.count == 1 else { throw Failure(step: "no app in the image") }
        try run("/usr/bin/ditto", [apps[0].path, staged.path])
    }

    private func detach(_ mount: URL) {
        try? run("/usr/bin/hdiutil", ["detach", "-force", mount.path])
    }

    /// The copy that will run is the one checked, not the one in the image. It is run only once its
    /// signature has been checked.
    func check(_ new: URL, version: String) throws {
        let program = try verify(new, version: version)
        // Proof that it starts: what it answers about the permission doesn't matter.
        do {
            try run(program.path, [Restart.trustArgument], accepted: [0, 1], limit: startLimit)
        } catch {
            throw Failure(step: "does not start")
        }
    }

    /// That `new` is the app and version on offer and signed as ours. Returns its program. Also asked
    /// again right before the swap: it may have changed during the wait.
    @discardableResult
    func verify(_ new: URL, version: String) throws -> URL {
        let plist = NSDictionary(contentsOf: new.appendingPathComponent("Contents/Info.plist"))
        guard plist?["CFBundleIdentifier"] as? String == bundleID,
            plist?["CFBundleShortVersionString"] as? String == version,
            let program = plist?["CFBundleExecutable"] as? String
        else { throw Failure(step: "another app or version") }
        guard AppSwap.runsOnThisMac(plist?["LSMinimumSystemVersion"] as? String) else {
            throw Failure(step: "needs a newer macOS")
        }
        var code: SecStaticCode?
        var wanted: SecRequirement?
        let flags = SecCSFlags(rawValue: kSecCSCheckAllArchitectures | kSecCSCheckNestedCode | kSecCSStrictValidate)
        guard SecStaticCodeCreateWithPath(new as CFURL, [], &code) == errSecSuccess,
            SecRequirementCreateWithString(requirement as CFString, [], &wanted) == errSecSuccess,
            let code, let wanted, SecStaticCodeCheckValidity(code, flags, wanted) == errSecSuccess
        else { throw Failure(step: "signature") }
        return new.appendingPathComponent("Contents/MacOS/\(program)")
    }

    private static func runsOnThisMac(_ minimum: String?) -> Bool {
        guard let minimum else { return true }
        let parts = minimum.split(separator: ".").map { Int($0) }
        guard !parts.isEmpty, parts.count <= 3, !parts.contains(nil) else { return false }
        let numbers = parts.compactMap { $0 } + [0, 0]
        return ProcessInfo.processInfo.isOperatingSystemAtLeast(
            OperatingSystemVersion(majorVersion: numbers[0], minorVersion: numbers[1], patchVersion: numbers[2]))
    }

    /// Removes the app an update replaced, which `app` is the successor of. Only the new version does
    /// this: until the old one has quit, macOS knows it by its files.
    static func removeReplaced(_ name: String, beside app: URL) {
        guard name.hasPrefix(staging), !name.contains("/") else { return }
        try? FileManager.default.removeItem(at: app.deletingLastPathComponent().appendingPathComponent(name))
    }

    /// Both names change places in one step, so the app's path always holds a whole app. Afterwards
    /// `new` holds the old one, and another call changes them back.
    func swap(with new: URL) throws {
        // Not while quitting removes what is under `new`.
        guard try underway.unlessOver({ renamex_np(new.path, app.path, UInt32(RENAME_SWAP)) }) != 0 else { return }
        // FAT says ENOTEMPTY where others say ENOTSUP.
        throw Failure(step: errno == ENOTSUP || errno == ENOTEMPTY ? AppSwap.cannotSwap : "swap")
    }

    /// Only what is older than a day: another user's update may be running now.
    func removeLeftovers(now: Date) {
        let files = FileManager.default
        let places = [
            (app.deletingLastPathComponent(), AppSwap.staging), (temporary, AppSwap.working),
        ]
        for (folder, start) in places {
            for name in (try? files.contentsOfDirectory(atPath: folder.path)) ?? [] where name.hasPrefix(start) {
                let left = folder.appendingPathComponent(name)
                // When it was last renamed or written to: a copy keeps the dates of what it copied.
                let changed = (try? left.resourceValues(forKeys: [.attributeModificationDateKey]))?.attributeModificationDate
                guard let changed, now.timeIntervalSince(changed) > 24 * 60 * 60 else { continue }
                let mount = left.appendingPathComponent("volume")
                if files.fileExists(atPath: mount.path) { detach(mount) }
                try? files.removeItem(at: left)
            }
        }
    }

    private func run(
        _ program: String, _ arguments: [String], accepted: Set<Int32> = [0], limit allowed: TimeInterval? = nil
    ) throws {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: program)
        process.arguments = arguments
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        let ended = DispatchSemaphore(value: 0)
        process.terminationHandler = { _ in ended.signal() }
        try underway.run(process)
        defer { underway.ended(process) }
        guard ended.wait(timeout: .now() + (allowed ?? limit)) == .success else {
            kill(process.processIdentifier, SIGKILL)
            throw Failure(step: "\(program) took too long")
        }
        guard process.terminationReason == .exit, accepted.contains(process.terminationStatus) else {
            throw Failure(step: program)
        }
    }
}
