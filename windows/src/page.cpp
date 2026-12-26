#include "page.h"

#include "dialogs.h"
#include "settings_model.h"
#include "strings.h"

#include <uxtheme.h>

namespace vkey {

Page::~Page() {
  if (!dialog_) return;
  // The derived part is gone already, so messages sent while closing must not reach it.
  SetWindowLongPtrW(dialog_, DWLP_USER, 0);
  DestroyWindow(dialog_);
}

HWND Page::open(HWND parent) {
  return CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(template_id()), parent,
                            on_message, reinterpret_cast<LPARAM>(this));
}

void Page::fit() {
  RECT client{};
  GetClientRect(dialog_, &client);
  scroll_to(0);
  // Windows hides the bar when everything fits.
  SCROLLINFO bar{sizeof bar, SIF_RANGE | SIF_PAGE, 0, full_height_ - 1,
                 static_cast<UINT>(client.bottom), 0, 0};
  SetScrollInfo(dialog_, SB_VERT, &bar, TRUE);
}

void Page::scroll_to(int position) {
  const int before = GetScrollPos(dialog_, SB_VERT);
  SetScrollPos(dialog_, SB_VERT, position, TRUE);
  // Windows keeps the position within the range.
  const int moved = before - GetScrollPos(dialog_, SB_VERT);
  if (moved == 0) return;
  ScrollWindowEx(dialog_, 0, moved, nullptr, nullptr, nullptr, nullptr,
                 SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
}

void Page::on_scroll_bar(int action) {
  SCROLLINFO bar{sizeof bar, SIF_ALL, 0, 0, 0, 0, 0};
  if (!GetScrollInfo(dialog_, SB_VERT, &bar)) return;
  const int page = static_cast<int>(bar.nPage);
  switch (action) {
    case SB_LINEUP:
      return scroll_to(bar.nPos - page / 10);
    case SB_LINEDOWN:
      return scroll_to(bar.nPos + page / 10);
    case SB_PAGEUP:
      return scroll_to(bar.nPos - page);
    case SB_PAGEDOWN:
      return scroll_to(bar.nPos + page);
    case SB_THUMBTRACK:
      return scroll_to(bar.nTrackPos);
    case SB_TOP:
      return scroll_to(0);
    case SB_BOTTOM:
      return scroll_to(bar.nMax);
  }
}

INT_PTR Page::run_modal(HWND owner) {
  filling_ = true;
  const INT_PTR result =
      DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(template_id()), owner, on_message,
                      reinterpret_cast<LPARAM>(this));
  dialog_ = nullptr;
  if (result < 0) show_problem(owner, error_text(GetLastError()));
  return result;
}

INT_PTR CALLBACK Page::on_message(HWND dialog, UINT message, WPARAM wide, LPARAM data) {
  if (message == WM_INITDIALOG) {
    auto *page = reinterpret_cast<Page *>(data);
    page->dialog_ = dialog;
    SetWindowLongPtrW(dialog, DWLP_USER, data);
    if (GetWindowLongPtrW(dialog, GWL_STYLE) & WS_CHILD) {
      EnableThemeDialogTexture(dialog, ETDT_ENABLETAB);
    }
    RECT client{};
    GetClientRect(dialog, &client);
    page->full_height_ = client.bottom;
    page->init();
    page->filling_ = false;
    return TRUE;
  }
  auto *page = reinterpret_cast<Page *>(GetWindowLongPtrW(dialog, DWLP_USER));
  return page ? page->handle(message, wide, data) : FALSE;
}

INT_PTR Page::handle(UINT message, WPARAM wide, LPARAM data) {
  switch (message) {
    case WM_COMMAND:
      if (!filling_) on_command(LOWORD(wide), HIWORD(wide));
      return TRUE;
    case WM_NOTIFY:
      if (!filling_) on_notify(*reinterpret_cast<const NMHDR *>(data));
      return FALSE;
    case WM_VSCROLL:
      on_scroll_bar(LOWORD(wide));
      return TRUE;
    case WM_MOUSEWHEEL:
      on_scroll_bar(GET_WHEEL_DELTA_WPARAM(wide) > 0 ? SB_LINEUP : SB_LINEDOWN);
      return TRUE;
    case WM_DRAWITEM:
      on_draw(*reinterpret_cast<const DRAWITEMSTRUCT *>(data));
      return TRUE;
    default:
      return FALSE;
  }
}

std::string Page::text(int id) const {
  const HWND control = item(id);
  std::wstring text(static_cast<size_t>(GetWindowTextLengthW(control)) + 1, L'\0');
  const int size = GetWindowTextW(control, text.data(), static_cast<int>(text.size()));
  return narrow(std::wstring_view(text).substr(0, static_cast<size_t>(size)));
}

void Page::set_text(int id, const std::string &text) {
  SetDlgItemTextW(dialog_, id, widen(text).c_str());
}

void Page::check(int id, bool on) {
  CheckDlgButton(dialog_, id, on ? BST_CHECKED : BST_UNCHECKED);
}

void Page::add_choices(int id, std::span<const wchar_t *const> names) {
  for (const wchar_t *name : names) {
    SendDlgItemMessageW(dialog_, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
  }
}

size_t Page::chosen(int id) const {
  const LRESULT index = SendDlgItemMessageW(dialog_, id, CB_GETCURSEL, 0, 0);
  return index == CB_ERR ? 0 : static_cast<size_t>(index);
}

void Page::choose(int id, size_t index) {
  SendDlgItemMessageW(dialog_, id, CB_SETCURSEL, index, 0);
}

void Page::save_check(int id, const char *setting) {
  finish(write_flag(context_.core, setting, checked(id)));
}

void Page::finish(const std::string &problem) {
  if (problem.empty()) return context_.changed();
  show_problem(dialog_, fill(S_NOT_SAVED, widen(problem)));
}

}  // namespace vkey
