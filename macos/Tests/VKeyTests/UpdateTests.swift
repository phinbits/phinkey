import AppKit
import CryptoKit
import Testing

@testable import VKey

private let testID = "com.phinbits.UpdateTest"
private let listURL = "\(Updater.releases)/latest/download/update.txt"

private func run(_ program: String, _ arguments: String...) throws {
    let process = Process()
    process.executableURL = URL(fileURLWithPath: program)
    process.arguments = arguments
    process.standardOutput = FileHandle.nullDevice
    process.standardError = FileHandle.nullDevice
    try process.run()
    process.waitUntilExit()
    try #require(process.terminationStatus == 0)
}

/// A folder of the test's own, with a throwaway key and certificate.
private final class Scratch {
    let folder = FileManager.default.temporaryDirectory.appendingPathComponent("phinkey-swap-test-\(UUID().uuidString)")
    let pem: String

    init() throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let key = folder.appendingPathComponent("key.pem").path
        let certificate = folder.appendingPathComponent("certificate.pem")
        try run(
            "/usr/bin/openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", "/CN=test",
            "-keyout", key, "-out", certificate.path)
        pem = try String(contentsOf: certificate, encoding: .utf8)
    }

    deinit {
        try? FileManager.default.setAttributes([.posixPermissions: 0o700], ofItemAtPath: folder.appendingPathComponent("installed").path)
        try? FileManager.default.removeItem(at: folder)
    }

    func signature(of data: Data) throws -> Data {
        let file = folder.appendingPathComponent("list")
        let signature = folder.appendingPathComponent("list.sig")
        try data.write(to: file)
        try run(
            "/usr/bin/openssl", "dgst", "-sha256", "-sign", folder.appendingPathComponent("key.pem").path,
            "-out", signature.path, file.path)
        return try Data(contentsOf: signature)
    }

    /// A small app, signed ad hoc, that holds `version`. `main` is what its program does.
    func app(
        in name: String, version: String, id: String = testID, main: String = "return 0;", needs: String = "13.0"
    ) throws -> URL {
        let app = folder.appendingPathComponent("\(name)/My Keyboard.app")
        let programs = app.appendingPathComponent("Contents/MacOS")
        try FileManager.default.createDirectory(at: programs, withIntermediateDirectories: true)
        let source = folder.appendingPathComponent("\(name).c")
        try Data("#include <stdlib.h>\n#include <unistd.h>\nint main(void) { \(main) }\n".utf8).write(to: source)
        try run("/usr/bin/clang", "-o", programs.appendingPathComponent("Test").path, source.path)
        let plist: NSDictionary = [
            "CFBundleIdentifier": id, "CFBundleShortVersionString": version, "CFBundleExecutable": "Test",
            "CFBundlePackageType": "APPL", "LSMinimumSystemVersion": needs,
        ]
        try plist.write(to: app.appendingPathComponent("Contents/Info.plist"))
        try run("/usr/bin/codesign", "--force", "--sign", "-", app.path)
        return app
    }

    func image(of app: URL) throws -> Data {
        let dmg = folder.appendingPathComponent("\(UUID().uuidString).dmg")
        try run("/usr/bin/hdiutil", "create", "-quiet", "-fs", "HFS+", "-srcfolder", app.deletingLastPathComponent().path, dmg.path)
        return try Data(contentsOf: dmg)
    }
}

private func offer(for image: Data, version: String = "0.3.0") -> Offer {
    let sha256 = SHA256.hash(data: image).map { String(format: "%02x", $0) }.joined()
    return Offer(version: version, size: image.count, sha256: sha256)
}

private func version(of app: URL) -> String? {
    NSDictionary(contentsOf: app.appendingPathComponent("Contents/Info.plist"))?["CFBundleShortVersionString"] as? String
}

private func contents(_ folder: URL) throws -> [String] {
    try FileManager.default.contentsOfDirectory(atPath: folder.path)
}

private func list(_ newer: String, app: String = "phinkey", size: Int = 5) -> Data {
    let hash = String(repeating: "a", count: 64)
    return Data("phinbits-update 1\napp \(app)\nversion \(newer)\nfile PhinKey.dmg \(size) \(hash)\n".utf8)
}

/// Stands in for GitHub, the clock and the rest of the Mac. Work runs at once, on this thread.
private final class World {
    var files: [String: Data] = [:]
    var requests: [String] = []
    var opened: [URL] = []
    var restarts = 0
    var replaced = ""
    /// Whether the last restart was one the user asked for.
    var restartAsked = false
    /// How often the settings window was opened to say what became of an update.
    var shown = 0
    /// What runs again and again, with how long in between.
    var timers: [(TimeInterval, () -> Void)] = []
    var restartFails = false
    /// Sees each wait for a pause.
    var onWait: () -> Void = {}
    var time: TimeInterval = 100
    var sinceKey: TimeInterval = 1000
    var sinceClick: TimeInterval = 1000
    var logged: [String] = []
    /// Stands for an open window or menu.
    var isBusy = false
    var onGet: (URL) -> Void = { _ in }
    /// Work for the other queue waits here while this is on.
    var isHeld = false
    var held: [() -> Void] = []

    func release() {
        isHeld = false
        let jobs = held
        held = []
        jobs.forEach { $0() }
    }

    func updater(_ scratch: Scratch, app: URL) throws -> Updater {
        let key = try #require(ReleaseKey(pem: scratch.pem, bundleID: testID))
        let swap = AppSwap(app: app, bundleID: testID, requirement: "identifier \"\(testID)\"")
        var system = Updater.System(
            get: { [self] urls, limit in
                var got: [Data] = []
                for url in urls {
                    requests.append(url.absoluteString)
                    onGet(url)
                    guard let file = files[url.absoluteString], file.count <= limit else {
                        return .failure(.init(step: "\(url.lastPathComponent): not there"))
                    }
                    got.append(file)
                }
                return .success(got)
            },
            log: { [self] in logged.append($0) },
            open: { [self] in opened.append($0) }, restart: { [self] name, asked in
                if restartFails { throw AppSwap.Failure(step: "restart") }
                (restarts, replaced, restartAsked) = (restarts + 1, name, asked)
            }, showUpdate: { [self] in shown += 1 }, now: { [self] in time },
            sinceKey: { [self] in sinceKey }, sinceClick: { [self] in sinceClick },
            background: { [self] in if isHeld { held.append($0) } else { $0() } }, main: { $0() })
        // A wait moves the clock and the time since the last key on.
        system.later = { [self] seconds, work in
            time += seconds
            sinceKey += seconds
            sinceClick += seconds
            onWait()
            work()
        }
        system.every = { [self] interval, work in timers.append((interval, work)) }
        let stamp = scratch.folder.appendingPathComponent("update-checked")
        let updater = Updater(key: key, running: "0.2.0", swap: swap, stamp: stamp, system: system)
        updater.isBusy = { [self] in isBusy }
        return updater
    }

    func publish(_ list: Data, by scratch: Scratch) throws {
        files[listURL] = list
        files[listURL + ".sig"] = try scratch.signature(of: list)
    }
}

private func found(_ scratch: Scratch, _ change: (World) throws -> Void) throws -> UpdateState {
    let world = World()
    try change(world)
    let updater = try world.updater(scratch, app: scratch.folder)
    updater.check(asked: true)
    return updater.state
}

@Test func onlyASignedListOfANewerVersionIsAnOffer() throws {
    let scratch = try Scratch()
    let other = try Scratch()
    #expect(try found(scratch) { try $0.publish(list("0.3.0"), by: scratch) } == .available("0.3.0"))
    #expect(try found(scratch) { try $0.publish(list("0.2.0"), by: scratch) } == .latest)
    #expect(try found(scratch) { try $0.publish(list("0.1.0"), by: scratch) } == .latest)
    #expect(try found(scratch) { try $0.publish(list("0.3.0"), by: other) } == .checkFailed)
    #expect(try found(scratch) { try $0.publish(list("0.3.0", app: "sysbeat"), by: scratch) } == .checkFailed)
    #expect(try found(scratch) { try $0.publish(Data("<html>".utf8), by: scratch) } == .checkFailed)
    #expect(try found(scratch) { try $0.publish(list("0.3.0") + Data(count: 64 << 10), by: scratch) } == .checkFailed)
    #expect(try found(scratch) { $0.files[listURL] = list("0.3.0") } == .checkFailed)
    #expect(try found(scratch) { _ in } == .checkFailed)
}

@Test func anAutomaticLookRunsAtMostOnceADayAndOnlyWhenWanted() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.2.0"), by: scratch)
    let updater = try world.updater(scratch, app: scratch.folder)
    let (interval, hourPassed) = try #require(world.timers.first)
    #expect(interval == 60 * 60 && world.timers.count == 1)
    hourPassed()
    updater.automatic = false
    #expect(world.requests.isEmpty)
    // Nothing is said about a look that nobody asked for.
    updater.automatic = true
    #expect(world.requests.count == 2 && updater.state == .idle)
    world.time += 24 * 60 * 60
    hourPassed()
    updater.automatic = true
    #expect(world.requests.count == 2)
    world.time += 1
    hourPassed()
    #expect(world.requests.count == 4)
    updater.automatic = false
    world.time += 24 * 60 * 60 + 1
    hourPassed()
    #expect(world.requests.count == 4)
    updater.automatic = true
    #expect(world.requests.count == 6)
}

@Test func aFailedAutomaticLookIsTriedAgainAnHourLater() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    try world.updater(scratch, app: scratch.folder).check(asked: true)
    let stamp = scratch.folder.appendingPathComponent("update-checked")
    let stamped = {
        try FileManager.default.attributesOfItem(atPath: stamp.path)[.modificationDate] as? Date
    }
    let answered = try stamped()
    // Offline a day later.
    world.time += 24 * 60 * 60 + 1
    world.files = [:]
    let updater = try world.updater(scratch, app: scratch.folder)
    updater.automatic = true
    #expect(world.requests.count == 3)
    #expect(try stamped() == answered && String(contentsOf: stamp, encoding: .utf8) == "0.3.0")
    let hourPassed = try #require(world.timers.last).1
    world.time += 30 * 60
    hourPassed()
    #expect(world.requests.count == 3)
    // One tick late by the timer's tolerance and the next on time are this far apart.
    world.time += 24 * 60
    try world.publish(list("0.3.0"), by: scratch)
    hourPassed()
    #expect(world.requests.count == 5)
    #expect(try stamped() != answered)
    // Answered, so a day again.
    world.time += 60 * 60
    hourPassed()
    #expect(world.requests.count == 5)
}

/// A release of `image` as version 0.3.0.
private func publish(_ image: Data, to world: World, by scratch: Scratch, version: String = "0.3.0") throws {
    let hash = offer(for: image).sha256
    try world.publish(
        Data("phinbits-update 1\napp phinkey\nversion \(version)\nfile PhinKey.dmg \(image.count) \(hash)\n".utf8),
        by: scratch)
    world.files["\(Updater.releases)/download/v\(version)/PhinKey.dmg"] = image
}

@Test func theTimeOfTheLastAnswerOutlivesTheApp() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.2.0"), by: scratch)
    try world.updater(scratch, app: scratch.folder).automatic = true
    #expect(world.requests.count == 2)
    try world.updater(scratch, app: scratch.folder).automatic = true
    #expect(world.requests.count == 2)
    world.time += 24 * 60 * 60 + 1
    try world.updater(scratch, app: scratch.folder).automatic = true
    #expect(world.requests.count == 4)
}

@Test func askingDuringAnAutomaticLookGetsItsAnswer() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.2.0"), by: scratch)
    let updater = try world.updater(scratch, app: scratch.folder)
    world.isHeld = true
    updater.automatic = true
    updater.check(asked: true)
    #expect(updater.state == .checking && world.held.count == 1)
    world.release()
    #expect(updater.state == .latest)
}

@Test func aLookThatEndsDuringAnInstallChangesNothing() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    world.isHeld = true
    updater.check(asked: false)
    updater.install()
    let look = world.held.removeFirst()
    look()
    #expect(updater.state == .installing("0.3.0"))
    updater.install()
    #expect(world.held.count == 1)
}

@Test func anInstallTakesWhatIsNewestNow() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.1"))
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    try publish(image, to: world, by: scratch, version: "0.3.1")
    updater.install()
    #expect(version(of: installed) == "0.3.1" && world.restarts == 1)

    let gone = World()
    try gone.publish(list("0.3.0"), by: scratch)
    let other = try gone.updater(scratch, app: installed)
    other.check(asked: true)
    try gone.publish(list("0.2.0"), by: scratch)
    other.install()
    #expect(other.state == .latest && gone.restarts == 0 && gone.requests.count == 4)
}

@Test func theRestartWaitsForAPauseInTyping() throws {
    let scratch = try Scratch()
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.0"))
    for (keyEvery, waited) in [(false, 2.0), (true, 60.0)] {
        let installed = try scratch.app(in: "installed-\(keyEvery)", version: "0.2.0")
        let world = World()
        try publish(image, to: world, by: scratch)
        let updater = try world.updater(scratch, app: installed)
        updater.check(asked: true)
        // Typed just now; either that was the last key, or more keep coming.
        world.sinceKey = keyEvery ? -1000 : 0
        let before = world.time
        updater.install()
        #expect(world.restarts == 1 && world.time - before == waited)
    }
}

@Test func anUpdateReplacesTheAppAndRestarts() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.0"))
    let world = World()
    try publish(image, to: world, by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    updater.install()
    #expect(world.restarts == 1 && !world.restartAsked && world.opened.isEmpty)
    #expect(version(of: installed) == "0.3.0")
    // The old app stays until the new one, told its name, removes it.
    let folder = installed.deletingLastPathComponent()
    #expect(world.replaced.hasPrefix(".phinkey-update-"))
    #expect(version(of: folder.appendingPathComponent(world.replaced)) == "0.2.0")
    AppSwap.removeReplaced("My Keyboard.app", beside: installed)
    AppSwap.removeReplaced(world.replaced, beside: installed)
    #expect(try contents(folder) == ["My Keyboard.app"])
}

@Test func theRunningAppIsNotTouchedUntilThePause() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.0"))
    let world = World()
    try publish(image, to: world, by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    var seen: [String?] = []
    world.onWait = { seen.append(version(of: installed)) }
    world.sinceKey = 0
    updater.install()
    #expect(!seen.isEmpty && seen.allSatisfy { $0 == "0.2.0" })
    #expect(version(of: installed) == "0.3.0" && world.restarts == 1)
}

@Test func aNewAppChangedDuringTheWaitIsNotSwappedIn() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let folder = installed.deletingLastPathComponent()
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.0"))
    let world = World()
    try publish(image, to: world, by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    world.onWait = {
        world.onWait = {}
        let staged = (try? contents(folder))?.first { $0.hasPrefix(".phinkey-update-") } ?? ""
        let program = folder.appendingPathComponent("\(staged)/Contents/MacOS/Test")
        let file = try? FileHandle(forWritingTo: program)
        _ = try? file?.seekToEnd()
        try? file?.write(contentsOf: Data("changed".utf8))
        try? file?.close()
    }
    world.sinceKey = 0
    updater.install()
    #expect(updater.state == .installFailed("0.3.0") && world.restarts == 0)
    #expect(version(of: installed) == "0.2.0")
    #expect(try contents(folder) == ["My Keyboard.app"])
}

@Test func aRestartThatFailsPutsTheOldAppBack() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.0"))
    let world = World()
    try publish(image, to: world, by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    world.restartFails = true
    updater.install()
    #expect(updater.state == .installFailed("0.3.0") && world.shown == 0)
    #expect(version(of: installed) == "0.2.0")
    #expect(try contents(installed.deletingLastPathComponent()) == ["My Keyboard.app"])
    // A restart that was asked for says so where it can be read.
    world.sinceKey = 0
    world.onWait = { updater.restartNow() }
    updater.install()
    #expect(updater.state == .installFailed("0.3.0") && world.shown == 1)
}

/// What the updater does, without the wait in between.
private func install(_ swap: AppSwap, _ image: Data, _ offered: Offer) throws {
    try swap.swap(with: swap.stage(image, offer: offered))
}

private func failedStep(_ swap: AppSwap, _ image: Data, _ offered: Offer) -> String? {
    do {
        try install(swap, image, offered)
        return nil
    } catch {
        return (error as? AppSwap.Failure)?.step ?? "\(error)"
    }
}

@Test func anythingWrongLeavesTheOldApp() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let folder = installed.deletingLastPathComponent()
    let good = try scratch.image(of: scratch.app(in: "good", version: "0.3.0"))
    let release = try #require(ReleaseKey(pem: scratch.pem, bundleID: testID))
    var swap = AppSwap(app: installed, bundleID: testID, requirement: "identifier \"\(testID)\"")
    swap.limit = 20
    swap.startLimit = 20
    var unsigned = swap
    // Signed ad hoc, so not with the certificate.
    unsigned.requirement = release.requirement

    func unchanged() throws {
        #expect(version(of: installed) == "0.2.0")
        #expect(try contents(folder) == ["My Keyboard.app"])
    }
    var wrongSum = offer(for: good)
    wrongSum.sha256 = String(repeating: "0", count: 64)
    var wrongSize = offer(for: good)
    wrongSize.size -= 1
    #expect(failedStep(swap, good, wrongSum) == "checksum")
    #expect(failedStep(swap, good, wrongSize) == "checksum")
    #expect(failedStep(swap, good, offer(for: good, version: "0.4.0")) == "another app or version")
    #expect(failedStep(unsigned, good, offer(for: good)) == "signature")
    let noImage = Data("no image".utf8)
    #expect(failedStep(swap, noImage, offer(for: noImage)) == "/usr/bin/hdiutil")
    try unchanged()

    let cases = [
        ("stranger", "a.b", "return 0;", "13.0", "another app or version"),
        ("newer", testID, "return 0;", "99.0", "needs a newer macOS"),
        ("broken", testID, "return 2;", "13.0", "does not start"),
        ("crashing", testID, "abort();", "13.0", "does not start"),
        ("hanging", testID, "sleep(600); return 0;", "13.0", "does not start"),
    ]
    // The checks of the copy itself, which need no image.
    for (name, id, main, needs, step) in cases {
        let app = try scratch.app(in: name, version: "0.3.0", id: id, main: main, needs: needs)
        var quick = swap
        // The only wait on the clock: nothing is lost by a short one, as it has to fail.
        if name == "hanging" { quick.startLimit = 1 }
        #expect { try quick.check(app, version: "0.3.0") } throws: { ($0 as? AppSwap.Failure)?.step == step }
    }
    try unchanged()
    // The answer "not trusted" still shows that it starts.
    let untrusted = try scratch.image(of: scratch.app(in: "untrusted", version: "0.3.0", main: "return 1;"))
    #expect(failedStep(swap, untrusted, offer(for: untrusted)) == nil)
    #expect(version(of: installed) == "0.3.0")
}

@Test func theRequirementNamesTheCertificate() throws {
    let scratch = try Scratch()
    let release = try #require(ReleaseKey(pem: scratch.pem, bundleID: testID))
    let output = scratch.folder.appendingPathComponent("fingerprint")
    try run(
        "/bin/sh", "-c", "/usr/bin/openssl x509 -noout -fingerprint -sha1 -in \"$0\" >\"$1\"",
        scratch.folder.appendingPathComponent("certificate.pem").path, output.path)
    let line = try String(contentsOf: output, encoding: .utf8)
    let fingerprint = line.split(separator: "=")[1].filter(\.isHexDigit).lowercased()
    #expect(release.requirement == "identifier \"\(testID)\" and certificate leaf = H\"\(fingerprint)\"")
    var parsed: SecRequirement?
    #expect(SecRequirementCreateWithString(release.requirement as CFString, [], &parsed) == errSecSuccess)
}

@Test func onlyOldLeftoversAreRemoved() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let folder = installed.deletingLastPathComponent()
    let left = folder.appendingPathComponent(".phinkey-update-left.app")
    try FileManager.default.createDirectory(at: left, withIntermediateDirectories: true)
    // As a copy does, it keeps the date of what it was copied from.
    try FileManager.default.setAttributes([.modificationDate: Date(timeIntervalSince1970: 0)], ofItemAtPath: left.path)
    var swap = AppSwap(app: installed, bundleID: testID, requirement: "")
    // Not the Mac's own, where another test may be at work.
    swap.temporary = scratch.folder.appendingPathComponent("temporary")
    swap.removeLeftovers(now: Date())
    #expect(try contents(folder).count == 2)
    swap.removeLeftovers(now: Date() + 25 * 60 * 60)
    #expect(try contents(folder) == ["My Keyboard.app"])
}

@Test func aVolumeThatCantSwapNamesGetsTheDownloadPage() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    var swap = AppSwap(app: installed, bundleID: testID, requirement: "")
    #expect(swap.isPossible)
    swap.canSwapNames = { _ in false }
    #expect(!swap.isPossible)
}

@Test func aFolderWeCantWriteToLeavesTheDownloadToTheUser() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    try FileManager.default.setAttributes(
        [.posixPermissions: 0o500], ofItemAtPath: installed.deletingLastPathComponent().path)
    updater.install()
    #expect(updater.state == .cannotReplace("0.3.0") && world.requests.count == 2 && world.opened.isEmpty)
    // Another look at the same version doesn't take it back.
    updater.check(asked: true)
    #expect(updater.state == .cannotReplace("0.3.0"))
    updater.openReleases()
    #expect(world.opened.map(\.absoluteString) == ["\(Updater.releases)/latest"])
}

@Test func aFatVolumeIsLeftToTheDownloadPage() throws {
    let scratch = try Scratch()
    let volume = scratch.folder.appendingPathComponent("volume")
    let image = scratch.folder.appendingPathComponent("fat.dmg")
    try FileManager.default.createDirectory(at: volume, withIntermediateDirectories: true)
    try run("/usr/bin/hdiutil", "create", "-quiet", "-size", "10m", "-fs", "MS-DOS", "-volname", "VKTEST", image.path)
    try run("/usr/bin/hdiutil", "attach", "-quiet", "-nobrowse", "-mountpoint", volume.path, image.path)
    defer { try? run("/usr/bin/hdiutil", "detach", "-quiet", "-force", volume.path) }
    let (installed, new) = (volume.appendingPathComponent("A.app"), volume.appendingPathComponent("B.app"))
    for app in [installed, new] {
        try FileManager.default.createDirectory(at: app.appendingPathComponent("Contents"), withIntermediateDirectories: true)
    }
    let swap = AppSwap(app: installed, bundleID: testID, requirement: "")
    #expect(!swap.isPossible)
    // And where a volume claims that it can.
    #expect { try swap.swap(with: new) } throws: { ($0 as? AppSwap.Failure)?.step == AppSwap.cannotSwap }
}

@Test func aFailedDownloadSaysSo() throws {
    let scratch = try Scratch()
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    updater.install()
    #expect(updater.state == .installFailed("0.3.0") && world.restarts == 0)
    #expect(version(of: installed) == "0.2.0")
}

@Test func theMenuSaysWhereTheUpdateIs() {
    let titles = { (state: UpdateState) in updateItems(state).map(\.title) }
    for state in [UpdateState.idle, .latest, .checkFailed] {
        #expect(titles(state) == ["Kiểm tra bản mới"])
    }
    #expect(titles(.checking) == ["Đang kiểm tra…"])
    #expect(titles(.available("0.3.0")) == ["Cập nhật lên 0.3.0…"])
    #expect(titles(.cannotReplace("0.3.0")) == ["Cập nhật lên 0.3.0…"])
    #expect(titles(.installing("0.3.0")) == ["Đang tải bản 0.3.0…"])
    #expect(titles(.ready("0.3.0")) == ["Khởi động lại để cập nhật 0.3.0"])
    #expect(titles(.restarting("0.3.0")) == ["Đang khởi động lại…"])
    #expect(updateItems(.restarting("0.3.0")).allSatisfy { !$0.enabled })
    #expect(titles(.installFailed("0.3.0")) == ["Chưa cập nhật được…"])
    #expect(updateItems(.checking).allSatisfy { !$0.enabled })
    #expect(updateItems(.installing("0.3.0")).allSatisfy { !$0.enabled })
    #expect(updateItems(.ready("0.3.0")).allSatisfy { $0.enabled })
}

@Test func theSettingsWindowIsToldTheStateAndTheNewerVersion() {
    #expect(UpdateState.checkFailed.report == ["state": "check_failed"])
    #expect(UpdateState.restarting("0.3.0").report == ["state": "restarting", "version": "0.3.0"])
    #expect(UpdateState.installFailed("0.3.0").report == ["state": "install_failed", "version": "0.3.0"])
    #expect(UpdateState.cannotReplace("0.3.0").report == ["state": "cannot_replace", "version": "0.3.0"])
}

@Test func aNewerVersionMarksTheIconUnlessTypingIsBroken() {
    #expect(Tray.mark(nil, newer: nil) == nil)
    #expect(Tray.mark(nil, newer: "0.3.0") == .update)
    #expect(Tray.mark(.warning, newer: "0.3.0") == .warning)
    #expect(Tray.tooltip("VKey", newer: nil) == "VKey")
    #expect(Tray.tooltip("VKey", newer: "0.3.0") == "VKey\nCó bản 0.3.0")
    let icon = IconRenderer.barIcon(IconStyle(nil), vietnamese: true)
    let dotted = IconRenderer.badged(icon, .update)
    #expect(dotted.size.width > icon.size.width && dotted.isTemplate == icon.isTemplate)
}

@Test func aMarkedIconIsMadeOnce() {
    let (vietnamese, english) = (NSImage(size: NSSize(width: 18, height: 18)), NSImage(size: NSSize(width: 18, height: 18)))
    let icons = TrayIcons(vietnamese: vietnamese, english: english)
    #expect(icons.picture(vietnamese: true, mark: nil) === vietnamese)
    let dotted = icons.picture(vietnamese: true, mark: .update)
    #expect(icons.picture(vietnamese: true, mark: .update) === dotted)
    #expect(icons.picture(vietnamese: false, mark: .update) !== dotted)
    #expect(icons.picture(vietnamese: true, mark: .warning) !== dotted)
}

@Test func everyNewStateIsSaid() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    let updater = try world.updater(scratch, app: scratch.folder)
    var seen: [UpdateState] = []
    updater.changed = { seen.append(updater.state) }
    updater.check(asked: true)
    updater.check(asked: true)
    #expect(seen == [.checking, .available("0.3.0")])
    try world.publish(list("0.2.0"), by: scratch)
    updater.check(asked: true)
    #expect(seen.last == .latest && seen.count == 3)
}

@Test func aFailedLookAfterAnAnswerDoesntBringTheNextOneForward() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.2.0"), by: scratch)
    let updater = try world.updater(scratch, app: scratch.folder)
    let hourPassed = try #require(world.timers.last).1
    updater.automatic = true
    world.files = [:]
    updater.check(asked: true)
    let asked = world.requests.count
    world.time += 60 * 60
    hourPassed()
    #expect(world.requests.count == asked)
    world.time += 23 * 60 * 60 + 1
    hourPassed()
    #expect(world.requests.count > asked)
}

/// An updater with 0.3.0 found, ready to install it over 0.2.0.
private func found030(_ scratch: Scratch, _ world: World) throws -> (Updater, installed: URL) {
    let installed = try scratch.app(in: "installed", version: "0.2.0")
    let image = try scratch.image(of: scratch.app(in: "release", version: "0.3.0"))
    try publish(image, to: world, by: scratch)
    let updater = try world.updater(scratch, app: installed)
    updater.check(asked: true)
    return (updater, installed)
}

@Test func nothingIsSwappedWhileAWindowIsOpenOrAButtonClicked() throws {
    let scratch = try Scratch()
    let world = World()
    let (updater, installed) = try found030(scratch, world)
    var waits = 0
    var seen: Set<String?> = []
    world.isBusy = true
    world.sinceClick = 0
    world.onWait = {
        waits += 1
        seen.insert(version(of: installed))
        #expect(updater.state == .ready("0.3.0"))
        // Open for much longer than the wait for a pause lasts.
        if waits == 400 {
            world.isBusy = false
            world.sinceClick = 0
        }
    }
    updater.install()
    // Four more for the two seconds after the last click.
    #expect(waits == 404 && seen == ["0.2.0"])
    #expect(version(of: installed) == "0.3.0" && world.restarts == 1)
}

@Test func aWindowOpenedDuringTheSwapHoldsTheRestart() throws {
    let scratch = try Scratch()
    let world = World()
    let (updater, installed) = try found030(scratch, world)
    var waits = 0
    world.sinceKey = 0
    world.onWait = {
        waits += 1
        // The last wait before the swap.
        if waits == 4 { world.isHeld = true }
        if waits > 4 {
            #expect(world.restarts == 0)
            if waits == 8 { world.isBusy = false }
        }
    }
    updater.install()
    world.isBusy = true
    world.release()
    #expect(waits == 8 && world.restarts == 1 && version(of: installed) == "0.3.0")
}

@Test func anAskedRestartWaitsForNothing() throws {
    let scratch = try Scratch()
    let world = World()
    let (updater, installed) = try found030(scratch, world)
    var waits = 0
    (world.isBusy, world.sinceKey) = (true, 0)
    // Nothing is ready yet, so this asks for nothing.
    updater.restartNow()
    world.onWait = {
        waits += 1
        #expect(version(of: installed) == "0.2.0")
        if waits == 3 {
            updater.restartNow()
            #expect(updater.state == .restarting("0.3.0"))
        }
    }
    updater.install()
    #expect(waits == 3 && world.restarts == 1 && world.restartAsked)
    #expect(version(of: installed) == "0.3.0")
}

@Test func anAskedRestartAfterTheSwapDoesntWaitForTheWindow() throws {
    let scratch = try Scratch()
    let world = World()
    let (updater, installed) = try found030(scratch, world)
    var waits = 0
    world.sinceKey = 0
    world.onWait = {
        waits += 1
        // The last wait before the swap.
        if waits == 4 { world.isHeld = true }
        if waits > 4 {
            // Swapped, and the window holds the restart.
            #expect(world.restarts == 0 && version(of: installed) == "0.3.0")
            if waits == 7 { updater.restartNow() }
        }
    }
    updater.install()
    world.isBusy = true
    world.release()
    #expect(waits == 7 && world.isBusy && world.restarts == 1 && world.restartAsked)
}

@Test func quittingLeavesNothingOfAnUpdate() throws {
    for moment in ["during the download", "during the wait"] {
        let scratch = try Scratch()
        let world = World()
        let (updater, installed) = try found030(scratch, world)
        if moment == "during the download" {
            world.onGet = { if $0.pathExtension == "dmg" { updater.quit() } }
        } else {
            world.sinceKey = 0
            world.onWait = { updater.quit() }
        }
        updater.install()
        #expect(world.restarts == 0 && version(of: installed) == "0.2.0", "\(moment)")
        #expect(try contents(installed.deletingLastPathComponent()) == ["My Keyboard.app"], "\(moment)")
    }
}

@Test func aFoundVersionIsOfferedAfterARestart() throws {
    let scratch = try Scratch()
    let world = World()
    try world.publish(list("0.3.0"), by: scratch)
    try world.updater(scratch, app: scratch.folder).check(asked: true)
    let next = try world.updater(scratch, app: scratch.folder)
    #expect(next.state == .available("0.3.0"))
    next.automatic = true
    #expect(world.requests.count == 2)
    // Not once there is none any more.
    try world.publish(list("0.2.0"), by: scratch)
    next.check(asked: true)
    #expect(try world.updater(scratch, app: scratch.folder).state == .idle)
}

@Test func anOldAnswerIsNotShown() throws {
    let scratch = try Scratch()
    let world = World()
    let updater = try world.updater(scratch, app: scratch.folder)
    updater.check(asked: true)
    world.time += 60
    #expect(updater.state == .checkFailed)
    world.time += 1
    #expect(updater.state == .idle)
}

@Test func aFailedLookOrInstallIsLoggedOnce() throws {
    let scratch = try Scratch()
    let world = World()
    let updater = try world.updater(scratch, app: scratch.app(in: "installed", version: "0.2.0"))
    updater.check(asked: true)
    #expect(world.logged == ["update check failed: update.txt: not there"])
    try world.publish(list("0.3.0"), by: scratch)
    updater.check(asked: true)
    world.logged = []
    updater.install()
    #expect(world.logged == ["update failed: download: PhinKey.dmg: not there"])
}

/// Answers without a network: the last part of the address, or 404 for "missing".
private final class Answers: URLProtocol {
    override class func canInit(with _: URLRequest) -> Bool { true }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
    override func stopLoading() {}
    override func startLoading() {
        let url = request.url!
        let status = url.lastPathComponent == "missing" ? 404 : 200
        let response = HTTPURLResponse(url: url, statusCode: status, httpVersion: nil, headerFields: nil)!
        client?.urlProtocol(self, didReceive: response, cacheStoragePolicy: .notAllowed)
        client?.urlProtocol(self, didLoad: Data(url.lastPathComponent.utf8))
        client?.urlProtocolDidFinishLoading(self)
    }
}

@Test func severalFilesAreFetchedInTurn() {
    let get = { (names: [String], limit: Int) in
        UpdateFetch.get(names.map { URL(string: "https://test.invalid/\($0)")! }, limit: limit, protocols: [Answers.self])
    }
    #expect((try? get(["a", "bb"], 9).get()) == [Data("a".utf8), Data("bb".utf8)])
    for (names, limit, why) in [(["a", "missing"], 9, "missing: status 404"), (["bb"], 1, "bb: too large")] {
        #expect { try get(names, limit).get() } throws: { ($0 as? AppSwap.Failure)?.step == why }
    }
}
