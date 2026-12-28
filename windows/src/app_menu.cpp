// What the tray icon and its menu do.
#include "app.h"
#include "dialogs.h"
#include "process_info.h"
#include "settings_model.h"
#include "strings.h"
#include "tray_menu.h"

#include <windowsx.h>

namespace vkey {
namespace {
constexpr UINT kTrayRetryMs = 2000;

// The typing method in use, and the setting it comes from: an app can have its own.
struct MethodInUse {
  std::string name;
  std::string path;
};

MethodInUse method_in(const Core &core, const std::string &app) {
  const std::string own = app.empty() ? std::string() : read_app(core, app).method;
  if (!own.empty()) return {own, json_path({"apps", app, "method"})};
  return {read_text(core, "method"), json_path({"method"})};
}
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
  // The settings window can still finish a change after Quit was chosen.
  if (!tray_) return;
  const bool vietnamese = core_.vietnamese();
  const ProcessInfo front = foreground_.front();
  std::wstring tip = S_TIP_ENGLISH;
  if (vietnamese) {
    const std::string method = method_in(core_, narrow(front.name)).name;
    tip = fill(S_TIP_VIETNAMESE, method == "telex" ? S_MENU_TELEX : S_MENU_VNI);
  }
  if (front.above_us) tip = fill(S_TIP_BLOCKED, shown_name(front));
  if (!tray_->show(icons_.get(vietnamese, front.above_us), tip)) {
    SetTimer(window_, kTrayTimer, kTrayRetryMs, nullptr);
    return;
  }
  if (icons_.problem() == reported_icon_problem_) return;
  reported_icon_problem_ = icons_.problem();
  // The settings window shows it itself, next to the field being filled in.
  if (!reported_icon_problem_.empty() && !settings_.is_open()) tray_->notify(reported_icon_problem_);
}

void App::open_menu(POINT at) {
  if (menu_open_) return;
  menu_open_ = true;
  const ProcessInfo front = foreground_.front();
  const std::string app = narrow(front.name);
  MenuState state;
  state.vietnamese = core_.vietnamese();
  state.telex = method_in(core_, app).name == "telex";
  state.elevated = is_elevated();
  state.spell_check = read_flag(core_, "spell_check");
  state.restore_misspelt = read_flag(core_, "restore_misspelt");
  state.macros = read_flag(core_, "macros_enabled");
  state.settings_trial = !settings_trial_path().empty();
  if (front.above_us) state.blocked_by = shown_name(front);
  if (!app.empty()) state.app = read_app(core_, app);
  const UINT command = show_tray_menu(window_, at, state);
  menu_open_ = false;
  choose(command, app);
}

void App::choose(UINT command, const std::string &app) {
  if (command >= kMenuLanguage) return set_app_rule(command, app);
  switch (command) {
    case kMenuVietnamese:
    case kMenuEnglish:
      return set_language(command == kMenuVietnamese);
    case kMenuVni:
    case kMenuTelex:
      return report(core_.set(method_in(core_, app).path,
                              command == kMenuVni ? "\"vni\"" : "\"telex\""));
    case kMenuSpellCheck:
      return flip("spell_check");
    case kMenuRestoreMisspelt:
      return flip("restore_misspelt");
    case kMenuMacros:
      return flip("macros_enabled");
    case kMenuMacroTable:
      return settings_.show(SettingsTab::Macros);
    case kMenuSettings:
      return settings_.show();
    case kMenuSettingsTrial:
      if (const std::wstring problem = start_settings_trial(); !problem.empty()) {
        show_problem(nullptr, problem);
      }
      return;
    case kMenuElevate:
      return restart_elevated();
    case kMenuQuit:
      DestroyWindow(window_);
  }
}

void App::flip(const char *setting) {
  report(write_flag(core_, setting, !read_flag(core_, setting)));
}

void App::set_language(bool vietnamese) {
  if (vietnamese == core_.vietnamese()) return;
  core_.set_vietnamese(vietnamese);
  language_switched();
}

void App::set_app_rule(UINT command, const std::string &app) {
  if (command >= kMenuOutput) {
    return report(core_.set(json_path({"apps", app, "output"}),
                            json_quote(kOutputs[command - kMenuOutput])));
  }
  const auto language = static_cast<AppLanguage>(command - kMenuLanguage);
  const std::string problem = write_app_language(core_, app, language);
  const bool still_in_front = narrow(foreground_.front().name) == app;
  if (problem.empty() && language != AppLanguage::Last && still_in_front) {
    core_.set_vietnamese(language == AppLanguage::Vietnamese);
  }
  report(problem);
}

void App::report(const std::string &problem) {
  state_changed();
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
