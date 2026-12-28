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
#define S_THIS_APP W("ứng dụng này")
#define S_MENU_VNI W("VNI")
#define S_MENU_TELEX W("Telex")
#define S_MENU_APP W("Thiết lập cho %1")
#define S_MENU_MACRO_TABLE W("Bảng gõ tắt...")
#define S_MENU_SETTINGS W("Cài đặt...")
#define S_MENU_BLOCKED W("%1 chạy với quyền quản trị nên " APP_NAME " không gõ được")
#define S_MENU_ELEVATE W("Chạy lại với quyền quản trị")
#define S_MENU_QUIT W("Thoát")

// App rules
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
#define S_ICON_NO_IMAGE W("Không mở được ảnh %1.")
#define S_ICON_NO_TEXT W("Biểu tượng chưa có gì để vẽ.")
#define S_ICON_BAD_SYMBOL W("%1 không phải mã ký hiệu. Hãy dùng bốn chữ số hệ 16, ví dụ E765.")
#define S_ICON_FAILED W("Không vẽ được biểu tượng.")

// Problems
#define S_NOT_SAVED W("Chưa lưu: %1.")
#define S_AUTOSTART_FAILED W("Không đổi được thiết lập khởi động cùng máy: %1")
#define S_NOT_SETTINGS W("Tệp này không phải là cài đặt của " APP_NAME ".")
#define S_WINDOW_FAILED W("Không mở được cửa sổ cài đặt: %1")
#define S_SETTINGS_BROKEN W("Không đọc được tệp cài đặt nên " APP_NAME " dùng thiết lập mặc định. Tệp cũ được giữ lại, tên có thêm .broken và một con số.\n\n%1")
#define S_SAVE_FAILED W("Chưa lưu được cài đặt: %1")
#define S_HOOK_FAILED W(APP_NAME " không đọc được bàn phím: %1")
#define S_WATCH_FAILED W(APP_NAME " không biết ứng dụng nào đang mở: %1")
#define S_INPUT_REFUSED W("Windows từ chối các phím " APP_NAME " gửi. Hãy xem lại từ vừa gõ.")
#define S_OTHER_KEYBOARD W("%1 cũng đang chạy. Hai bộ gõ sẽ cùng sửa một phím, nên hãy thoát một bên.")
#define S_ELEVATE_FAILED W(APP_NAME " không chạy lại được với quyền quản trị: %1")
#define S_NO_APPDATA W("Không tìm thấy thư mục cài đặt.")
