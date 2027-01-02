func updateItems(_ state: UpdateState) -> [MenuItem] {
    switch state {
    case .idle, .latest, .checkFailed: [MenuItem(title: "Kiểm tra bản mới", command: .checkUpdate)]
    case .checking: [MenuItem(title: "Đang kiểm tra…", enabled: false)]
    case .available(let version), .cannotReplace(let version):
        [MenuItem(title: "Cập nhật lên \(version)…", command: .showUpdate)]
    case .installing(let version): [MenuItem(title: "Đang tải bản \(version)…", enabled: false)]
    case .ready(let version):
        [MenuItem(title: "Khởi động lại để cập nhật \(version)", command: .restartUpdate)]
    case .restarting: [MenuItem(title: "Đang khởi động lại…", enabled: false)]
    case .installFailed: [MenuItem(title: "Chưa cập nhật được…", command: .showUpdate)]
    }
}
