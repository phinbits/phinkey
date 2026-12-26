#include "fake_app.h"

#include "modifiers.h"

using namespace vkey;

namespace {
bool is_low_surrogate(char16_t unit) { return unit >= 0xDC00 && unit < 0xE000; }
}  // namespace

void FakeApp::receive(std::span<const KeyEvent> events) {
  for (const KeyEvent &key : events) {
    const unsigned bit = modifier_bit(key.vk);
    if (bit & kShifts) shift = !key.up;
    if (bit & kCtrls) ctrl = !key.up;
    if (bit & (kLeftAlt | kRightAlt)) alt = !key.up;
    if (!bit && !key.up) press(key);
  }
}

void FakeApp::press(const KeyEvent &key) {
  if (key.vk == keys::kMenuMask.vk) return;
  if (key.vk == 0) return insert(static_cast<char16_t>(key.scan));
  if (ctrl || alt || (shift && key.vk != 0x25 && key.vk < 0x30)) {
    commands += static_cast<char16_t>(key.vk);
    return;
  }
  if (key.vk == 0x08) return erase();
  if (key.vk == 0x0D) return insert(u'\n');
  if (key.vk == 0x09 || key.vk == 0x20) return insert(static_cast<char16_t>(key.vk));
  if (key.vk == 0x25 && shift && key.extended && selected < text.size()) {
    selected += is_low_surrogate(text[text.size() - selected - 1]) ? 2 : 1;
  }
  if (key.vk >= 0x30 && key.vk < 0x5B) insert(key.vk < 0x3A || shift ? key.vk : key.vk + 32);
}

void FakeApp::insert(char16_t unit) {
  text.resize(text.size() - selected);
  selected = 0;
  text += unit;
  if (suggestion.size() > text.size() && suggestion.starts_with(text)) {
    selected = suggestion.size() - text.size();
    text = suggestion;
  }
}

void FakeApp::erase() {
  size_t count = selected;
  if (count == 0 && !text.empty()) count = is_low_surrogate(text.back()) ? 2 : 1;
  text.resize(text.size() - count);
  selected = 0;
}
