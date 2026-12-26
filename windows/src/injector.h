#pragma once

#include "key_event.h"

#include <span>

namespace vkey {

// Marks our own keys, so the hook lets them through.
inline constexpr unsigned long long kOwnInput = 0x564B6579;

// Sends the keys to the app in front. False when Windows refused some of them.
bool inject(std::span<const KeyEvent> events);

}  // namespace vkey
