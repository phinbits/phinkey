#include "dialogs.h"

#include "strings.h"

#include <commdlg.h>

namespace vkey {
namespace {

// The value holds blue in its high byte, the other way round from #RRGGBB.
uint32_t swap_red_and_blue(uint32_t color) {
  return RGB((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
}

// These windows return false both when the user cancels and when they fail.
void report_failure(HWND owner) {
  const DWORD error = CommDlgExtendedError();
  if (error) show_problem(owner, fill(S_PICKER_FAILED, std::to_wstring(error)));
}

}  // namespace

void show_problem(HWND owner, const std::wstring &text) {
  MessageBoxW(owner, text.c_str(), S_APP, MB_OK | MB_ICONWARNING);
}

void show_message(HWND owner, const std::wstring &text) {
  MessageBoxW(owner, text.c_str(), S_APP, MB_OK | MB_ICONINFORMATION);
}

std::optional<std::wstring> pick_file(HWND owner, const FileQuestion &question) {
  std::wstring path(32768, L'\0');
  OPENFILENAMEW dialog{};
  dialog.lStructSize = sizeof dialog;
  dialog.hwndOwner = owner;
  dialog.lpstrFilter = question.filter;
  dialog.lpstrFile = path.data();
  dialog.nMaxFile = static_cast<DWORD>(path.size());
  dialog.lpstrTitle = question.title;
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
  if (!GetOpenFileNameW(&dialog)) {
    report_failure(owner);
    return std::nullopt;
  }
  path.resize(wcslen(path.c_str()));
  return path;
}

std::optional<std::wstring> pick_save_file(HWND owner, const FileQuestion &question,
                                           const wchar_t *suggested) {
  std::wstring path(32768, L'\0');
  wcsncpy(path.data(), suggested, path.size() - 1);
  OPENFILENAMEW dialog{};
  dialog.lStructSize = sizeof dialog;
  dialog.hwndOwner = owner;
  dialog.lpstrFilter = question.filter;
  dialog.lpstrFile = path.data();
  dialog.nMaxFile = static_cast<DWORD>(path.size());
  dialog.lpstrTitle = question.title;
  dialog.lpstrDefExt = L"json";
  dialog.Flags = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
  if (!GetSaveFileNameW(&dialog)) {
    report_failure(owner);
    return std::nullopt;
  }
  path.resize(wcslen(path.c_str()));
  return path;
}

bool confirm(HWND owner, const std::wstring &text) {
  const UINT style = MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2;
  return MessageBoxW(owner, text.c_str(), S_APP, style) == IDYES;
}

std::optional<uint32_t> pick_color(HWND owner, uint32_t initial) {
  static COLORREF custom[16] = {};
  CHOOSECOLORW dialog{};
  dialog.lStructSize = sizeof dialog;
  dialog.hwndOwner = owner;
  dialog.rgbResult = swap_red_and_blue(initial);
  dialog.lpCustColors = custom;
  dialog.Flags = CC_FULLOPEN | CC_RGBINIT;
  if (!ChooseColorW(&dialog)) {
    report_failure(owner);
    return std::nullopt;
  }
  return swap_red_and_blue(dialog.rgbResult);
}

}  // namespace vkey
