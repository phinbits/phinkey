import Foundation

/// HTTPS only, redirects included. Nothing about the user or the version goes along.
final class UpdateFetch: NSObject, URLSessionDataDelegate {
    private var limit = 0
    private var body = Data()
    private var status = 0
    private var problem: String?
    private let done = DispatchSemaphore(value: 0)

    /// One after the other over one connection. Waits, so never call it on the main thread. Fails
    /// when one of them does or holds more than `limit` bytes.
    static func get(_ urls: [URL], limit: Int, protocols: [AnyClass] = []) -> Result<[Data], AppSwap.Failure> {
        let fetch = UpdateFetch()
        let configuration = URLSessionConfiguration.ephemeral
        configuration.httpShouldSetCookies = false
        // Without these the system names the app's version and the user's languages.
        configuration.httpAdditionalHeaders = ["User-Agent": "PhinKey", "Accept-Language": "*"]
        configuration.timeoutIntervalForResource = 600
        if !protocols.isEmpty { configuration.protocolClasses = protocols }
        let session = URLSession(configuration: configuration, delegate: fetch, delegateQueue: nil)
        defer { session.finishTasksAndInvalidate() }
        var files: [Data] = []
        for url in urls {
            guard url.scheme == "https" else { return .failure(.init(step: "not https")) }
            (fetch.limit, fetch.body, fetch.status, fetch.problem) = (limit, Data(), 0, nil)
            session.dataTask(with: url).resume()
            fetch.done.wait()
            if let problem = fetch.problem { return .failure(.init(step: "\(url.lastPathComponent): \(problem)")) }
            files.append(fetch.body)
        }
        return .success(files)
    }

    func urlSession(
        _: URLSession, task _: URLSessionTask, willPerformHTTPRedirection _: HTTPURLResponse,
        newRequest request: URLRequest, completionHandler: @escaping (URLRequest?) -> Void
    ) {
        completionHandler(request.url?.scheme == "https" ? request : nil)
    }

    func urlSession(
        _: URLSession, dataTask _: URLSessionDataTask, didReceive response: URLResponse,
        completionHandler: @escaping (URLSession.ResponseDisposition) -> Void
    ) {
        status = (response as? HTTPURLResponse)?.statusCode ?? 0
        if status != 200 {
            problem = "status \(status)"
        } else if response.expectedContentLength > limit {
            problem = "too large"
        }
        completionHandler(problem == nil ? .allow : .cancel)
    }

    func urlSession(_: URLSession, dataTask: URLSessionDataTask, didReceive data: Data) {
        guard body.count + data.count <= limit else {
            problem = "too large"
            return dataTask.cancel()
        }
        body.append(data)
    }

    func urlSession(_: URLSession, task _: URLSessionTask, didCompleteWithError error: Error?) {
        // Ours, when we cancelled, says more than the system's.
        if let error, problem == nil { problem = "error \((error as NSError).code)" }
        done.signal()
    }
}
