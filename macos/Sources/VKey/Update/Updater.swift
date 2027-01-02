import AppKit

/// What is known about newer versions. Use it on the main thread: the downloading and installing
/// happen on a queue of their own.
final class Updater {
    /// Everything outside, so that tests can stand in for it.
    struct System {
        /// All of them over one connection.
        var get: ([URL], Int) -> Result<[Data], AppSwap.Failure> = { UpdateFetch.get($0, limit: $1) }
        var log: (String) -> Void = { Log.write($0) }
        var open: (URL) -> Void = { NSWorkspace.shared.open($0) }
        /// Takes the name under which the old app waits to be removed, and whether the user asked.
        var restart: (String, Bool) throws -> Void = { try Restart.now(replaced: $0, asked: $1) }
        /// Opens the settings window where the update is.
        var showUpdate: () -> Void = { SettingsProcess.show(.system) }
        var now: () -> TimeInterval = { Date().timeIntervalSinceReferenceDate }
        // Asked of macOS, so that keys and clicks themselves do nothing more.
        var sinceKey: () -> TimeInterval = { Updater.since(.keyDown) }
        var sinceClick: () -> TimeInterval = {
            min(Updater.since(.leftMouseDown), Updater.since(.rightMouseDown), Updater.since(.otherMouseDown))
        }
        var background: (@escaping () -> Void) -> Void = { DispatchQueue.global(qos: .utility).async(execute: $0) }
        var main: (@escaping () -> Void) -> Void = { DispatchQueue.main.async(execute: $0) }
        var later: (TimeInterval, @escaping () -> Void) -> Void = {
            DispatchQueue.main.asyncAfter(deadline: .now() + $0, execute: $1)
        }
        /// Again and again, for as long as we run.
        var every: (TimeInterval, @escaping () -> Void) -> Void = { interval, work in
            let timer = Timer(timeInterval: interval, repeats: true) { _ in work() }
            timer.tolerance = interval / 10
            RunLoop.main.add(timer, forMode: .common)
        }
    }

    private static func since(_ type: CGEventType) -> TimeInterval {
        CGEventSource.secondsSinceLastEventType(.combinedSessionState, eventType: type)
    }

    static let releases = "https://github.com/phinbits/phinkey/releases"
    private static let largestList = 64 << 10
    private static let file = "PhinKey.dmg"
    private static let day: TimeInterval = 24 * 60 * 60
    /// How often we see whether that day is over.
    private static let hour: TimeInterval = 60 * 60
    /// When a look that failed may be tried again: short of an hour, as the hourly timer can fire late
    /// once and on time the next.
    private static let retry = 0.8 * hour
    /// An installed update waits for a pause in typing, but not for ever.
    private static let pause: TimeInterval = 2
    private static let longestWait: TimeInterval = 60
    /// How long "there is nothing newer" or "it couldn't be told" stays true enough to show.
    private static let freshAnswer: TimeInterval = 60

    var state: UpdateState {
        let isAnswer = current == .latest || current == .checkFailed
        return isAnswer && system.now() - answeredAt > Updater.freshAnswer ? .idle : current
    }
    private var current = UpdateState.idle {
        didSet {
            answeredAt = system.now()
            if current != oldValue { changed() }
        }
    }
    private var answeredAt: TimeInterval = 0
    /// The state is another one than before.
    var changed: () -> Void = {}
    /// Whether to look by ourselves: at once when switched on, then each time a day has gone by.
    var automatic = false { didSet { if !oldValue { lookIfDue() } } }
    /// Whether a window or the menu of ours is open, which a restart would close under the user's hands.
    var isBusy: () -> Bool = { false }
    private let key: ReleaseKey
    private let running: String
    private let swap: AppSwap
    private let system: System
    /// Its date is the time of the last answer, so that a restart doesn't look again, and it holds the
    /// newer version that was found, so that a restart still offers it.
    private let stamp: URL
    private var offer: Offer?
    private var lastTry: TimeInterval?
    private var lastAnswer: TimeInterval?
    /// The try that got none, until an answer comes.
    private var failedTry: TimeInterval?
    private var isLooking = false
    /// Whether the user asked for the look that is running.
    private var isAsked = false
    /// Whether the user asked to restart into the version that is ready.
    private var restartAsked = false

    init(key: ReleaseKey, running: String, swap: AppSwap, stamp: URL, system: System = System()) {
        (self.key, self.running, self.swap, self.stamp, self.system) = (key, running, swap, stamp, system)
        if let found = try? String(contentsOf: stamp, encoding: .utf8), Updater.isNewer(found, than: running) {
            // The rest is read again before it is installed.
            offer = Offer(version: found, size: 0, sha256: "")
            current = .available(found)
        }
        system.every(Updater.hour) { [weak self] in self?.lookIfDue() }
    }

    private static func isNewer(_ version: String, than running: String) -> Bool {
        let numbers = { (text: String) -> [Int]? in
            let parts = text.split(separator: ".", omittingEmptySubsequences: false)
            let numbers = parts.compactMap { $0.allSatisfy(\.isNumber) ? Int($0) : nil }
            return parts.count == 3 && numbers.count == 3 ? numbers : nil
        }
        guard let found = numbers(version), let ours = numbers(running) else { return false }
        return ours.lexicographicallyPrecedes(found)
    }

    /// Nil when this build holds no certificate: then nothing is ever looked for.
    static func ofThisApp(stamp: URL) -> Updater? {
        let bundle = Bundle.main
        guard let file = bundle.url(forResource: "certificate", withExtension: "pem"),
            let pem = try? String(contentsOf: file, encoding: .utf8),
            let id = bundle.bundleIdentifier,
            let running = bundle.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String,
            let key = ReleaseKey(pem: pem, bundleID: id)
        else { return nil }
        let swap = AppSwap(app: bundle.bundleURL, bundleID: id, requirement: key.requirement)
        return Updater(key: key, running: running, swap: swap, stamp: stamp)
    }

    private func lookIfDue() {
        if automatic, !isLooking, isDue { check(asked: false) }
    }

    private var isDue: Bool {
        if let failedTry, !isOver(Updater.retry, since: failedTry) { return false }
        guard let last = lastAnswer ?? stamped else { return true }
        return isOver(Updater.day, since: last)
    }

    private func isOver(_ time: TimeInterval, since last: TimeInterval) -> Bool {
        // A date ahead of the clock says nothing.
        system.now() - last > time || last > system.now()
    }

    private var stamped: TimeInterval? {
        let written = (try? FileManager.default.attributesOfItem(atPath: stamp.path))?[.modificationDate] as? Date
        return written?.timeIntervalSinceReferenceDate
    }

    /// Notes an answer and what is on offer since. When it can't be written we know it only until we
    /// quit.
    private func writeStamp(answered time: TimeInterval) {
        (lastAnswer, failedTry) = (time, nil)
        FileManager.default.createFile(
            atPath: stamp.path, contents: offer.map { Data($0.version.utf8) },
            attributes: [.modificationDate: Date(timeIntervalSinceReferenceDate: time)])
    }

    private var isInstalling: Bool {
        switch current {
        case .installing, .ready, .restarting: true
        default: false
        }
    }

    func check(asked: Bool) {
        if isInstalling { return }
        if asked { isAsked = true }
        // A version already known stays on offer while we look again.
        if offer == nil { current = .checking }
        // A look that is running answers for this one too.
        guard !isLooking else { return }
        isLooking = true
        lastTry = system.now()
        system.background { [self] in
            let found = look()
            system.main { [self] in checked(found) }
        }
    }

    private func look() -> Found {
        let latest = "\(Updater.releases)/latest/download/update.txt"
        switch system.get([URL(string: latest)!, URL(string: latest + ".sig")!], Updater.largestList) {
        case .failure(let failure):
            system.log("update check failed: \(failure.step)")
        case .success(let files):
            guard files.count == 2, key.signed(files[0], signature: files[1]) else {
                system.log("update check failed: the signature is wrong")
                break
            }
            let found = readList(files[0], running: running, file: Updater.file)
            if found == .nothing { system.log("update check failed: update.txt can't be read") }
            return found
        }
        return .nothing
    }

    private func checked(_ found: Found) {
        isLooking = false
        let asked = isAsked
        isAsked = false
        if isInstalling { return }
        switch found {
        case .newer(let newer):
            // What went wrong with this version stays said.
            let stuck = current == .installFailed(newer.version) || current == .cannotReplace(newer.version)
            offer = newer
            current = stuck ? current : .available(newer.version)
        case .latest:
            offer = nil
            current = asked ? .latest : .idle
        case .nothing:
            if offer == nil { current = asked ? .checkFailed : .idle }
        }
        if found == .nothing {
            failedTry = lastTry
        } else {
            writeStamp(answered: lastTry ?? system.now())
        }
    }

    /// Looks again first: the version on offer may have been replaced or withdrawn since.
    func install() {
        if isInstalling { return }
        guard let offer else { return }
        guard swap.isPossible else {
            system.log("update not installed: the app can't be replaced where it is")
            current = .cannotReplace(offer.version)
            return
        }
        restartAsked = false
        current = .installing(offer.version)
        system.background { [self] in
            let found = look()
            guard case .newer(let newest) = found else {
                return system.main { [self] in notInstalled(found, offer) }
            }
            system.main { [self] in
                (self.offer, current) = (newest, .installing(newest.version))
                writeStamp(answered: system.now())
            }
            let done = Result { try download(newest) }
            system.main { [self] in installed(done, newest) }
        }
    }

    private func download(_ offer: Offer) throws -> URL {
        let url = URL(string: "\(Updater.releases)/download/v\(offer.version)/\(Updater.file)")!
        switch system.get([url], offer.size) {
        case .failure(let failure): throw AppSwap.Failure(step: "download: \(failure.step)")
        case .success(let files): return try swap.stage(files.first ?? Data(), offer: offer)
        }
    }

    private func notInstalled(_ found: Found, _ offer: Offer) {
        if found == .latest {
            (self.offer, current) = (nil, .latest)
            writeStamp(answered: system.now())
        } else {
            current = .installFailed(offer.version)
        }
    }

    private func installed(_ done: Result<URL, Error>, _ offer: Offer) {
        switch done {
        case .success(let staged):
            current = .ready(offer.version)
            whenQuiet(since: system.now()) { [self] in swapIn(staged, offer) }
        case .failure(let error):
            failed(error, offer)
        }
    }

    /// Restarts into the version that is ready, without waiting for a pause or a closed window.
    func restartNow() {
        // The wait that is under way sees it.
        guard case .ready(let version) = current else { return }
        (restartAsked, current) = (true, .restarting(version))
    }

    /// A restart in the middle of a word would leave its letters as typed, and one under an open
    /// window would lose what is being written there. The minute counts only while none is open.
    private func whenQuiet(since ready: TimeInterval, then act: @escaping () -> Void) {
        if swap.underway.isOver { return }
        let busy = isBusy()
        let since = busy ? system.now() : ready
        let paused = min(system.sinceKey(), system.sinceClick()) >= Updater.pause
        guard restartAsked || !busy && (paused || system.now() - since >= Updater.longestWait) else {
            return system.later(0.5) { [self] in whenQuiet(since: since, then: act) }
        }
        act()
    }

    /// Until now the running app stays as it is.
    private func swapIn(_ staged: URL, _ offer: Offer) {
        system.background { [self] in
            let swapped = Result {
                try swap.verify(staged, version: offer.version)
                try swap.swap(with: staged)
            }
            system.main { [self] in
                if case .failure(let error) = swapped {
                    swap.underway.remove(staged)
                    return failed(error, offer)
                }
                // At once, unless a window was opened meanwhile.
                guard isBusy(), !restartAsked else { return restart(staged, offer) }
                whenQuiet(since: system.now()) { [self] in restart(staged, offer) }
            }
        }
    }

    private func restart(_ staged: URL, _ offer: Offer) {
        // The new copy removes it: until we are gone macOS knows us by its files.
        swap.underway.release(staged)
        do {
            try system.restart(staged.lastPathComponent, restartAsked)
        } catch {
            // Back, so that the running app has its own files again.
            if (try? swap.swap(with: staged)) != nil { try? FileManager.default.removeItem(at: staged) }
            failed(error, offer)
        }
    }

    /// Quitting leaves none of an unfinished update behind.
    func quit() {
        swap.underway.end()
    }

    private func failed(_ error: Error, _ offer: Offer) {
        // Only the step or the code: a description can name the user's folders.
        let step = (error as? AppSwap.Failure)?.step
        system.log("update failed: \(step ?? "\((error as NSError).domain) \((error as NSError).code)")")
        if step == AppSwap.cannotSwap {
            current = .cannotReplace(offer.version)
        } else {
            current = .installFailed(offer.version)
        }
        if restartAsked { sayRestartFailed() }
    }

    /// The menu that asked for the restart is closed, so nothing else would say it. Not while
    /// quitting, which would leave the window behind.
    private func sayRestartFailed() {
        restartAsked = false
        if !swap.underway.isOver { system.showUpdate() }
    }

    func openReleases() {
        system.open(URL(string: Updater.releases + "/latest")!)
    }
}
