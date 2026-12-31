import CryptoKit
import Foundation
import Security

/// The certificate releases are signed with: it signs their list and the app.
struct ReleaseKey {
    private let key: SecKey
    /// What the code signature of a new app must satisfy.
    let requirement: String

    init?(pem: String, bundleID: String) {
        let body = pem.split(whereSeparator: \.isNewline).filter { !$0.hasPrefix("-----") }.joined()
        guard let der = Data(base64Encoded: body),
            let certificate = SecCertificateCreateWithData(nil, der as CFData),
            let key = SecCertificateCopyKey(certificate)
        else { return nil }
        self.key = key
        let leaf = Insecure.SHA1.hash(data: der).map { String(format: "%02x", $0) }.joined()
        requirement = "identifier \"\(bundleID)\" and certificate leaf = H\"\(leaf)\""
    }

    func signed(_ list: Data, signature: Data) -> Bool {
        SecKeyVerifySignature(key, .rsaSignatureMessagePKCS1v15SHA256, list as CFData, signature as CFData, nil)
    }
}
