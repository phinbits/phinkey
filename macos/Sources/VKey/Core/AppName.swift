import Foundation

/// The name people see. It comes from app.sh by way of the bundle; tests run without a bundle.
let appName = Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? "VKey"
