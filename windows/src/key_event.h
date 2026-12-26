// Keys as plain data, so that everything deciding what to send can run without Windows.
#pragma once

#include <cstdint>

namespace vkey {

// One key going down or up. A vk of 0 types the UTF-16 unit held in scan.
struct KeyEvent {
  uint16_t vk = 0;
  uint16_t scan = 0;
  bool extended = false;
  bool up = false;

  bool operator==(const KeyEvent &) const = default;
};

namespace keys {
inline constexpr KeyEvent kBackspace{0x08, 0x0E};
inline constexpr KeyEvent kEnter{0x0D, 0x1C};
inline constexpr KeyEvent kEscape{0x1B, 0x01};
// Without the extended flag this is numpad 4, and Num Lock would cancel the Shift held with it.
inline constexpr KeyEvent kLeft{0x25, 0x4B, true};
// No key has this code. Pressing it stops Alt or Win from opening a menu when released.
inline constexpr KeyEvent kMenuMask{0xE8, 0};
}  // namespace keys

}  // namespace vkey
