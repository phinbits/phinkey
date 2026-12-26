#include "tray_icon.h"

#include "strings.h"

#include <utility>

namespace vkey {
namespace {

template <size_t Size>
void copy(wchar_t (&target)[Size], const std::wstring &text) {
  target[text.copy(target, Size - 1)] = L'\0';
}

}  // namespace

TrayIcon::~TrayIcon() {
  NOTIFYICONDATAW icon = data(0);
  if (added_) Shell_NotifyIconW(NIM_DELETE, &icon);
}

// Named by window and number and not by GUID: Windows ties a GUID to one file path, so the icon
// would not appear after the program is moved.
NOTIFYICONDATAW TrayIcon::data(UINT flags) const {
  NOTIFYICONDATAW data{};
  data.cbSize = sizeof data;
  data.hWnd = owner_;
  data.uID = 1;
  data.uFlags = flags;
  return data;
}

bool TrayIcon::show(HICON icon, const std::wstring &tip) {
  NOTIFYICONDATAW now = data(NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP);
  now.uCallbackMessage = kTrayMessage;
  now.hIcon = icon;
  copy(now.szTip, tip);
  // Adding can time out and still have worked, so modifying is always tried first.
  if (Shell_NotifyIconW(NIM_MODIFY, &now)) {
    if (added_) return true;
  } else if (!Shell_NotifyIconW(NIM_ADD, &now)) {
    added_ = false;
    return false;
  }
  added_ = true;
  now.uVersion = NOTIFYICON_VERSION_4;
  Shell_NotifyIconW(NIM_SETVERSION, &now);
  if (!waiting_.empty()) notify(std::exchange(waiting_, {}));
  return true;
}

void TrayIcon::notify(const std::wstring &text) {
  if (!added_) {
    waiting_ = text;
    return;
  }
  NOTIFYICONDATAW balloon = data(NIF_INFO);
  copy(balloon.szInfoTitle, S_APP);
  copy(balloon.szInfo, text);
  balloon.dwInfoFlags = NIIF_WARNING;
  Shell_NotifyIconW(NIM_MODIFY, &balloon);
}

}  // namespace vkey
