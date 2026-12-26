// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "VKey",
    platforms: [.macOS(.v13)],
    targets: [
        .target(name: "CVKey"),
        .executableTarget(
            name: "VKey",
            dependencies: ["CVKey"],
            linkerSettings: [.unsafeFlags(["-L../target/release"]), .linkedLibrary("vkey_core")]
        ),
        // Types into real apps and reads the result back. A developer tool, not part of the app.
        .executableTarget(name: "vkey-trial"),
        .testTarget(name: "VKeyTests", dependencies: ["VKey"]),
    ],
    swiftLanguageModes: [.v5]
)
