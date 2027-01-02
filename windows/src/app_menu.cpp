// What the tray icon and its menu do.
#include "app.h"
#include "dialogs.h"
#include "edition.h"
#include "explorer.h"
#include "process_info.h"
#include "settings_model.h"
#include "strings.h"
#include "tray_menu.h"

#include <windowsx.h>

namespace vkey {
namespace {
constexpr UINT kTrayRetryMs = 2000;

std::wstring shown_name(const ProcessInfo &app) {
  return app.name.empty() ? S_THIS_APP : app.name;
}
}  // namespace

void App::on_tray(WPARAM wide, LPARAM data) {
  switch (LOWORD(data)) {
    case NIN_SELECT:
      core_.toggle();
      return language_switched();
    // Enter sends this twice, which would switch the language and back.
    case NIN_KEYSELECT:
    case WM_CONTEXTMENU:
      return open_menu({GET_X_LPARAM(wide), GET_Y_LPARAM(wide)});
  }
}

void App::refresh_tray() {
  if (!tray_) return;
  const bool vietnamese = core_.vietnamese();
  const ProcessInfo front = foreground_.front();
  std::wstring tip = S_TIP_ENGLISH;
  if (vietnamese) {
    const std::string method = method_in(core_, narrow(front.name)).name;
    tip = fill(S_TIP_VIETNAMESE, method == "telex" ? S_MENU_TELEX : S_MENU_VNI);
  }
  const std::string &newer = updates_.offer().version;
  // Windows cuts a long tip, and a warning with the name of an app leaves no room for both.
  if (front.above_us) {
    tip = fill(S_TIP_BLOCKED, shown_name(front));
  } else if (!newer.empty()) {
    tip += fill(S_TIP_NEWER, widen(newer));
  }
  // A warning matters more than news.
  const Badge badge = front.above_us ? Badge::Warning : newer.empty() ? Badge::None : Badge::Newer;
  if (!tray_->show(icons_.get(vietnamese, badge), tip)) {
    SetTimer(window_, kTrayTimer, kTrayRetryMs, nullptr);
    return;
  }
  if (icons_.problem() == reported_icon_problem_) return;
  reported_icon_problem_ = icons_.problem();
  // The settings window says it itself.
  if (!reported_icon_problem_.empty() && !settings_.is_open()) tray_->notify(reported_icon_problem_);
}

void App::open_menu(POINT at) {
  if (menu_open_) return;
  menu_open_ = true;
  const ProcessInfo front = foreground_.front();
  MenuState state = update_menu_state();
  state.app = narrow(front.name);
  state.vietnamese = core_.vietnamese();
  state.elevated = is_elevated();
  state.has_window = kHasWindow;
  state.has_log = has_log(settings_path_);
  if (front.above_us) state.blocked_by = shown_name(front);
  const TrayMenu menu = tray_menu(core_, state);
  const UINT command = show_tray_menu(window_, at, menu.items);
  // Stays set while a dialog waits, so that no second one can be opened.
  choose(command, menu, state.app);
  menu_open_ = false;
  teller_.resume();
}

void App::choose(UINT command, const TrayMenu &menu, const std::string &app) {
  if (command >= kMenuChange) return apply(menu.changes[command - kMenuChange]);
  if (command >= kMenuLanguage) return set_app_language(command, app);
  switch (command) {
    case kMenuVietnamese:
    case kMenuEnglish:
      return set_language(command == kMenuVietnamese);
    case kMenuMacroTable:
      return kHasWindow ? show_settings("macros") : open_macro_file();
    case kMenuSettings:
      return show_settings();
    case kMenuElevate:
      return restart_elevated();
    case kMenuExport:
      return export_settings();
    case kMenuImport:
      return replace_settings();
    case kMenuShowLog:
      if (const std::wstring problem = show_log(settings_path_); !problem.empty()) {
        show_problem(nullptr, problem);
      }
      return;
    case kMenuCheckUpdate:
      if (kHasWindow) show_settings("system");
      return look_for_update(true);
    case kMenuShowUpdate:
      return kHasWindow ? show_settings("system") : teller_.tell();
    case kMenuRestartUpdate:
      return restart_update();
    case kMenuQuit:
      DestroyWindow(window_);
  }
}

void App::apply(const Change &change) {
  report(write_setting(change));
}

void App::set_language(bool vietnamese) {
  if (vietnamese == core_.vietnamese()) return;
  core_.set_vietnamese(vietnamese);
  language_switched();
}

void App::set_app_language(UINT command, const std::string &app) {
  const auto language = static_cast<AppLanguage>(command - kMenuLanguage);
  const std::string problem = write_app_language(core_, app, language);
  const bool still_in_front = narrow(foreground_.front().name) == app;
  if (problem.empty() && language != AppLanguage::Last && still_in_front) {
    core_.set_vietnamese(language == AppLanguage::Vietnamese);
  }
  state_changed();
  report(problem);
}

void App::report(const std::string &problem) {
  if (!problem.empty()) show_problem(nullptr, fill(S_NOT_SAVED, widen(problem)));
}

void App::restart_elevated() {
  save();
  const std::wstring path = own_path();
  SHELLEXECUTEINFOW start{};
  start.cbSize = sizeof start;
  start.hwnd = window_;
  start.lpVerb = L"runas";
  start.lpFile = path.c_str();
  start.lpParameters = L"--replace";
  start.nShow = SW_SHOWNORMAL;
  if (ShellExecuteExW(&start)) {
    DestroyWindow(window_);
    return;
  }
  const DWORD error = GetLastError();
  if (error != ERROR_CANCELLED) show_problem(nullptr, fill(S_ELEVATE_FAILED, error_text(error)));
}

}  // namespace vkey
