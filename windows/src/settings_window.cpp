#include "settings_window.h"

#include "dialogs.h"
#include "pages.h"
#include "resource.h"
#include "strings.h"

#include <algorithm>
#include <utility>

namespace vkey {
namespace {

constexpr UINT kRescale = WM_APP + 1;

// In the order of SettingsTab.
constexpr const wchar_t *kTabs[] = {S_TAB_GENERAL, S_TAB_APPS, S_TAB_MACROS, S_TAB_ADVANCED};

std::unique_ptr<Page> make_page(SettingsTab tab, PageContext &context) {
  switch (tab) {
    case SettingsTab::Apps:
      return std::make_unique<AppsPage>(context);
    case SettingsTab::Macros:
      return std::make_unique<MacrosPage>(context);
    case SettingsTab::Advanced:
      return std::make_unique<AdvancedPage>(context);
    default:
      return std::make_unique<GeneralPage>(context);
  }
}

}  // namespace

void SettingsWindow::show(std::optional<SettingsTab> tab) {
  if (!window_) {
    CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), nullptr,
                       on_message, reinterpret_cast<LPARAM>(this));
    if (!window_) return show_problem(nullptr, error_text(GetLastError()));
  }
  if (tab) select(*tab);
  ShowWindow(window_, IsIconic(window_) ? SW_RESTORE : SW_SHOW);
  // A dialog of the window stays in front of it.
  SetForegroundWindow(GetLastActivePopup(window_));
}

// While a dialog of the page is open, the page is still running the command that opened it.
void SettingsWindow::select(SettingsTab tab) {
  const HWND tabs = GetDlgItem(window_, IDC_TABS);
  const int index = static_cast<int>(tab);
  if (!IsWindowEnabled(window_) || TabCtrl_GetCurSel(tabs) == index) return;
  TabCtrl_SetCurSel(tabs, index);
  open_page();
}

void SettingsWindow::refresh() {
  if (page_) page_->refresh();
}

INT_PTR CALLBACK SettingsWindow::on_message(HWND window, UINT message, WPARAM wide, LPARAM data) {
  if (message == WM_INITDIALOG) {
    SetWindowLongPtrW(window, DWLP_USER, data);
    reinterpret_cast<SettingsWindow *>(data)->init(window);
    return TRUE;
  }
  auto *self = reinterpret_cast<SettingsWindow *>(GetWindowLongPtrW(window, DWLP_USER));
  return self ? self->handle(message, wide, data) : FALSE;
}

INT_PTR SettingsWindow::handle(UINT message, WPARAM wide, LPARAM data) {
  switch (message) {
    case WM_NOTIFY:
      if (reinterpret_cast<const NMHDR *>(data)->code == TCN_SELCHANGE) open_page();
      return FALSE;
    case WM_ACTIVATE:
      if (LOWORD(wide) != WA_INACTIVE) refresh();
      return FALSE;
    case WM_DPICHANGED:
      // The dialog resizes itself after this returns.
      PostMessageW(window_, kRescale, 0, 0);
      return FALSE;
    case kRescale:
      rescale();
      return TRUE;
    case WM_ENABLE:
      if (wide && rescale_later_) PostMessageW(window_, kRescale, 0, 0);
      return FALSE;
    case WM_COMMAND:
      if (LOWORD(wide) == IDOK && page_) page_->confirm();
      // The taskbar can close the window while a dialog of the page is open, and the page is still
      // running the command that opened it.
      if (LOWORD(wide) == IDCANCEL && IsWindowEnabled(window_)) close();
      return TRUE;
    default:
      return FALSE;
  }
}

void SettingsWindow::init(HWND window) {
  window_ = window;
  const HWND tabs = GetDlgItem(window, IDC_TABS);
  int index = 0;
  for (const wchar_t *title : kTabs) {
    TCITEMW tab{};
    tab.mask = TCIF_TEXT;
    tab.pszText = const_cast<wchar_t *>(title);
    TabCtrl_InsertItem(tabs, index++, &tab);
  }
  set_icons();
  open_page();
}

void SettingsWindow::set_icons() {
  const UINT dpi = GetDpiForWindow(window_);
  // Always in a box, because the title bar and the taskbar can have opposite colours.
  const IconStyle style{"text", "V", "#FFFFFF", "#C62828", false};
  small_icon_ = draw_icon({style, GetSystemMetricsForDpi(SM_CXSMICON, dpi)}).icon;
  large_icon_ = draw_icon({style, GetSystemMetricsForDpi(SM_CXICON, dpi)}).icon;
  SendMessageW(window_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small_icon_.get()));
  SendMessageW(window_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(large_icon_.get()));
}

void SettingsWindow::open_page() {
  const HWND tabs = GetDlgItem(window_, IDC_TABS);
  page_.reset();
  page_ = make_page(static_cast<SettingsTab>(TabCtrl_GetCurSel(tabs)), context_);
  const HWND page = page_->open(window_);
  if (!page) return show_problem(window_, error_text(GetLastError()));
  fit(page);
  RECT area{};
  GetClientRect(tabs, &area);
  TabCtrl_AdjustRect(tabs, FALSE, &area);
  MapWindowPoints(tabs, window_, reinterpret_cast<POINT *>(&area), 2);
  SetWindowPos(page, HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top,
               SWP_SHOWWINDOW | SWP_NOACTIVATE);
  page_->fit();
}

// Makes the dialog as tall as the page shown, but no taller than the screen.
void SettingsWindow::fit(HWND page) {
  const HWND tabs = GetDlgItem(window_, IDC_TABS);
  RECT wanted{}, shown{}, outer{}, window{};
  GetWindowRect(page, &wanted);
  GetWindowRect(tabs, &outer);
  shown = outer;
  TabCtrl_AdjustRect(tabs, FALSE, &shown);
  LONG grow = (wanted.bottom - wanted.top) - (shown.bottom - shown.top);
  GetWindowRect(window_, &window);
  MONITORINFO monitor{sizeof(MONITORINFO), {}, {}, 0};
  GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor);
  const LONG screen = monitor.rcWork.bottom - monitor.rcWork.top;
  const LONG height = std::min(window.bottom - window.top + grow, screen);
  grow = height - (window.bottom - window.top);
  if (grow == 0) return;
  SetWindowPos(tabs, nullptr, 0, 0, outer.right - outer.left, outer.bottom - outer.top + grow,
               SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  const LONG top = std::max(monitor.rcWork.top, std::min(window.top, monitor.rcWork.bottom - height));
  SetWindowPos(window_, nullptr, window.left, top, window.right - window.left, height,
               SWP_NOZORDER | SWP_NOACTIVATE);
  InvalidateRect(window_, nullptr, TRUE);
}

// A new page takes the new scale from its parent. While a file or message window is open the page
// is still running the command that opened it, so the page is replaced after that.
void SettingsWindow::rescale() {
  rescale_later_ = !IsWindowEnabled(window_);
  if (rescale_later_) return;
  set_icons();
  open_page();
}

void SettingsWindow::close() {
  if (!window_) return;
  page_.reset();
  DestroyWindow(std::exchange(window_, nullptr));
  small_icon_.reset();
  large_icon_.reset();
}

}  // namespace vkey
