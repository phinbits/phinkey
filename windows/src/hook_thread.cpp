#include "hook_thread.h"

#include "injector.h"
#include "modifiers.h"

namespace vkey {
namespace {

constexpr UINT kReinstall = WM_APP + 1;
constexpr UINT kCheckEveryMs = 3000;
// Input this much newer than the last hook call means the hook is gone.
constexpr LONG kMissedAfterMs = 1000;

}  // namespace

HookThread *HookThread::active_ = nullptr;

HookThread::HookThread(KeyRouter &router, Events events)
    : router_(router), events_(std::move(events)) {}

HookThread::~HookThread() { thread_.stop(); }

std::wstring HookThread::start() {
  return thread_.start({
      [this]() -> std::wstring {
        active_ = this;
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        if (!install()) return error_text(GetLastError());
        SetTimer(nullptr, 0, kCheckEveryMs, nullptr);
        return {};
      },
      [this](const MSG &message) {
        if (message.message == WM_TIMER) check_alive();
        if (message.message == kReinstall) renew();
      },
      [this] {
        keyboard_.reset();
        mouse_.reset();
        active_ = nullptr;
      },
  });
}

void HookThread::reinstall() { thread_.post(kReinstall); }

// The new hooks are in place before the old ones go, so no key slips past.
bool HookThread::install() {
  const HINSTANCE module = GetModuleHandleW(nullptr);
  Hook keyboard(SetWindowsHookExW(WH_KEYBOARD_LL, on_keyboard, module, 0));
  if (!keyboard) return false;
  Hook mouse(SetWindowsHookExW(WH_MOUSE_LL, on_mouse, module, 0));
  if (!mouse) return false;
  keyboard_ = std::move(keyboard);
  mouse_ = std::move(mouse);
  last_seen_ = GetTickCount();
  return true;
}

void HookThread::renew() {
  router_.jump();
  const bool failed = !install();
  if (failed && !lost_) events_.hook_lost(GetLastError());
  if (!failed) events_.renewed();
  lost_ = failed;
}

// Windows removes a hook that was once too slow and tells nobody.
void HookThread::check_alive() {
  LASTINPUTINFO input{sizeof(LASTINPUTINFO), 0};
  if (!GetLastInputInfo(&input)) return;
  if (static_cast<LONG>(input.dwTime - last_seen_) > kMissedAfterMs) renew();
}

LRESULT CALLBACK HookThread::on_keyboard(int code, WPARAM message, LPARAM data) {
  if (code == HC_ACTION && active_->handle(*reinterpret_cast<const KBDLLHOOKSTRUCT *>(data))) {
    return 1;
  }
  return CallNextHookEx(nullptr, code, message, data);
}

LRESULT CALLBACK HookThread::on_mouse(int code, WPARAM message, LPARAM data) {
  if (code == HC_ACTION) {
    active_->last_seen_ = GetTickCount();
    if (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN ||
        message == WM_XBUTTONDOWN) {
      active_->router_.jump();
      active_->router_.note_input();
    } else if (message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL) {
      active_->router_.on_scroll();
    }
  }
  return CallNextHookEx(nullptr, code, message, data);
}

bool HookThread::handle(const KBDLLHOOKSTRUCT &info) {
  last_seen_ = GetTickCount();
  // Must stay before anything that locks: sending keys from this hook runs the hook again.
  if (info.dwExtraInfo == static_cast<ULONG_PTR>(kOwnInput)) return false;
  follow_front();
  const KeyEvent key{static_cast<uint16_t>(info.vkCode), static_cast<uint16_t>(info.scanCode),
                     (info.flags & LLKHF_EXTENDED) != 0, (info.flags & LLKHF_UP) != 0};
  // Windows added it to a right Alt that was sent, most likely ours, so it belongs right here.
  if ((info.flags & LLKHF_INJECTED) && key.scan == kAltGrCtrlScan) return false;
  // Other programs send exactly what they mean: a password manager's "abc9" must stay that. Their
  // modifiers count like real ones, because they change what the next real key does.
  if ((info.flags & LLKHF_INJECTED) && !modifier_bit(key.vk)) {
    if (!key.up) router_.jump();
    return false;
  }
  return router_.on_key(key);
}

// Windows doesn't announce every change of the window in front, and announces some late.
void HookThread::follow_front() {
  const HWND front = GetForegroundWindow();
  if (front == front_) return;
  front_ = front;
  router_.jump();
  events_.front_changed();
}

}  // namespace vkey
