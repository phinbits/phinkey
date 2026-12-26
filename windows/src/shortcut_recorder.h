// Turns the keys pressed in a shortcut field into the text the settings hold, such as "ctrl+z".
#pragma once

#include <cstdint>
#include <string>

namespace vkey {

class ShortcutRecorder {
 public:
  struct Step {
    enum class State { Going, Done, Cancelled };
    State state = State::Going;
    std::string shortcut;  // when Done
  };

  // Esc alone is a shortcut when taken, and otherwise gives up.
  explicit ShortcutRecorder(bool takes_escape = false) : takes_escape_(takes_escape) {}

  // ch is what the key types without any modifier, 0 for nothing.
  Step press(uint16_t vk, uint32_t ch);
  // Modifiers alone make a shortcut once they are all let go.
  Step release(uint16_t vk);

 private:
  bool takes_escape_;
  unsigned held_ = 0;
  unsigned pressed_ = 0;  // every modifier of the shortcut being made of modifiers only
};

}  // namespace vkey
