#include "tray_menu.h"

#include "app_choices.h"

namespace vkey {
namespace {

void add(HMENU menu, UINT command, const wchar_t *text, bool checked = false) {
  AppendMenuW(menu, MF_STRING, command, text);
  if (checked) CheckMenuRadioItem(menu, command, command, command, MF_BYCOMMAND);
}

void add_line(HMENU menu) { AppendMenuW(menu, MF_SEPARATOR, 0, nullptr); }

// A menu shows a single & as an underline.
std::wstring escaped(const std::wstring &text) {
  std::wstring out;
  for (const wchar_t ch : text) out.append(ch == L'&' ? 2 : 1, ch);
  return out;
}

void add_app_rule(HMENU menu, const AppRule &app) {
  Menu rule(CreatePopupMenu());
  const auto language = static_cast<UINT>(language_of(app));
  for (UINT i = 0; i < std::size(kLanguageNames); ++i) {
    add(rule.get(), kMenuLanguage + i, kLanguageNames[i], i == language);
  }
  add_line(rule.get());
  const size_t output = output_index(app.output);
  for (UINT i = 0; i < std::size(kOutputNames); ++i) {
    add(rule.get(), kMenuOutput + i, kOutputNames[i], i == output);
  }
  const std::wstring title = fill(S_MENU_APP, escaped(widen(app.id)));
  // The parent menu destroys the submenu from here on.
  if (AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(rule.get()), title.c_str())) {
    rule.release();
  }
}

}  // namespace

UINT show_tray_menu(HWND owner, POINT at, const MenuState &state) {
  const Menu menu(CreatePopupMenu());
  add(menu.get(), kMenuVietnamese, S_VIETNAMESE, state.vietnamese);
  add(menu.get(), kMenuEnglish, S_ENGLISH, !state.vietnamese);
  add_line(menu.get());
  add(menu.get(), kMenuVni, S_MENU_VNI, !state.telex);
  add(menu.get(), kMenuTelex, S_MENU_TELEX, state.telex);
  add_line(menu.get());
  if (!state.app.id.empty()) add_app_rule(menu.get(), state.app);
  add(menu.get(), kMenuSettings, S_MENU_SETTINGS);
  if (!state.elevated) add(menu.get(), kMenuElevate, S_MENU_ELEVATE);
  add_line(menu.get());
  add(menu.get(), kMenuQuit, S_MENU_QUIT);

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
