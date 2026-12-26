#pragma once

#include "win.h"

#include <shellapi.h>

namespace vkey {

// The message the tray sends to the owner window.
inline constexpr UINT kTrayMessage = WM_APP + 1;

class TrayIcon {
 public:
  explicit TrayIcon(HWND owner) : owner_(owner) {}
  ~TrayIcon();
  TrayIcon(const TrayIcon &) = delete;
  TrayIcon &operator=(const TrayIcon &) = delete;

  // False while there is no taskbar to show it on.
  bool show(HICON icon, const std::wstring &tip);
  // The taskbar started over and forgot its icons.
  void forget() { added_ = false; }
  void notify(const std::wstring &text);

 private:
  NOTIFYICONDATAW data(UINT flags) const;

  HWND owner_;
  bool added_ = false;
  std::wstring waiting_;  // a notice from before the icon was there
};

}  // namespace vkey
