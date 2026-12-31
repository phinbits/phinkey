import CVKey

struct StartNotice {
    var title: String
    var text: String
    /// For the log, without the folders.
    var log: String

    /// `detail` is the name of the copy that was kept, or what went wrong.
    init?(opened: UInt32, detail: String?) {
        guard let detail else { return nil }
        switch opened {
        case UInt32(VK_OPENED_SKIPPED):
            title = "Có thiết lập không đọc được"
            text = "Một số thiết lập trong tệp cài đặt không đọc được nên trở về mặc định. "
                + "Một bản của tệp cũ được giữ lại, tên là \(detail)."
            log = "settings file: some settings unreadable, copy kept"
        case UInt32(VK_OPENED_KEPT):
            title = "Thay đổi sẽ không được lưu"
            text = "\(appName) không đọc được hết tệp cài đặt và cũng không cất được bản sao, nên để nguyên tệp cũ. "
                + "Thay đổi từ bây giờ sẽ không được giữ lại.\n\n\(detail)"
            log = "settings file: unreadable and left in place, nothing will be saved"
        default:
            title = "Không đọc được tệp cài đặt"
            text = detail
            log = "settings file: unreadable, set aside"
        }
    }
}
