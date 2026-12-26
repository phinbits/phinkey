#include "modifiers.h"

#include "vkey.h"

namespace vkey {

const std::array<ModifierKey, 8> kModifierKeys{{
    {kLeftShift, {0xA0, 0x2A}, VK_HELD_SHIFT},
    // Low-level hooks report the right Shift as extended, and Windows reads a simulated one
    // without the flag as the left Shift.
    {kRightShift, {0xA1, 0x36, true}, VK_HELD_SHIFT},
    {kLeftCtrl, {0xA2, 0x1D}, VK_HELD_CTRL},
    {kRightCtrl, {0xA3, 0x1D, true}, VK_HELD_CTRL},
    {kLeftAlt, {0xA4, 0x38}, VK_HELD_ALT},
    {kRightAlt, {0xA5, 0x38, true}, VK_HELD_ALT},
    {kLeftWin, {0x5B, 0x5B, true}, VK_HELD_CMD},
    {kRightWin, {0x5C, 0x5C, true}, VK_HELD_CMD},
}};

unsigned modifier_bit(uint16_t vk) {
  for (const ModifierKey &key : kModifierKeys) {
    if (key.press.vk == vk) return key.bit;
  }
  return 0;
}

uint32_t core_modifiers(unsigned held) {
  uint32_t mods = 0;
  for (const ModifierKey &key : kModifierKeys) {
    if (held & key.bit) mods |= key.core;
  }
  return mods;
}

}  // namespace vkey
