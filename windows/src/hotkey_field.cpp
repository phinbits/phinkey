#include "hotkey_field.h"

#include "injector.h"
#include "key_event.h"
#include "shortcut_recorder.h"
#include "strings.h"

#include <commctrl.h>

#include <array>
#include <optional>

namespace vkey {
namespace {

constexpr UINT_PTR kSubclass = 1;

struct Field {
  HotkeyOptions options;
  std::optional<ShortcutRecorder> recorder;
};

std::wstring label_of(const std::string &shortcut) {
  std::wstring label;
  for (size_t start = 0; start < shortcut.size();) {
    const size_t end = std::min(shortcut.find('+', start + 1), shortcut.size());
    const std::string part = shortcut.substr(start, end - start);
    std::wstring name = widen(part);
    if (part == "space") name = S_KEY_SPACE;
    if (part == "cmd") name = S_WIN;
    if (part == "ctrl") name = S_CTRL;
    if (part == "alt") name = S_ALT;
    if (part == "shift") name = S_SHIFT;
    if (part == "esc") name = S_ESC;
    if (part == "plus") name = L"+";
    if (part.size() == 1) CharUpperBuffW(name.data(), static_cast<DWORD>(name.size()));
    if (!label.empty()) label += L" + ";
    label += name;
    start = end + 1;
  }
  return label.empty() ? S_NOT_SET : label;
}

// Window messages name Shift, Ctrl and Alt without their side.
uint16_t sided_key(WPARAM wide, LPARAM data) {
  const bool extended = (HIWORD(data) & KF_EXTENDED) != 0;
  if (wide == VK_SHIFT) {
    return static_cast<uint16_t>(MapVirtualKeyW(LOBYTE(HIWORD(data)), MAPVK_VSC_TO_VK_EX));
  }
  if (wide == VK_CONTROL) return extended ? VK_RCONTROL : VK_LCONTROL;
  if (wide == VK_MENU) return extended ? VK_RMENU : VK_LMENU;
  return static_cast<uint16_t>(wide);
}

uint32_t plain_char(uint16_t vk) {
  const UINT ch = MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR);
  constexpr UINT kDeadKey = 0x80000000;
  if (ch == 0 || (ch & kDeadKey)) return 0;
  wchar_t unit = static_cast<wchar_t>(ch);
  CharLowerBuffW(&unit, 1);
  return unit;
}

void stop(HWND button, Field &field) {
  if (!field.recorder) return;
  field.recorder.reset();
  field.options.recording(false);
  show_shortcut(button, field.options.current);
}

void apply(HWND button, Field &field, const ShortcutRecorder::Step &step) {
  if (step.state == ShortcutRecorder::Step::State::Going) return;
  if (step.state == ShortcutRecorder::Step::State::Done) {
    field.options.current = field.options.chosen(step.shortcut);
  }
  stop(button, field);
}

// The key is already waiting as a character too, and the window would take that as the Alt shortcut
// of another control.
void drop_character(HWND button) {
  MSG message;
  while (PeekMessageW(&message, button, WM_CHAR, WM_DEADCHAR, PM_REMOVE) ||
         PeekMessageW(&message, button, WM_SYSCHAR, WM_SYSDEADCHAR, PM_REMOVE)) {
    if (message.message == WM_QUIT) return PostQuitMessage(static_cast<int>(message.wParam));
  }
}

void take_key(HWND button, Field &field, WPARAM wide, LPARAM data) {
  const uint16_t vk = sided_key(wide, data);
  if (HIWORD(data) & KF_UP) return apply(button, field, field.recorder->release(vk));
  // Keeps the Start menu closed when the Windows key is recorded on its own.
  if (vk == VK_LWIN || vk == VK_RWIN) {
    KeyEvent up = keys::kMenuMask;
    up.up = true;
    inject(std::array{keys::kMenuMask, up});
  }
  if (vk == keys::kMenuMask.vk) return;
  apply(button, field, field.recorder->press(vk, plain_char(vk)));
  if (!field.recorder) drop_character(button);
}

LRESULT CALLBACK on_message(HWND button, UINT message, WPARAM wide, LPARAM data, UINT_PTR,
                            DWORD_PTR reference) {
  auto *field = reinterpret_cast<Field *>(reference);
  if (message == WM_NCDESTROY) {
    RemoveWindowSubclass(button, on_message, kSubclass);
    if (field->recorder) field->options.recording(false);
    delete field;
  } else if (message == WM_KILLFOCUS) {
    stop(button, *field);
  } else if (field->recorder) {
    switch (message) {
      case WM_GETDLGCODE:
        return DLGC_WANTALLKEYS;
      case WM_KEYDOWN:
      case WM_SYSKEYDOWN:
      case WM_KEYUP:
      case WM_SYSKEYUP:
        take_key(button, *field, wide, data);
        return 0;
      case WM_CHAR:
      case WM_SYSCHAR:
        return 0;
    }
  }
  return DefSubclassProc(button, message, wide, data);
}

Field *field_of(HWND button) {
  DWORD_PTR reference = 0;
  GetWindowSubclass(button, on_message, kSubclass, &reference);
  return reinterpret_cast<Field *>(reference);
}

}  // namespace

void show_shortcut(HWND button, const std::string &shortcut) {
  if (Field *field = field_of(button)) field->options.current = shortcut;
  SetWindowTextW(button, label_of(shortcut).c_str());
}

void attach_hotkey_field(HWND button, HotkeyOptions options) {
  const std::string current = options.current;
  auto *field = new Field{std::move(options), std::nullopt};
  if (!SetWindowSubclass(button, on_message, kSubclass, reinterpret_cast<DWORD_PTR>(field))) {
    delete field;
    return;
  }
  show_shortcut(button, current);
}

void toggle_recording(HWND button) {
  Field *field = field_of(button);
  if (!field) return;
  if (field->recorder) return stop(button, *field);
  field->recorder.emplace(field->options.takes_escape);
  field->options.recording(true);
  SetWindowTextW(button, S_PRESS_SHORTCUT);
  SetFocus(button);
}

}  // namespace vkey
