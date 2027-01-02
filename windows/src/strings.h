// Every text the user can read. Also included by vkey.rc, so it holds only #defines.
#pragma once

#include "app_name.h"

// windres misreads letters outside ASCII in L"" strings, but converts plain ones correctly.
#ifdef RC_INVOKED
#define W(text) text
#else
#define WIDE(text) L##text
#define W(text) WIDE(text)  // two steps, so that APP_NAME is replaced first
#endif

#define S_APP W(APP_NAME)
#define S_VIETNAMESE W("Tiếng Việt")
#define S_ENGLISH W("Tiếng Anh")

// Tray
#define S_TIP_VIETNAMESE W(APP_NAME ": Tiếng Việt (%1)")
#define S_TIP_ENGLISH W(APP_NAME ": Tiếng Anh")
#define S_TIP_BLOCKED W("%1 chạy với quyền quản trị nên " APP_NAME " không gõ được. Bấm chuột phải để chạy lại " APP_NAME ".")
#define S_TIP_NEWER W("\nCó bản %1")
#define S_THIS_APP W("ứng dụng này")
#define S_MENU_VNI W("VNI")
#define S_MENU_TELEX W("Telex")
#define S_MENU_APP W("Thiết lập cho %1")
#define S_MENU_MACRO_TABLE W("Bảng gõ tắt...")
#define S_MENU_TYPING W("Khi gõ")
#define S_MENU_SPELLING W("Chính tả")
#define S_MENU_MACROS W("Gõ tắt")
#define S_MENU_SHORTCUTS W("Phím tắt")
#define S_MENU_SYSTEM W("Hệ thống")
#define S_MENU_SETTINGS W("Cài đặt...")
#define S_MENU_BLOCKED W("%1 chạy với quyền quản trị nên " APP_NAME " không gõ được")
#define S_MENU_ELEVATE W("Chạy lại với quyền quản trị")
#define S_MENU_QUIT W("Thoát")
#define S_MENU_VERSION W(APP_NAME " %1")

// Updates
#define S_CHECK_UPDATE W("Kiểm tra bản mới")
#define S_CHECK_UPDATES W("Tự kiểm tra bản mới")
#define S_CHECKING_UPDATE W("Đang kiểm tra...")
#define S_UPDATE_TO W("Cập nhật lên %1...")
#define S_UPDATING W("Đang tải bản %1...")
#define S_UPDATE_RESTART W("Khởi động lại để cập nhật %1")
#define S_UPDATE_RESTARTING W("Đang khởi động lại...")
#define S_UPDATE_FAILED W("Chưa cập nhật được...")
#define S_STRANDED W("Không đưa được chương trình về chỗ cũ nên chưa cập nhật được. Bản đang dùng là tệp \"%1\" trong cùng thư mục, hãy mở tệp đó.")
#define S_BOX_LATEST W("Bạn đang dùng bản mới nhất (%1).")
#define S_BOX_CHECK_FAILED W("Chưa kiểm tra được bản mới. Hãy thử lại sau.")
#define S_BOX_AVAILABLE W("Có bản %1. Bạn đang dùng bản %2. Cập nhật ngay?")
#define S_BOX_READY W("Bản %1 đã sẵn sàng. Khởi động lại ngay?")
#define S_BOX_FAILED W("Chưa cập nhật được. Thử lại?")
#define S_BOX_CANNOT_REPLACE W("Không thay được ứng dụng ở chỗ hiện tại. Mở trang tải về?")

// Typing
#define S_RESTORE_ENGLISH W("Cả từ tiếng Anh hay gặp")
#define S_FOREIGN_INITIALS W("Cho phép dzô, krông, fá")
#define S_FREE_MARKING W("Đặt dấu tự do")
#define S_MODERN_TONE W("Đặt dấu kiểu hoà, thuý")
#define S_AUTO_CAPITAL W("Tự viết hoa đầu câu")
#define S_AUTO_SWITCH W("Tự chuyển sang tiếng Việt")
#define S_PER_APP_MEMORY W("Nhớ ngôn ngữ của từng ứng dụng")
#define S_START_VIETNAMESE W("Mặc định tiếng Việt")
#define S_TELEX_W W("Phím w ra ư")
#define S_TELEX_BRACKETS W("Phím [ và ] ra ơ và ư")
#define S_MACROS_IN_ENGLISH W("Vẫn gõ tắt khi tắt tiếng Việt")

// Shortcuts
#define S_SWITCH_HOTKEY W("Chuyển Việt – Anh")
#define S_SWITCH_HOTKEY_2 W("Phím chuyển thứ hai")
#define S_UNDO_HOTKEY W("Khôi phục từ đang gõ")
#define S_NO_HOTKEY W("Không dùng")
#define S_KEY_SPACE W("Dấu cách")

// System
#define S_START_AT_LOGIN W("Khởi động cùng máy")
#define S_SWITCH_SOUND W("Âm thanh khi chuyển ngôn ngữ")
#define S_MENU_ICON W("Biểu tượng")
#define S_ICON_BLOCK W("Khối")
#define S_ICON_LETTER W("Chữ")
#define S_ICON_OUTLINE W("Viền")
#define S_ICON_KEY W("Phím")
#define S_ICON_COLOR W("Màu")
#define S_EXPORT W("Xuất cài đặt...")
#define S_IMPORT W("Nhập cài đặt...")
#define S_DEBUG_LOG W("Ghi nhật ký để tìm lỗi")
#define S_SHOW_LOG W("Mở nhật ký")
#define S_SETTINGS_FILES W("Cài đặt " APP_NAME)
#define S_SETTINGS_FILE_NAME W("Cài đặt " APP_NAME ".json")
#define S_IMPORT_TITLE W("Chọn tệp cài đặt đã xuất từ " APP_NAME)
#define S_IMPORT_CONFIRM W("Thay toàn bộ cài đặt hiện tại? Gõ tắt và thiết lập ứng dụng đang có sẽ mất. Hãy xuất ra tệp trước nếu bạn muốn giữ lại.")
#define S_EXPORT_FAILED W("Chưa xuất được cài đặt: %1")
#define S_READ_FAILED W("Không đọc được tệp: %1")
#define S_DIALOG_FAILED W("Không mở được hộp chọn tệp: %1")

// The macro table as a file
#define S_MACRO_FILE_HEADER W( \
    "BẢNG GÕ TẮT CỦA PHINKEY\n" \
    "\n" \
    "Mỗi dòng là một từ gõ tắt:  từ viết tắt = nội dung\n" \
    "Sửa xong, lưu tệp (Ctrl+S) là dùng được ngay.\n" \
    "\n" \
    "Vài ví dụ. Xoá dấu # ở đầu dòng để dùng:\n" \
    "vn = Việt Nam\n" \
    "sdt = 0900 000 000\n" \
    ":smile: = 🙂\n" \
    "kt = Kính thư,\\nNguyễn Văn A\n" \
    "\n" \
    "Muốn xuống dòng trong nội dung, viết \\n như ví dụ cuối.\n" \
    "Dòng có dấu # ở đầu thì " APP_NAME " bỏ qua. Thêm # vào đầu dòng để tạm tắt một từ hoặc để ghi chú.")
#define S_MACRO_FILE_FAILED W("Không mở được tệp gõ tắt: %1")
#define S_MACRO_WATCH_ENDED W(APP_NAME " không theo dõi được tệp gõ tắt nữa: %1 Hãy mở lại bảng gõ tắt để dùng những gì vừa lưu.")
#define S_MACRO_MERGED W("Bảng gõ tắt cũng đã đổi ở nơi khác, nên " APP_NAME " giữ lại mục của cả hai bên. Hãy mở lại bảng gõ tắt để xem đủ.")
#define S_MACRO_NOT_UTF8 W("Dòng %1 của tệp gõ tắt có chữ không đọc được. Hãy lưu tệp lại dạng UTF-8. " APP_NAME " vẫn dùng bảng cũ.")
#define S_MACRO_NO_EQUALS W("Dòng %1 của tệp gõ tắt thiếu dấu =. Hãy viết như vn = Việt Nam (xuống dòng thì viết \\n), hoặc thêm # ở đầu dòng. " APP_NAME " vẫn dùng bảng cũ.")
#define S_MACRO_NO_NAME W("Dòng %1 của tệp gõ tắt thiếu từ viết tắt trước dấu =. Hãy viết thêm, hoặc thêm # ở đầu dòng. " APP_NAME " vẫn dùng bảng cũ.")
#define S_MACRO_NO_TEXT W("Dòng %1 của tệp gõ tắt chưa có nội dung sau dấu =. Hãy viết thêm, hoặc thêm # ở đầu dòng. " APP_NAME " vẫn dùng bảng cũ.")
#define S_MACRO_SPACE W("Dòng %1 của tệp gõ tắt có dấu cách trong từ viết tắt. Hãy viết liền, như vn = Việt Nam, hoặc thêm # ở đầu dòng. " APP_NAME " vẫn dùng bảng cũ.")
#define S_MACRO_TWICE W("Từ viết tắt “%1” có ở cả dòng %2 của tệp gõ tắt. Hãy đổi hoặc xoá một dòng. " APP_NAME " vẫn dùng bảng cũ.")
#define S_MACRO_BOTH_LINES W("%1 và %2")
#define S_MACRO_BLANK W("Tệp gõ tắt trống nên " APP_NAME " vẫn dùng bảng cũ. Muốn xoá hết, hãy chừa lại các dòng chú thích.")

// App rules
#define S_METHOD W("Kiểu gõ")
#define S_METHOD_SHARED W("Theo cài đặt chung")
#define S_OUTPUT W("Cách ghi chữ")
#define S_NO_CAPITALS W("Không tự viết hoa đầu câu")
#define S_DELAY W("Nghỉ giữa các phím")
#define S_NO_DELAY W("Không nghỉ")
#define S_DELAY_MS W("%1 ms")

#define S_LANGUAGE_LAST W("Dùng ngôn ngữ lần trước")
#define S_LANGUAGE_VIETNAMESE W("Luôn bắt đầu bằng tiếng Việt")
#define S_LANGUAGE_ENGLISH W("Luôn bắt đầu bằng tiếng Anh")
#define S_OUTPUT_AUTO W("Tự động")
#define S_OUTPUT_BACKSPACE W("Xoá lùi rồi ghi")
#define S_OUTPUT_GUARD W("Sửa lỗi trình duyệt")
#define S_OUTPUT_SELECT W("Bôi đen rồi ghi đè")

#define S_SPELL_CHECK W("&Kiểm tra chính tả")
#define S_RESTORE_MISSPELT W("Tự động khôi &phục với từ sai")
#define S_MACROS_ENABLED W("&Bật gõ tắt")

// Icons that can't be drawn
#define S_ICON_NO_IMAGE W("Không mở được ảnh của biểu tượng.")
#define S_ICON_NO_TEXT W("Biểu tượng chưa có gì để vẽ.")
#define S_ICON_BAD_SYMBOL W("%1 không phải mã ký hiệu. Hãy dùng bốn chữ số hệ 16, ví dụ E765.")
#define S_ICON_FAILED W("Không vẽ được biểu tượng.")

// Problems
#define S_NOT_SAVED W("Chưa lưu: %1.")
#define S_AUTOSTART_FAILED W("Không đổi được thiết lập khởi động cùng máy: %1")
#define S_NOT_SETTINGS W("Tệp này không phải là cài đặt của " APP_NAME ".")
#define S_IMPORT_SKIPPED W("Đã nhập cài đặt. Một số thiết lập không đọc được nên được bỏ qua.")
#define S_WINDOW_FAILED W("Không mở được cửa sổ cài đặt: %1")
#define S_SETTINGS_BROKEN W("Không đọc được tệp cài đặt nên " APP_NAME " dùng thiết lập mặc định. Tệp cũ được giữ lại, tên có thêm .broken và một con số.\n\n%1")
#define S_SAVE_FAILED W("Chưa lưu được cài đặt: %1")
#define S_SETTINGS_SKIPPED W("Một số thiết lập trong tệp cài đặt không đọc được nên trở về mặc định. Một bản của tệp cũ được giữ lại, tên là %1.")
#define S_SETTINGS_KEPT W(APP_NAME " không đọc được hết tệp cài đặt và cũng không cất được bản sao, nên để nguyên tệp cũ. Thay đổi từ bây giờ sẽ không được giữ lại.\n\n%1")
#define S_HOOK_FAILED W(APP_NAME " không đọc được bàn phím: %1")
#define S_WATCH_FAILED W(APP_NAME " không biết ứng dụng nào đang mở: %1")
#define S_INPUT_REFUSED W("Windows từ chối các phím " APP_NAME " gửi. Hãy xem lại từ vừa gõ.")
#define S_OTHER_KEYBOARD W("%1 cũng đang chạy. Hai bộ gõ sẽ cùng sửa một phím, nên hãy thoát một bên.")
#define S_ELEVATE_FAILED W(APP_NAME " không chạy lại được với quyền quản trị: %1")
#define S_ALREADY_RUNNING W(APP_NAME " đang chạy rồi.")
#define S_CANNOT_TAKE_OVER W("Không đóng được " APP_NAME " đang chạy. Hãy bấm chuột phải vào biểu tượng của nó, chọn Thoát, rồi mở lại.")
#define S_NO_APPDATA W("Không tìm thấy thư mục cài đặt.")
