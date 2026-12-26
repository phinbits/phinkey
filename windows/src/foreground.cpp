#include "foreground.h"

#include <algorithm>

namespace vkey {
namespace {

constexpr UINT kRecheck = WM_APP + 1;
constexpr UINT kRetryMs = 250;
constexpr int kMaxRetries = 8;

// Taskbar, tray and Alt+Tab. They come to the front in passing, and a click on our icon there must
// still switch the language of the app the user is typing in.
bool is_passing_window(HWND window) {
  constexpr const wchar_t *kClasses[] = {
      L"Shell_TrayWnd",
      L"Shell_SecondaryTrayWnd",
      L"NotifyIconOverflowWindow",
      L"TopLevelWindowForOverflowXamlIsland",
      L"XamlExplorerHostIslandWindow",
      L"MultitaskingViewFrame",
      L"ForegroundStaging",
      kMainWindowClass,
  };
  wchar_t name[64] = {};
  GetClassNameW(window, name, static_cast<int>(std::size(name)));
  return std::ranges::any_of(kClasses, [&](const wchar_t *known) { return !wcscmp(known, name); });
}

struct ChildSearch {
  DWORD frame_process;
  DWORD found = 0;
};

BOOL CALLBACK find_other_process(HWND child, LPARAM data) {
  auto &search = *reinterpret_cast<ChildSearch *>(data);
  DWORD process = 0;
  GetWindowThreadProcessId(child, &process);
  if (process == 0 || process == search.frame_process) return TRUE;
  search.found = process;
  return FALSE;
}

struct WindowInfo {
  ProcessInfo process;
  bool complete = true;
};

// Store apps show inside a frame owned by another process. The answer is incomplete while the app's
// own window isn't in the frame yet.
WindowInfo describe_window(HWND window) {
  DWORD process = 0;
  GetWindowThreadProcessId(window, &process);
  ProcessInfo info = describe_process(process);
  if (info.name != L"applicationframehost.exe") return {info};
  ChildSearch search{process};
  EnumChildWindows(window, find_other_process, reinterpret_cast<LPARAM>(&search));
  if (search.found == 0) return {info, false};
  return {describe_process(search.found)};
}

}  // namespace

Foreground *Foreground::active_ = nullptr;

Foreground::Foreground(Core &core, DebugLog &log, std::function<void()> on_change)
    : core_(core), log_(log), on_change_(std::move(on_change)) {}

Foreground::~Foreground() { thread_.stop(); }

std::wstring Foreground::start() {
  return thread_.start({
      [this]() -> std::wstring {
        active_ = this;
        hook_.reset(SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
                                    on_event, 0, 0, WINEVENT_OUTOFCONTEXT));
        if (!hook_) return error_text(GetLastError());
        look();
        return {};
      },
      [this](const MSG &message) {
        if (message.message == WM_TIMER || message.message == kRecheck) look();
      },
      [this] {
        hook_.reset();
        active_ = nullptr;
      },
  });
}

void Foreground::recheck() { thread_.post(kRecheck); }

ProcessInfo Foreground::front() const {
  std::lock_guard lock(mutex_);
  return front_;
}

void CALLBACK Foreground::on_event(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
  active_->stop_looking_again();
  active_->look();
}

void Foreground::look() {
  const HWND window = GetForegroundWindow();
  if (!window || is_passing_window(window)) return stop_looking_again();
  const WindowInfo found = describe_window(window);
  if (!found.complete && ++retries_ <= kMaxRetries) {
    retry_timer_ = SetTimer(nullptr, retry_timer_, kRetryMs, nullptr);
    return;
  }
  stop_looking_again();
  use(found.process);
}

void Foreground::stop_looking_again() {
  if (retry_timer_) KillTimer(nullptr, retry_timer_);
  retry_timer_ = 0;
  retries_ = 0;
}

// The core hears only about a different app. Being told again would make it forget a word already
// being typed, or a temporary switch in an app with a pinned language. A new window of the same app
// is noticed by the hook, before the first key in it.
void Foreground::use(const ProcessInfo &found) {
  const bool is_browser = browsers_.contains(found.name);
  bool shows_new = false;
  {
    std::lock_guard lock(mutex_);
    const bool changed = !known_ || front_.name != found.name;
    shows_new = changed || front_.above_us != found.above_us;
    front_ = found;
    known_ = true;
    if (changed) {
      core_.app(narrow(found.name), is_browser);
      log_.write("front app " + narrow(found.name) +
                 (core_.vietnamese() ? ", vietnamese" : ", english"));
    }
  }
  blocked_ = found.above_us;
  if (shows_new) on_change_();
}

}  // namespace vkey
