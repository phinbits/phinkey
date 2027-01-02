#include "app.h"
#include "autostart.h"
#include "dialogs.h"
#include "edition.h"
#include "injector.h"
#include "process_info.h"
#include "settings_model.h"
#include "strings.h"
#include "update_windows.h"

#include <wtsapi32.h>

#include <thread>

namespace vkey {
namespace {

// Posted by the other threads. kTrayMessage and kShowSettingsMessage come before these.
constexpr UINT kStateChanged = WM_APP + 3;
constexpr UINT kInputRefused = WM_APP + 4;
constexpr UINT kHookLost = WM_APP + 5;
constexpr UINT kLanguageSwitched = WM_APP + 6;

constexpr UINT_PTR kSaveTimer = 1;
constexpr UINT kSaveAfterMs = 3000;
constexpr UINT kSaveRetryMs = 30000;
constexpr UINT kUpdateTimerMs = 3600000;
constexpr int kRemoveTries = 20;
constexpr DWORD kRemovePollMs = 100;

std::wstring other_keyboard() {
  for (const std::wstring &name : running_programs()) {
    if (name.starts_with(L"unikey")) return L"UniKey";
    if (name.starts_with(L"evkey")) return L"EVKey";
  }
  return {};
}

}  // namespace

App::App(const std::wstring &settings_path)
    : settings_path_(settings_path),
      core_(narrow(settings_path), problem_),
      file_(narrow(settings_path)),
      log_(log_path(settings_path)),
      icons_(core_),
      updates_(can_update(),
               std::filesystem::path(settings_path).parent_path() / L"update-checked", APP_VERSION),
      teller_(teller_ports()),
      swap_(make_swap()),
      queue_({[this](auto events) { send(events); }, [](uint32_t ms) { Sleep(ms); },
              front_window}),
      foreground_(core_, log_, [this] { PostMessageW(window_, kStateChanged, 0, 0); }),
      keyboard_({[this] { return foreground_.blocked(); },
                 [this] { PostMessageW(window_, kLanguageSwitched, 0, 0); },
                 [this](uint32_t backspaces, size_t units) {
                   log_.write("edit -" + std::to_string(backspaces) + " +" + std::to_string(units));
                 }}),
      router_(core_, queue_, keyboard_),
      hooks_(router_, {[this] { foreground_.recheck(); },
                       [this](DWORD error) {
                         log_.write("hook lost, error " + std::to_string(error));
                         PostMessageW(window_, kHookLost, error, 0);
                       },
                       [this] { log_.write("hook renewed"); }}) {
  log_.enable(read_flag(core_, "debug_log"));
  log_.write("start");
  if (core_.opened() != VK_OPENED_WHOLE) {
    log_.write("settings file not read whole, case " + std::to_string(core_.opened()));
  }
}

void App::send(std::span<const KeyEvent> events) {
  if (inject(events)) return;
  core_.jump();
  PostMessageW(window_, kInputRefused, 0, 0);
}

int App::run(StartWindow window) {
  create_window();
  if (!window_) {
    show_problem(nullptr, error_text(GetLastError()));
    return 1;
  }
  start();
  // Quit may have been chosen while a message waited.
  if (window != StartWindow::None && tray_) {
    show_settings(window == StartWindow::Updated ? "system" : "", window);
  }
  MSG message;
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  // The tray is gone, so a failure here needs a window of its own.
  const std::string problem = file_.save(core_);
  if (!problem.empty()) show_problem(nullptr, fill(S_SAVE_FAILED, widen(problem)));
  // Quitting must not end an update between its two renames.
  end_swaps();
  return static_cast<int>(message.wParam);
}

void App::create_window() {
  WNDCLASSEXW type{};
  type.cbSize = sizeof type;
  type.lpfnWndProc = on_message;
  type.hInstance = GetModuleHandleW(nullptr);
  type.lpszClassName = kMainWindowClass;
  RegisterClassExW(&type);
  // A real window that is never shown: message-only windows don't hear about sleep or the taskbar.
  window_ = CreateWindowExW(WS_EX_TOOLWINDOW, kMainWindowClass,
                            kHasWindow ? kGuiWindowTitle : S_APP, WS_POPUP, 0, 0, 0, 0, nullptr,
                            nullptr, type.hInstance, this);
  if (!window_) return;
  taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
  // Without this, Explorer and a second copy can't reach us while we run as administrator.
  for (const UINT message : {taskbar_created_, kTrayMessage, kShowSettingsMessage}) {
    ChangeWindowMessageFilterEx(window_, message, MSGFLT_ALLOW, nullptr);
  }
  if (kHasWindow) ChangeWindowMessageFilterEx(window_, WM_COPYDATA, MSGFLT_ALLOW, nullptr);
  WTSRegisterSessionNotification(window_, NOTIFY_FOR_THIS_SESSION);
}

void App::start() {
  tray_ = std::make_unique<TrayIcon>(window_);
  refresh_tray();
  start_settings_file();
  if (const std::wstring problem = foreground_.start(); !problem.empty()) {
    show_problem(nullptr, fill(S_WATCH_FAILED, problem));
  }
  const std::wstring hook_problem = hooks_.start();
  if (!hook_problem.empty()) show_problem(nullptr, fill(S_HOOK_FAILED, hook_problem));
  // Shown once typing works, because it waits for the user.
  if (const std::wstring notice = start_notice(core_.opened(), problem_); !notice.empty()) {
    show_problem(nullptr, notice);
  }
  // The messages above let Quit be chosen.
  if (!tray_) return;
  if (!kHasWindow) resume_macro_file();
  if (read_flag(core_, "start_at_login")) {
    // The program may have moved since this was set.
    if (const std::wstring problem = set_autostart(true); !problem.empty()) tray_->notify(problem);
  }
  if (const std::wstring other = other_keyboard(); !other.empty()) {
    tray_->notify(fill(S_OTHER_KEYBOARD, other));
  }
  if (hook_problem.empty()) remove_old_program();
  look_if_due();
  SetTimer(window_, kUpdateTimer, kUpdateTimerMs, nullptr);
}

// Writes the file when there is none, so that the next start is no longer the first.
void App::start_settings_file() {
  std::error_code ignored;
  if (std::filesystem::exists(settings_path_, ignored)) return;
  const std::string path = json_path({"method"});
  core_.set(path, core_.get(path));
  save();
}

// On a thread of its own: the copy that started us may not have ended yet.
void App::remove_old_program() {
  std::thread([program = std::filesystem::path(own_path())] {
    for (int tries = 0; tries < kRemoveTries && !remove_replaced(program); ++tries) {
      Sleep(kRemovePollMs);
    }
  }).detach();
}

LRESULT CALLBACK App::on_message(HWND window, UINT message, WPARAM wide, LPARAM data) {
  if (message == WM_NCCREATE) {
    const auto *create = reinterpret_cast<const CREATESTRUCTW *>(data);
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
  }
  auto *app = reinterpret_cast<App *>(GetWindowLongPtrW(window, GWLP_USERDATA));
  // Messages that come while the window is being created find an app that isn't ready.
  if (!app || !app->window_) return DefWindowProcW(window, message, wide, data);
  return app->handle(message, wide, data);
}

LRESULT App::handle(UINT message, WPARAM wide, LPARAM data) {
  if (message == taskbar_created_) {
    on_taskbar_created();
    return 0;
  }
  switch (message) {
    case kTrayMessage:
      on_tray(wide, data);
      return 0;
    case kShowSettingsMessage:
      // A second copy was opened.
      if (kHasWindow) {
        show_settings();
      } else {
        tray_->notify(S_ALREADY_RUNNING);
      }
      return 0;
    case WM_COPYDATA:
      // Only the settings window asks, and PhinKeyLite.exe has none.
      if (!kHasWindow) return FALSE;
      return answer_question(reinterpret_cast<HWND>(wide),
                             *reinterpret_cast<const COPYDATASTRUCT *>(data),
                             [this](const Question &question) { return answer(question); });
    case kStateChanged:
      state_changed();
      return 0;
    case kLanguageSwitched:
      language_switched();
      return 0;
    case kMacroFileChanged:
      load_macro_file();
      return 0;
    case kMacroWatchEnded:
      macro_watch_ended(static_cast<DWORD>(wide));
      return 0;
    case kUpdateChecked:
      update_checked(data);
      return 0;
    case kUpdatePrepared:
      update_prepared(data);
      return 0;
    case kUpdateSwapped:
      update_swapped(data);
      return 0;
    case kRestartAsked:
      restart_update();
      return 0;
    case kReleasesAsked:
      open_releases();
      return 0;
    case kInputRefused:
      tray_->notify(S_INPUT_REFUSED);
      return 0;
    case kHookLost:
      tray_->notify(fill(S_HOOK_FAILED, error_text(static_cast<DWORD>(wide))));
      return 0;
    case WM_TIMER:
      on_timer(wide);
      return 0;
    case WM_SETTINGCHANGE:
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
    case WM_THEMECHANGED:
      icons_.follow_taskbar();
      refresh_tray();
      return 0;
    case WM_POWERBROADCAST:
      if (wide == PBT_APMRESUMEAUTOMATIC) on_session_change();
      return TRUE;
    case WM_WTSSESSION_CHANGE:
      if (wide == WTS_SESSION_UNLOCK || wide == WTS_CONSOLE_CONNECT || wide == WTS_REMOTE_CONNECT) {
        on_session_change();
      }
      return 0;
    case WM_ENDSESSION:
      if (wide) {
        save();
        end_swaps();
      }
      return 0;
    case WM_DESTROY:
      close();
      return 0;
    default:
      return DefWindowProcW(window_, message, wide, data);
  }
}

void App::close() {
  // Without us its window can't change anything.
  settings_.close();
  // It posts to this window.
  macro_watcher_.stop();
  WTSUnRegisterSessionNotification(window_);
  tray_.reset();
  PostQuitMessage(0);
}

void App::on_taskbar_created() {
  tray_->forget();
  icons_.follow_taskbar();
  refresh_tray();
}

void App::on_session_change() {
  hooks_.reinstall();
  foreground_.recheck();
}

void App::on_timer(WPARAM timer) {
  KillTimer(window_, timer);
  if (timer == kSaveTimer) save();
  if (timer == kTrayTimer) refresh_tray();
  if (timer == kRecordingTimer) router_.set_paused(false);
  if (timer == kMacroTimer) load_macro_file();
  if (timer == kRestartTimer) hand_over();
  if (timer == kUpdateTimer) {
    SetTimer(window_, kUpdateTimer, kUpdateTimerMs, nullptr);
    look_if_due();
  }
}

void App::settings_changed() {
  log_.enable(read_flag(core_, "debug_log"));
  icons_.follow_taskbar();
  state_changed();
  look_if_due();  // it may have just been switched on
}

// Only for a switch by the user: changing apps makes no sound.
void App::language_switched() {
  log_.write(core_.vietnamese() ? "switched to vietnamese" : "switched to english");
  state_changed();
  if (read_flag(core_, "switch_sound")) MessageBeep(core_.vietnamese() ? MB_OK : MB_ICONASTERISK);
}

void App::state_changed() {
  refresh_tray();
  SetTimer(window_, kSaveTimer, kSaveAfterMs, nullptr);
}

void App::save() {
  const std::string problem = file_.save(core_);
  if (!problem.empty()) SetTimer(window_, kSaveTimer, kSaveRetryMs, nullptr);
  if (problem == reported_save_problem_) return;
  reported_save_problem_ = problem;
  if (!problem.empty()) tray_->notify(fill(S_SAVE_FAILED, widen(problem)));
}

}  // namespace vkey
