#include "windows_keyboard.h"

#include "modifiers.h"

#include <utility>

namespace vkey {
namespace {

HKL front_layout() {
  const DWORD thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
  const HKL layout = GetKeyboardLayout(thread);
  return layout ? layout : GetKeyboardLayout(0);
}

// These languages are typed through an input method of their own, which needs the raw keys.
bool has_own_input_method(HKL layout) {
  const WORD language = PRIMARYLANGID(LOWORD(reinterpret_cast<ULONG_PTR>(layout)));
  return language == LANG_CHINESE || language == LANG_JAPANESE || language == LANG_KOREAN;
}

Typed typed_char(const wchar_t *units, int count) {
  uint32_t ch = 0;
  if (count == 1 && !IS_HIGH_SURROGATE(units[0]) && !IS_LOW_SURROGATE(units[0])) {
    ch = units[0];
  } else if (count == 2 && IS_SURROGATE_PAIR(units[0], units[1])) {
    ch = 0x10000 + ((units[0] - 0xD800u) << 10) + (units[1] - 0xDC00u);
  }
  if (ch < 0x20 || ch == 0x7F) return {};
  return {VK_KIND_CHAR, ch};
}

}  // namespace

uintptr_t front_window() { return reinterpret_cast<uintptr_t>(GetForegroundWindow()); }

Typed WindowsKeyboard::read(const KeyEvent &key, unsigned held) {
  const HKL layout = front_layout();
  // An edit sent to a window above our integrity level is dropped without a word, and the key it
  // replaced would be lost.
  if (events_.blocked() || has_own_input_method(layout)) return {};
  return translate(key, held, layout);
}

Typed WindowsKeyboard::translate(const KeyEvent &key, unsigned held, HKL layout) {
  // After a dead key the app shows an accented letter this function can't see.
  const bool composed = std::exchange(after_dead_key_, false);
  if (composed) return {};
  if (key.vk == VK_BACK) return {VK_KIND_BACKSPACE, 0};
  if (key.vk == VK_RETURN) return {VK_KIND_CHAR, '\r'};
  if (key.vk == VK_TAB) return {VK_KIND_CHAR, '\t'};
  if (key.vk == VK_ESCAPE) return {VK_KIND_CHAR, 0x1B};

  BYTE state[256] = {};
  if (!is_command(held)) {
    if (held & kShifts) state[VK_SHIFT] = state[VK_LSHIFT] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 1;
  }
  constexpr UINT kKeepKernelState = 1u << 2;
  wchar_t units[8];
  const int count = ToUnicodeEx(key.vk, key.scan, state, units, static_cast<int>(std::size(units)),
                                kKeepKernelState, layout);
  after_dead_key_ = count < 0;
  return typed_char(units, count);
}

unsigned WindowsKeyboard::held() const {
  unsigned held = 0;
  for (const ModifierKey &key : kModifierKeys) {
    if (GetAsyncKeyState(key.press.vk) & 0x8000) held |= key.bit;
  }
  return held;
}

}  // namespace vkey
