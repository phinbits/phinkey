import ServiceManagement

enum LoginItem {
    /// macOS keeps the real state, and the user can change it in System Settings.
    static func apply(enabled: Bool) {
        let service = SMAppService.mainApp
        guard enabled != (service.status == .enabled || service.status == .requiresApproval) else { return }
        do {
            if enabled { try service.register() } else { try service.unregister() }
        } catch {
            Alert.show("Không đổi được thiết lập khởi động cùng máy", error.localizedDescription)
        }
    }
}
