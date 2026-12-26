// Owns the low-level keyboard and mouse hooks, on a thread that does nothing else.
#pragma once

#include "key_router.h"
#include "message_thread.h"

#include <functional>

namespace vkey {

class HookThread {
 public:
  struct Events {
    std::function<void()> front_changed;  // called from the hook, must not block
    std::function<void(DWORD error)> hook_lost;
    std::function<void()> renewed;  // called from the hook thread, must not block
  };

  HookThread(KeyRouter &router, Events events);
  ~HookThread();
  HookThread(const HookThread &) = delete;
  HookThread &operator=(const HookThread &) = delete;

  // Returns what went wrong, or an empty string.
  std::wstring start();
  // For moments when Windows may have dropped the hooks. Works from any thread.
  void reinstall();

 private:
  static LRESULT CALLBACK on_keyboard(int code, WPARAM message, LPARAM data);
  static LRESULT CALLBACK on_mouse(int code, WPARAM message, LPARAM data);

  bool install();
  void renew();
  void check_alive();
  bool handle(const KBDLLHOOKSTRUCT &info);
  void follow_front();

  static HookThread *active_;

  KeyRouter &router_;
  Events events_;
  Hook keyboard_;
  Hook mouse_;
  DWORD last_seen_ = 0;
  HWND front_ = nullptr;
  bool lost_ = false;
  MessageThread thread_;
};

}  // namespace vkey
