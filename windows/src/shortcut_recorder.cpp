#include "shortcut_recorder.h"

#include "json.h"
#include "modifiers.h"
#include "vkey.h"

namespace vkey {
namespace {

std::string with_modifiers(unsigned held, const std::string &key) {
  constexpr struct {
    uint32_t mod;
    const char *name;
  } kNames[] = {{VK_HELD_CTRL, "ctrl"}, {VK_HELD_ALT, "alt"}, {VK_HELD_SHIFT, "shift"},
                {VK_HELD_CMD, "cmd"}};
  std::string out;
  for (const auto &known : kNames) {
    if (!(core_modifiers(held) & known.mod)) continue;
    if (!out.empty()) out += '+';
    out += known.name;
  }
  if (!out.empty() && !key.empty()) out += '+';
  return out + key;
}

// The settings separate the parts of a shortcut with `+`.
std::string name_of(uint32_t ch) {
  if (ch == ' ') return "space";
  if (ch == '+') return "plus";
  std::string name;
  append_utf8(name, ch);
  return name;
}

}  // namespace

ShortcutRecorder::Step ShortcutRecorder::press(uint16_t vk, uint32_t ch) {
  if (const unsigned bit = modifier_bit(vk)) {
    held_ |= bit;
    pressed_ |= bit;
    return {};
  }
  // Another key was part of it, so letting go no longer makes a shortcut of the modifiers.
  pressed_ = 0;
  if (vk == keys::kEscape.vk) {
    if (!held_ && !takes_escape_) return {Step::State::Cancelled, {}};
    return {Step::State::Done, with_modifiers(held_, "esc")};
  }
  if (ch < ' ') return {};
  return {Step::State::Done, with_modifiers(held_, name_of(ch))};
}

ShortcutRecorder::Step ShortcutRecorder::release(uint16_t vk) {
  const unsigned bit = modifier_bit(vk);
  held_ &= ~bit;
  if (!bit || held_ || !pressed_) return {};
  return {Step::State::Done, with_modifiers(pressed_, {})};
}

}  // namespace vkey
