// Works out which key events turn into an edit.
#pragma once

#include "key_event.h"

#include <string_view>
#include <vector>

namespace vkey {

struct EditRequest {
  uint32_t backspaces = 0;
  std::u16string_view text;
  uint32_t method = 0;  // VK_WRITE_*
  unsigned held = 0;    // ModifierBit flags the app sees as down
};

// Appends the events. Modifiers are let go where they would turn a key into another command, and
// are down again at the end.
void append_edit(std::vector<KeyEvent> &out, const EditRequest &edit);

void append_press(std::vector<KeyEvent> &out, KeyEvent key);

}  // namespace vkey
