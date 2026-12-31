func updateItems(_ state: UpdateState) -> [MenuItem] {
    switch state {
    case .idle: [MenuItem(title: "Kiểm tra bản mới", command: .checkUpdate)]
    case .checking: [MenuItem(title: "Đang kiểm tra…", enabled: false)]
    case .latest: [MenuItem(title: "Đã là bản mới nhất", command: .checkUpdate)]
    case .checkFailed: [MenuItem(title: "Chưa kiểm tra được. Thử lại", command: .checkUpdate)]
    case .available(let version): [MenuItem(title: "Cập nhật lên \(version)", command: .installUpdate)]
    case .installing(let version): [MenuItem(title: "Đang tải bản \(version)…", enabled: false)]
    case .ready(let version):
        [MenuItem(title: "Bản \(version) đã sẵn sàng, sẽ cài khi bạn ngừng gõ hoặc đóng cài đặt", enabled: false)]
    case .installFailed:
        [
            MenuItem(title: "Chưa cập nhật được. Thử lại", command: .installUpdate),
            MenuItem(title: "Mở trang tải về", command: .openReleases),
        ]
    }
}
