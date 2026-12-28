#include "tray_menu.h"

namespace vkey {
namespace {

Menu build(const std::vector<MenuItem> &items);

void add(HMENU menu, const MenuItem &item) {
  if (item.text.empty()) {
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  } else if (!item.items.empty()) {
    Menu sub = build(item.items);
    // The parent menu destroys the submenu from here on.
    if (AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub.get()), item.text.c_str())) {
      sub.release();
    }
  } else {
    const UINT grey = item.enabled ? 0u : MF_GRAYED;
    const UINT check = item.checked && !item.radio ? MF_CHECKED : 0u;
    AppendMenuW(menu, MF_STRING | grey | check, item.command, item.text.c_str());
    if (item.checked && item.radio) {
      CheckMenuRadioItem(menu, item.command, item.command, item.command, MF_BYCOMMAND);
    }
  }
}

Menu build(const std::vector<MenuItem> &items) {
  Menu menu(CreatePopupMenu());
  for (const MenuItem &item : items) add(menu.get(), item);
  return menu;
}

}  // namespace

UINT show_tray_menu(HWND owner, POINT at, const std::vector<MenuItem> &items) {
  const Menu menu = build(items);
  // Without these two calls the menu stays open after a click elsewhere.
  SetForegroundWindow(owner);
  const UINT align = GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
  const int chosen = TrackPopupMenuEx(
      menu.get(), align | TPM_BOTTOMALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, at.x,
      at.y, owner, nullptr);
  PostMessageW(owner, WM_NULL, 0, 0);
  return static_cast<UINT>(chosen);
}

}  // namespace vkey
