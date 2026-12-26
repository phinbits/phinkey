#pragma once

#include "key_event.h"

#include <array>

namespace vkey {

enum ModifierBit : unsigned {
  kLeftShift = 1,
  kRightShift = 2,
  kLeftCtrl = 4,
  kRightCtrl = 8,
  kLeftAlt = 16,
  kRightAlt = 32,
  kLeftWin = 64,
  kRightWin = 128,
};
inline constexpr unsigned kShifts = kLeftShift | kRightShift;
inline constexpr unsigned kCtrls = kLeftCtrl | kRightCtrl;
inline constexpr unsigned kMenuOpeners = kLeftAlt | kRightAlt | kLeftWin | kRightWin;

struct ModifierKey {
  unsigned bit;
  KeyEvent press;
  uint32_t core;  // VK_HELD_*
};

// Layouts with AltGr make Windows add this left Ctrl by itself before the right Alt.
inline constexpr uint16_t kAltGrCtrlScan = 0x21D;

extern const std::array<ModifierKey, 8> kModifierKeys;

// The bit of a modifier key, 0 for any other key.
unsigned modifier_bit(uint16_t vk);

// True when a key pressed now is a command and types nothing.
inline bool is_command(unsigned held) { return (held & ~kShifts) != 0; }

// Left and right keys joined into the core's VK_HELD_* flags.
uint32_t core_modifiers(unsigned held);

}  // namespace vkey
