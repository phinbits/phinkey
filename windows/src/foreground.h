// Follows which app is in front, on its own thread so that a busy settings window never delays it.
#pragma once

#include "browsers.h"
#include "core.h"
#include "debug_log.h"
#include "message_thread.h"
#include "process_info.h"

#include <atomic>
#include <functional>
#include <mutex>

namespace vkey {

// Our hidden window takes the focus while the tray menu is open. It is not "the app in front".
inline constexpr const wchar_t *kMainWindowClass = L"VKeyMainWindow";

class Foreground {
 public:
  Foreground(Core &core, DebugLog &log, std::function<void()> on_change);
  ~Foreground();
  Foreground(const Foreground &) = delete;
  Foreground &operator=(const Foreground &) = delete;

  // Returns what went wrong, or an empty string.
  std::wstring start();
  // Looks again. Works from any thread and returns at once.
  void recheck();

  ProcessInfo front() const;
  bool blocked() const { return blocked_; }

 private:
  static void CALLBACK on_event(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);

  void look();
  void stop_looking_again();
  void use(const ProcessInfo &found);

  static Foreground *active_;

  Core &core_;
  DebugLog &log_;
  std::function<void()> on_change_;
  Browsers browsers_;
  EventHook hook_;
  UINT_PTR retry_timer_ = 0;
  int retries_ = 0;
  // Guards front_ and is held while the core is told, so the two never disagree.
  mutable std::mutex mutex_;
  ProcessInfo front_;
  bool known_ = false;
  std::atomic<bool> blocked_ = false;
  MessageThread thread_;
};

}  // namespace vkey
